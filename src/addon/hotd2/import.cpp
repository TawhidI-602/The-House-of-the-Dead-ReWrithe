// HOTD2 add-on: building members (import.h). shot-hits-hotd2: HOTD2's hits on the world (models, pictures, sounds); music-hotd2: music_member.cpp. Port of the prototype's worldhitpack.py; the model ids are the cartridge's.
#include "addon/hotd2/import.h"
#include "addon/hotd2/cancel.h"
#include "addon/hotd2/car_member.h"
#include "addon/hotd2/cards_member.h"
#include "addon/hotd2/corpses_member.h"
#include "addon/hotd2/frogs_member.h"
#include "addon/hotd2/slugs_member.h"
#include "addon/hotd2/gun_model_member.h"

#include "addon/hotd2/glb.h"
#include "addon/hotd2/mesh.h"
#include "addon/hotd2/characters_member.h"
#include "addon/hotd2/music_member.h"
#include "addon/hotd2/pc_crosshairs.h"
#include "addon/hotd2/civ_voices_pc.h"
#include "addon/hotd2/pc_game.h"
#include "addon/hotd2/recap_looks_member.h"
#include "addon/hotd2/recap_rigs_member.h"
#include "addon/hotd2/recap_scene_member.h"
#include "addon/hotd2/rigs_member.h"
#include "addon/hotd2/small_members.h"
#include "addon/hotd2/sound_member.h"
#include "addon/hotd2/png_pack.h"
#include "util/file64.h"
#include "util/rename_retry.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <new>

namespace hotd::hotd2 {

namespace {

namespace fs = std::filesystem;
fs::path fsPath(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string utf8(const fs::path& p)
{
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}

struct HitPart {
    std::vector<float> pos, nrm, uv;
    Image img;
    bool add = false, solid = false;
    double alpha = 1;
};

bool writeHit(const std::string& path, const std::vector<HitPart>& parts, std::string& err)
{
    Glb g;
    g.add("samplers", "\"magFilter\":9729,\"minFilter\":9729,\"wrapS\":10497,\"wrapT\":10497");
    std::string prims;
    for (size_t k = 0; k < parts.size(); ++k) {
        const HitPart& p = parts[k];
        const int im = g.image(encodePng(p.img.w, p.img.h, p.img.rgba), "hotd2_hit_" + std::to_string(k));
        const int tex = g.add("textures", "\"sampler\":0,\"source\":" + std::to_string(im));
        std::string mat = "\"name\":\"hit" + std::to_string(k) +
                          "\",\"doubleSided\":true,\"alphaMode\":\"" + (p.solid ? "OPAQUE" : "BLEND") + "\",\"pbrMetallicRoughness\":{\"metallicFactor\":0,"
                          "\"baseColorFactor\":[1,1,1," + Glb::num(p.alpha) + "],\"baseColorTexture\":{\"index\":" +
                          std::to_string(tex) + "}}";
        if (p.add) mat += ",\"extras\":{\"hotd2_blend\":\"add\"}";
        const int m = g.add("materials", mat);
        const size_t n = p.pos.size() / 3;
        const int a = g.floats(p.pos.data(), n, 3, Glb::kArrayBuffer, true);
        const int b = g.floats(p.nrm.data(), n, 3, Glb::kArrayBuffer);
        const int c = g.floats(p.uv.data(), n, 2, Glb::kArrayBuffer);
        prims += std::string(k ? "," : "") + "{\"attributes\":{\"POSITION\":" + std::to_string(a) + ",\"NORMAL\":" +
                 std::to_string(b) + ",\"TEXCOORD_0\":" + std::to_string(c) + "},\"material\":" + std::to_string(m) + "}";
    }
    const int mesh = g.add("meshes", "\"primitives\":[" + prims + "]");
    g.scene = {g.add("nodes", "\"name\":\"hit\",\"mesh\":" + std::to_string(mesh))};
    return g.write(path, err);
}

// one frame: a model, one part per material, mirrored into HOTD1's space and scaled; `bend`: a book's leaf as it turns (the
// port's page_turn: a quarter wave along its width, 4 high at 1)
bool hitFrame(CartFiles& files, const FilePart& at, double scale, std::vector<HitPart>& out, std::string& err, double bend = 0)
{
    const CartFiles::Pol* pol = files.pol(at.file);
    std::optional<Model> m;
    if (pol && at.index >= 0 && size_t(at.index) < pol->entries.size())
        m = parseModel(pol->data, pol->entries[size_t(at.index)].root, pol->entries[size_t(at.index)].end);
    if (!m) {
        err = at.file + " model " + std::to_string(at.index) + " cannot be read";
        return false;
    }
    for (const Chunk& c : m->chunks) {
        std::optional<Image> img = files.texture(at.file, c.texture >= 0 && c.texture < 0x10000 ? int(c.texture) : -1);
        if (!img) {
            err = at.file + ": a picture of model " + std::to_string(at.index) + " cannot be read";
            return false;
        }
        HitPart p;
        const BlendMode mode = blendMode(c);
        applyRenderAlpha(*img, {c.diffuse[0], c.diffuse[1], c.diffuse[2]}, mode);
        p.add = mode.kind == BlendMode::Add;
        p.solid = mode.kind == BlendMode::Opaque;
        p.alpha = mode.alpha;
        for (const Strip& s : c.strips)
            for (const auto& tri : stripTriangles(s))
                for (const Vertex* v : {tri[0], tri[2], tri[1]}) {   // (mirrored: the winding turned)
                    const double z = bend > 0 ? 0.000048 + std::sin(v->v[0] / 7.96069 * 1.57079632679) * 4.0 * bend : double(v->v[2]);
                    p.pos.insert(p.pos.end(), {float(v->v[0] * scale), float(v->v[1] * scale), float(-z * scale)});
                    p.nrm.insert(p.nrm.end(), {0.f, 1.f, 0.f});
                    p.uv.insert(p.uv.end(), {v->v[6], -v->v[7]});
                }
        // HOTD2 mirrors every second repeat (a stone spark is bright along its middle): bake the repeats into the picture
        const std::array<bool, 2> flip = flipUv(c);
        const size_t n = p.pos.size() / 3;
        if ((flip[0] || flip[1]) && n) {
            std::vector<double> uv(2 * n);
            double lo[2], hi[2] = {-1e300, -1e300};
            int rep[2];
            for (int a = 0; a < 2; ++a) {
                double min = 1e300;
                for (size_t i = 0; i < n; ++i) {
                    const float f = a == 0 ? p.uv[2 * i] : 1.0f + p.uv[2 * i + 1];
                    uv[2 * i + size_t(a)] = f;
                    min = std::min(min, double(f));
                }
                lo[a] = flip[size_t(a)] ? 2 * std::floor((min + 1e-6) / 2) : std::floor(min + 1e-6);
                for (size_t i = 0; i < n; ++i) {
                    uv[2 * i + size_t(a)] -= lo[a];
                    hi[a] = std::max(hi[a], uv[2 * i + size_t(a)]);
                }
                const double r = std::max(std::ceil(hi[a] - 1e-6), 1.0);
                if (!(r <= 16)) {
                    err = at.file + ": a picture repeats too often";
                    return false;
                }
                rep[a] = int(r);
            }
            Image t{img->w * rep[0], img->h * rep[1], {}};
            t.rgba.resize(size_t(t.w) * size_t(t.h) * 4);
            for (int y = 0; y < t.h; ++y)
                for (int x = 0; x < t.w; ++x) {
                    int sx = x % img->w, sy = y % img->h;
                    if (flip[0] && (x / img->w) % 2) sx = img->w - 1 - sx;
                    if (flip[1] && (y / img->h) % 2) sy = img->h - 1 - sy;
                    for (int k = 0; k < 4; ++k)
                        t.rgba[4 * (size_t(y) * size_t(t.w) + size_t(x)) + size_t(k)] =
                            img->rgba[4 * (size_t(sy) * size_t(img->w) + size_t(sx)) + size_t(k)];
                }
            for (size_t i = 0; i < 2 * n; ++i) p.uv[i] = float(uv[i] / rep[i % 2]);
            *img = std::move(t);
        }
        p.img = std::move(*img);
        out.push_back(std::move(p));
    }
    return true;
}

} // namespace

bool writeEffectGlb(CartFiles& files, const FilePart& at, const std::filesystem::path& path, std::string& err, double bend)
{
    std::vector<HitPart> parts;
    return hitFrame(files, at, 1.0, parts, err, bend) && writeHit(utf8(path), parts, err);
}

namespace {

BuildResult shotHits(const Cart& cart, const fs::path& root, const Progress& progress, std::string& err)
{
    struct Kind {
        const char* name;
        int first, frames;   // cartridge model ids
        double size;
        unsigned at;         // HOTD1's first id
        int slots;           // HOTD1's ids
    };
    // the hits on stone and the like, and on metal (water and map objects stay HOTD1's: the user, 12-24)
    static constexpr Kind kKinds[] = {{"other", 3875, 15, 1.0, 0x74, 22}, {"metal", 3700, 15, 1.0, 0x8A, 22}};
    const double screen = (640.0 / 480) / (496.0 / 384);
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    const std::map<int, FilePart> models = Tables(cart).models();
    std::error_code ec;
    fs::create_directories(root / "models", ec);
    if (ec) {
        err = "cannot make " + utf8(root) + ": " + ec.message();
        return BuildResult::Failed;
    }
    int total = 0, done = 0;
    for (const Kind& k : kKinds) total += k.frames;
    HitPart none;
    none.pos.assign(9, 0.f);
    none.nrm = {0, 1, 0, 0, 1, 0, 0, 1, 0};
    none.uv.assign(6, 0.f);
    none.img = Image{4, 4, std::vector<uint8_t>(64, 0)};
    if (!writeHit(utf8(root / "models" / "none.glb"), {none}, err)) return BuildResult::Failed;
    std::string ini = "; HOTD2's shot hits on the world, built from your own copy\r\n[mod]\r\nname = Shot Hits\r\nauthor = ReWrithe\r\n"
                      "version = 1\r\ntype = models\r\nmodels = both\r\nlighting = flat\r\n";
    char line[128];
    for (const Kind& k : kKinds) {
        for (int f = 0; f < k.frames; ++f) {
            std::snprintf(line, sizeof line, "%s_%02d.glb", k.name, f);
            if (progress && !progress(done++, total, line)) return BuildResult::Cancelled;
            const auto m = models.find(k.first + f);
            if (m == models.end()) {
                err = "model " + std::to_string(k.first + f) + " is not on the cartridge";
                return BuildResult::Failed;
            }
            std::vector<HitPart> parts;
            if (!hitFrame(files, m->second, screen * k.size, parts, err) || !writeHit(utf8(root / "models" / line), parts, err))
                return BuildResult::Failed;
        }
        for (int f = 0; f < k.slots; ++f) {   // (HOTD1's effects count the model up before the first draw)
            const int frame = f > 0 ? f - 1 : 0;
            char file[32];
            if (frame < k.frames)
                std::snprintf(file, sizeof file, "%s_%02d.glb", k.name, frame);
            else
                std::snprintf(file, sizeof file, "none.glb");
            std::snprintf(line, sizeof line, "\r\n[model]\r\nid = %x\r\nfile = models\\%s\r\nworld_hits = hotd2\r\n", k.at + unsigned(f), file);
            ini += line;
        }
    }
    std::erase(ini, '\r');   // (soundMember writes the CRLF)
    // the hits' sounds: stone and the like, and metal (the same samples as the PC version's BULLET_OTH1 / MET1)
    return soundMember(cart, root, {{"code_A0F401", "STAGE_COM", 17, 44100, ""}, {"code_A0F402", "STAGE_COM", 14, 44100, ""}}, ini,
                       progress, err);
}

} // namespace

namespace {

// the members that need nothing but the cartridge and are each one function (small_members.h)
struct Small {
    const char* name;
    MemberFn build;
};
constexpr Small kSmall[] = {
    {"items-hotd2", itemsMember},
    {"ranking-hud-hotd2", rankingMember},
    {"gun-flash-hotd2", gunFlashMember},
    {"blood-spray-hotd2", bloodSprayMember},
    {"blood-pool-hotd2", bloodPoolMember},
    {"crosshairs-hotd2", crosshairMember},
    {"name-entry-hotd2", nameEntryMember},
    {"gun-hotd2", gunSoundsMember},
    {"system-sounds-hotd2", systemSoundsMember},
    {"creature-voices-hotd2", creatureVoicesMember},
    {"civ-voices-hotd2", civVoicesMember},
    {"hud-hotd2", hudMember},
    {"game-over-hotd2", gameOverMember},
    {"title-hotd2", titleMember},
    {"subtitle-font-hotd2", subtitleFontMember},
    {"magician-hotd2", magicianMember},
    {"samson-strength", samsonStrengthMember},
};

} // namespace

namespace {

// the player's own Windows copy of the face HOTD2 draws its captions with ("" none: the game's letters)
std::string japaneseFont()
{
    const char* windows = std::getenv("SystemRoot");
    if (!windows || !*windows) return {};
    const fs::path font = fsPath(windows) / "Fonts" / "msgothic.ttc";
    std::error_code ec;
    if (!fs::is_regular_file(font, ec)) return {};
    const std::u8string u = font.u8string();
    return std::string(u.begin(), u.end());
}

} // namespace

std::vector<std::string> buildableMembers()
{
    std::vector<std::string> all{"shot-hits-hotd2", "music-hotd2", "characters-hotd2", "zombies-hotd2", "hostages-hotd2", "curien-goldman", "curien-goldman-zombie", "sophie-amy", "corpses-hotd2", "gun-model-hotd2",
                                 "cards-hotd2", "creatures-hotd2", "slugs-hotd2", "car-hotd2"};
    for (const Small& m : kSmall) all.push_back(m.name);
    return all;
}

BuildResult buildMember(const Cart& cart, const std::string& member, const std::string& outDir, const Progress& progress,
                        std::string& err, std::vector<std::string>* notes, Hotd1Data* hotd1,
                        const PcSource* pc)
{
    err.clear();
    const bool music = member == "music-hotd2";
    const bool characters = member == "characters-hotd2";
    const bool zombies = member == "zombies-hotd2", hostages = member == "hostages-hotd2";
    const bool goldman = member == "curien-goldman", goldmanZombie = member == "curien-goldman-zombie", amy = member == "sophie-amy";
    const bool rigs = zombies || hostages || goldman || goldmanZombie || amy;
    const bool corpses = member == "corpses-hotd2";
    const bool gunModel = member == "gun-model-hotd2";
    const bool cards = member == "cards-hotd2";
    const bool frogs = member == "creatures-hotd2";
    const bool car = member == "car-hotd2";
    const bool slugs = member == "slugs-hotd2";
    MemberFn small = nullptr;
    for (const Small& m : kSmall)
        if (member == m.name) small = m.build;
    const bool scene = member == "hotd1-recap", rig = isRecapRig(member), look = isRecapLook(member);
    const bool recap = scene || rig || look;
    if (recap && !pc) {
        err = member + " needs HOTD2's PC version";
        return BuildResult::Failed;
    }
    if (!small && !recap && !music && !characters && !rigs && !corpses && !gunModel && !cards && !frogs && !slugs && !car && member != "shot-hits-hotd2") {
        err = "unknown member " + member;
        return BuildResult::Failed;
    }
    const fs::path out = fsPath(outDir), dst = out / member, tmp = out / (member + ".new");
    std::error_code ec;
    fs::remove_all(tmp, ec);   // (a leftover of a killed build)
    BuildResult r = BuildResult::Failed;
    try {
        // Cancel is also seen inside a long step: asked with the last step told
        int done = 0, total = 0;
        std::string step = member;
        const Progress told = [&](int d, int t, const std::string& what) {
            done = d, total = t, step = what;
            return !progress || progress(d, t, what);
        };
        const CancelScope scope([&] { return !progress || progress(done, total, step); });
        std::vector<std::string> said;
        if ((corpses || gunModel || frogs || slugs || car || look) && !hotd1) {
            err = member + " needs HOTD1's own files";
            return BuildResult::Failed;
        }
        // the PC version's program and files, for the members the recap adds to
        PcGame game;
        if (pc && (characters || recap) && !game.open(*pc, err)) return BuildResult::Failed;
        r = small ? small(cart, tmp, told, said, err)
            : scene ? recapSceneMember(game, *pc, tmp, japaneseFont(), told, err)
            : rig ? recapRigMember(member, game, tmp, told, err)
            : look ? recapLookMember(member, game, *hotd1, tmp, told, err)
            : frogs ? frogsMember(cart, *hotd1, tmp, told, said, err)
            : slugs ? slugsMember(cart, *hotd1, tmp, told, said, err)
            : car ? carMember(cart, *hotd1, tmp, told, said, err)
            : cards ? cardsMember(cart, tmp, told, said, err, hotd1)
            : corpses ? corpsesMember(cart, *hotd1, tmp, told, said, err)
            : gunModel ? gunModelMember(cart, *hotd1, tmp, told, said, err)
            : rigs ? rigsMember(zombies ? RigSet::Zombies : hostages ? RigSet::Hostages : goldman ? RigSet::Goldman : goldmanZombie ? RigSet::GoldmanZombie : RigSet::Amy, cart, tmp, told, said, err, hotd1)
            : characters ? charactersMember(cart, tmp, told, said, err, pc ? &game : nullptr)
            : music    ? musicMember(cart, tmp, told, err)
                       : shotHits(cart, tmp, told, err);
        if (r == BuildResult::Ok && pc && member == "crosshairs-hotd2") {
            said.clear();   // (the note: the three sights are only in the PC version)
            if (!addPcCrosshairs(*pc, tmp, err)) r = BuildResult::Failed;
        }
        if (r == BuildResult::Ok && pc && member == "civ-voices-hotd2") {
            said.clear();   // (the note: the women's line is only in the PC version)
            if (!addPcThanks(cart, *pc, tmp, err)) r = BuildResult::Failed;
        }
        if (r == BuildResult::Ok && pc && music && (!addPcRecapSong(*pc, tmp, err) || !addPcModeSongs(*pc, tmp, err))) r = BuildResult::Failed;
        if (notes) *notes = std::move(said);
        if (r == BuildResult::Ok) {
            fs::remove_all(dst, ec);
            util::renameRetry(tmp, dst, ec);
            if (ec) err = "cannot put " + member + " in place: " + ec.message(), r = BuildResult::Failed;
        }
    } catch (const Cancelled&) {
        r = BuildResult::Cancelled;
    } catch (const std::bad_alloc&) {
        err = "not enough memory";
        r = BuildResult::Failed;
    } catch (const fs::filesystem_error& e) {
        err = e.what();
        r = BuildResult::Failed;
    }
    if (r != BuildResult::Ok) fs::remove_all(tmp, ec);
    return r;
}

} // namespace hotd::hotd2
