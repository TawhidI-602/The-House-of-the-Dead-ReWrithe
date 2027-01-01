// HOTD2 add-on: magician-hotd2: HOTD2's Magician on HOTD1's Magician: his 15 parts and 4 stumps, the 40-frame picture
// loops of his body, the eye scar (marked as blood), the afterimage, the fireball and shot effects, the aura and the
// weak-point panel. HOTD2's Magician has HOTD1's skeleton number for number, so every part goes on HOTD1's by z negated
// alone; the HOTD1 numbers below are HOTD1's model ids. In the cartridge's boss5 file each part's loop follows the
// part (frames = the part loops; overlay = a loop drawn over it). Ports of the prototype's buildpack.py (boss5),
// magseq.py, magfx.py, afterimagepack.py and barpack.py. Our own code.
#include "addon/hotd2/character.h"
#include "addon/hotd2/fx_glb.h"
#include "addon/hotd2/image_resize.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/part_glb.h"
#include "addon/hotd2/part_tris.h"
#include "addon/hotd2/scar_mark.h"
#include "addon/hotd2/small_members.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace hotd::hotd2 {

namespace {

constexpr int kFrames = 40;
struct Part {
    int node;
    const char* name;   // HOTD1's part
    uint32_t id;
    bool frames, overlay;
    int stump;          // its model in the boss5 file, or -1
    uint32_t stumpIds[2];
    int tag[2];         // the loop files' numbers: frames, overlay
};
constexpr Part kParts[] = {
    {1, "boss4_mune", 0x1c66, false, true, -1, {}, {0, 1632}},  {2, "boss4_kao", 0x1c21, false, true, -1, {}, {0, 1344}},
    {3, "boss4_katar", 0x1c27, false, true, 110, {0x1c28, 0x1c29}, {0, 1465}},
    {4, "boss4_uder", 0x1c72, true, true, -1, {}, {1755, 1795}},   {5, "boss4_ter01", 0x1c6c, false, true, -1, {}, {0, 1674}},
    {6, "boss4_katal", 0x1c24, true, true, -1, {}, {1384, 1424}},  {7, "boss4_udel", 0x1c6f, false, true, -1, {}, {0, 1715}},
    {8, "boss4_tel01", 0x1c69, false, false, -1, {}, {0, 0}}, {9, "boss4_kosi", 0x1c43, false, false, -1, {}, {0, 0}},
    {10, "boss4_momor", 0x1c63, false, true, 250, {0x1c64, 0x1c65}, {0, 1591}},
    {11, "boss4_hizar", 0x1c04, true, true, 380, {0x1c05, 0x1c06}, {1263, 1303}},
    {12, "boss4_asir01", 0x1bc2, false, true, -1, {}, {0, 1180}},
    {13, "boss4_momol", 0x1c60, true, true, 601, {0x1c61, 0x1c62}, {1510, 1550}},
    {14, "boss4_hizal", 0x1c01, false, true, -1, {}, {0, 1223}}, {15, "boss4_asil01", 0x1bbf, false, true, -1, {}, {0, 1099}}};
constexpr const char* kPol = "boss5.bin";
constexpr const char* kFxPol = "eff_boss5.bin";
constexpr int kAfterimage = 410;   // his flat picture, 9.6 x 28.8 (HOTD1 draws one in its place, turned 180 degrees)
constexpr int kAura = 0, kAuraFrames = 20;
constexpr int kBall = 102, kBallFrames = 50, kBallName = 0xB02;   // the fireball's sparks drawn in to a ball; the last one is the ball
constexpr int kBookPoses = 16;     // a leaf's shapes as it turns (kBossLeafPoses, game/hotd2magician.h)
constexpr int kBurstFrames = 21, kLightFrames = 39;
constexpr int kPanel = 24;         // the "Weakpoint" drawing in boss5's pictures

std::string hex(uint32_t v)
{
    char s[12];
    std::snprintf(s, sizeof s, "%x", unsigned(v));
    return s;
}

std::string numbered(const std::string& pattern, int k)
{
    char s[8];
    std::snprintf(s, sizeof s, "%02d", k);
    std::string out = pattern;
    out.replace(out.find("%02d"), 4, s);
    return out;
}

const char* const kUnlit = "lighting = source\nsource_light = 1,0\nscene_tint = 0\n";

struct Magician {
    CharacterBuilder& builder;
    const std::filesystem::path root;
    const Progress& progress;
    std::string& err;
    std::string ini;
    int done = 0, total = 0;
    bool cancelled = false;

    bool step(const std::string& what)
    {
        if (progress && !progress(done++, total, what)) cancelled = true;
        return !cancelled;
    }
    std::shared_ptr<Model> load(const char* pol, int index)
    {
        std::shared_ptr<Model> m = loadModel(builder, pol, index);
        if (!m) err = std::string(pol) + " model " + std::to_string(index) + " cannot be read";
        return m;
    }
    // boss5 model `index` as a part: HOTD1's space is HOTD2's with z negated
    bool part(const std::string& file, int index, const std::string& name, const PartExtra* extra = nullptr)
    {
        const std::shared_ptr<Model> m = load(kPol, index);
        if (!m || !step(file)) return false;
        const M3 mirror{{{1, 0, 0}, {0, 1, 0}, {0, 0, -1}}};
        return writePartGlb(root / "models" / file, builder.files(), kPol, partTriangles(*m), mirror, V3{0, 0, 0}, name, err, extra);
    }
    void section(const std::string& comment, const std::string& id, const std::string& lines)
    {
        ini += "\n[model]\n; " + comment + "\nid = " + id + "\n" + lines;
    }
};

bool parts(Magician& m)
{
    const Body* body = m.builder.body("boss5");
    std::vector<SkelNode> nodes;
    if (!body || !readSkeleton(m.builder.tables().block(), body->root, nodes, m.err)) {
        m.err = "the cartridge has no body boss5";
        return false;
    }
    for (const Part& p : kParts) {
        const auto at = size_t(p.node) < nodes.size() ? m.builder.models().find(int(nodes[size_t(p.node)].model))
                                                      : m.builder.models().end();
        if (at == m.builder.models().end() || at->second.file != kPol) {
            m.err = std::string(p.name) + " cannot be built";
            return false;
        }
        const int own = at->second.index;
        const std::string stem = std::string("boss5_") + p.name + "_o" + hex(p.id);
        PartExtra scar;
        if (p.node == 2) scar.overlay = magicianScar;
        if (!m.part(stem + ".glb", own, p.name, &scar)) return false;
        std::string lines = "flat = hit\nfile = models\\" + stem + ".glb\n";
        std::vector<std::pair<const char*, int>> loops;
        if (p.frames) loops.push_back({"frames", own});
        if (p.overlay) loops.push_back({"overlay", p.frames ? own + kFrames : own + 1});
        for (const auto& [key, first] : loops) {
            const int tag = p.tag[std::string(key) == "frames" ? 0 : 1];
            const std::string pattern = stem + "_l" + std::to_string(tag) + "_%02d.glb";
            for (int k = 0; k < kFrames; ++k)
                if (!m.part(numbered(pattern, k), first + k, p.name)) return false;
            lines += std::string(key) + " = models\\" + pattern + "\n";
        }
        if (!loops.empty()) lines += "frame_count = " + std::to_string(kFrames) + "\n";
        m.section("HOTD2's Magician, node " + std::to_string(p.node) + " -> HOTD1 " + p.name, hex(p.id), lines);
        for (int i = 0; p.stump >= 0 && i < 2; ++i) {
            const std::string name = std::string(p.name) + (i ? "_DD2" : "_DD");
            const std::string file = std::string("boss5_") + p.name + (i ? "_dd2_o" : "_dd_o") + hex(p.stumpIds[i]) + ".glb";
            if (!m.part(file, p.stump, name)) return false;
            m.section("node " + std::to_string(p.node) + " shot off -> HOTD1 " + name, hex(p.stumpIds[i]),
                      "flat = hit\nfile = models\\" + file + "\n");
        }
        m.builder.files().dropCache();
    }
    return true;
}

bool afterimage(Magician& m)
{
    const std::shared_ptr<Model> model = m.load(kPol, kAfterimage);
    const char* file = "boss5_afterimage_o1c20.glb";
    if (!model || !m.step(file)) return false;
    const M3 turned{{{-1, 0, 0}, {0, 1, 0}, {0, 0, -1}}};
    PartExtra added;
    added.additive = true;
    if (!writePartGlb(m.root / "models" / file, m.builder.files(), kPol, partTriangles(*model), turned, V3{0, 0, 0},
                      "boss5_afterimage", m.err, &added))
        return false;
    m.section("HOTD2's afterimage picture -> HOTD1 boss4_kage", "1c20", std::string("file = models\\") + file +
              "\nafterimage = hotd2\n");
    return true;
}

bool effects(Magician& m)
{
    struct Draw {
        uint32_t id;
        int frame, turn;
    };
    std::vector<Draw> draws;
    // HOTD1's fireball draws in (39 frames) then loops (15); its barrage shots loop 20
    for (int k = 0; k < 39; ++k) draws.push_back({0x1B98u + uint32_t(k), int(std::nearbyint(k * 49 / 38.0)), 0});
    for (int k = 0; k < 15; ++k) draws.push_back({0x1CABu + uint32_t(k), kBallFrames - 1, 0});
    for (int k = 0; k < 20; ++k) draws.push_back({0x1D21u + uint32_t(k), kBallFrames - 1, 18 * k});
    std::vector<std::string> written;
    for (const Draw& d : draws) {
        char file[40];
        if (d.turn)
            std::snprintf(file, sizeof file, "boss5_fx_%x_t%d.glb", kBallName + d.frame, d.turn);
        else
            std::snprintf(file, sizeof file, "boss5_fx_%x.glb", kBallName + d.frame);
        if (std::find(written.begin(), written.end(), file) == written.end()) {
            const std::shared_ptr<Model> model = m.load(kFxPol, kBall + d.frame);
            if (!model || !m.step(file)) return false;
            if (!writeFxGlb(m.root / "models" / file, m.builder.files(), kFxPol, *model, d.turn, {1, 1, 1}, 1.0, "fx", m.err))
                return false;
            written.push_back(file);
        }
        m.section("HOTD2's fireball, frame " + std::to_string(d.frame) + " -> HOTD1 " + hex(d.id), hex(d.id),
                  std::string("file = models\\") + file + "\n" + kUnlit);
    }
    for (int k = 0; k < kAuraFrames; ++k) {
        const std::string file = numbered("boss5_aura_%02d.glb", k);
        const std::shared_ptr<Model> model = m.load(kFxPol, kAura + k);
        if (!model || !m.step(file)) return false;
        if (!writeFxGlb(m.root / "models" / file, m.builder.files(), kFxPol, *model, 0, {1.0f, 0.25f, 0.0f}, 0.5, "aura", m.err))
            return false;
    }
    m.section("HOTD2's aura, one model a frame", "hotd2-magician-aura",
              std::string("file = models\\boss5_aura_00.glb\nframes = models\\boss5_aura_%02d.glb\nframe_count = 20\n") + kUnlit);
    return true;
}

// his death, the same routines in both games: the explosions on his body (0x74FC0 / 0x0C0889AC, 21 frames) and the last
// light (0x75200 / 0x0C088C04, 39 frames), frame for frame
bool death(Magician& m)
{
    struct Row {
        const char* what;
        uint32_t id;
        int first, frames;   // cartridge model ids
    };
    for (const Row& r : {Row{"burst", 0x1EB, 0xD2D, kBurstFrames}, Row{"light", 0x1CBA, 0x77C, kLightFrames}})
        for (int k = 0; k < r.frames; ++k) {
            const std::string file = numbered(std::string("boss5_") + r.what + "_%02d.glb", k);
            const auto at = m.builder.models().find(r.first + k);
            if (at == m.builder.models().end()) {
                m.err = "model " + std::to_string(r.first + k) + " is not on the cartridge";
                return false;
            }
            if (!m.step(file) || !writeEffectGlb(m.builder.files(), at->second, m.root / "models" / file, m.err)) return false;
            m.section(std::string("HOTD2's Magician dying: ") + r.what + " -> HOTD1 " + hex(r.id + uint32_t(k)), hex(r.id + uint32_t(k)),
                      "file = models\\" + file + "\n" + kUnlit);
        }
    return true;
}

// the book that opens before the fight (the port's boss_page, 0x0C080550): its cover, its leaf in the shapes of a turn, and
// his page (0x0C13F9D0: model 6903)
bool book(Magician& m)
{
    const auto one = [&](const std::string& file, const std::string& id, int model, double bend) {
        const auto at = m.builder.models().find(model);
        if (at == m.builder.models().end()) {
            m.err = "model " + std::to_string(model) + " is not on the cartridge";
            return false;
        }
        if (!m.step(file) || !writeEffectGlb(m.builder.files(), at->second, m.root / "models" / file, m.err, bend)) return false;
        m.section("HOTD2's book before a boss", id, "file = models\\" + file + "\n" + kUnlit);
        return true;
    };
    for (int k = 0; k <= kBookPoses; ++k)
        if (!one(numbered("book_leaf_%02d.glb", k), numbered("hotd2-boss-leaf-%02d", k), 0x779, double(k) / kBookPoses)) return false;
    return one("book_cover.glb", "hotd2-boss-cover", 0x778, 0) && one("book_page_magician.glb", "hotd2-boss-page", 6903, 0);
}

// HOTD2's panel is square on the screen: drawn whole in the middle of HOTD1's tall one (208 x 280, four times as fine)
bool panel(Magician& m)
{
    std::optional<Image> img = m.builder.files().texture(kPol, kPanel);
    if (!img || !m.step("weak-point_s1c9.png")) {
        if (!img) m.err = "the Magician's weak-point picture cannot be read";
        return false;
    }
    int x0 = img->w, y0 = img->h, x1 = -1, y1 = -1;
    for (int y = 0; y < img->h; ++y)
        for (int x = 0; x < img->w; ++x)
            if (img->rgba[4 * size_t(y * img->w + x) + 3]) x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
    if (x1 < 0) {
        m.err = "the Magician's weak-point picture is empty";
        return false;
    }
    Image cut{x1 - x0 + 1, y1 - y0 + 1, {}};
    for (int y = y0; y <= y1; ++y) {
        const uint8_t* row = &img->rgba[4 * size_t(y * img->w + x0)];
        cut.rgba.insert(cut.rgba.end(), row, row + 4 * size_t(cut.w));
    }
    constexpr int kW = 208, kH = 280, kSide = 192, k = 4;
    const Image big = resizeLanczosRgba(cut, kSide * k, kSide * k);
    Image out{kW * k, kH * k, std::vector<uint8_t>(size_t(kW * k) * size_t(kH * k) * 4, 0)};
    const int px = (kW - kSide) * k / 2, py = (kH - kSide) * k / 2;
    for (int y = 0; y < big.h; ++y)
        std::copy_n(&big.rgba[4 * size_t(y) * size_t(big.w)], 4 * size_t(big.w), &out.rgba[4 * size_t((py + y) * out.w + px)]);
    return writePng(m.root / "hud" / "weak-point_s1c9.png", out, m.err);
}

} // namespace

bool magicianRigLoops(CharacterBuilder& builder, const std::filesystem::path& root, std::string& lines, std::string& err)
{
    const Body* body = builder.body("boss5");
    std::vector<SkelNode> nodes;
    std::error_code ec;
    std::filesystem::create_directories(root / "parts" / "magician", ec);
    if (ec || !body || !readSkeleton(builder.tables().block(), body->root, nodes, err)) {
        err = "the Magician's loops cannot be built";
        return false;
    }
    lines = "; the veins and worms that crawl over him: a loop a part, one model a frame\r\n";
    for (const Part& p : kParts) {
        if (!p.overlay || size_t(p.node) >= nodes.size()) continue;
        const auto at = builder.models().find(int(nodes[size_t(p.node)].model));
        if (at == builder.models().end() || at->second.file != kPol) continue;
        // (a part with two loops: the rig's own mesh is the first one's first frame)
        const int first = at->second.index + (p.frames ? kFrames : 1);
        char name[24];
        std::snprintf(name, sizeof name, "n%02d_%%02d.glb", p.node);
        for (int k = 0; k < kFrames; ++k) {
            const std::shared_ptr<Model> m = loadModel(builder, kPol, first + k);
            const M3 same{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
            if (!m || !writePartGlb(root / "parts" / "magician" / numbered(name, k), builder.files(), kPol, partTriangles(*m), same, V3{0, 0, 0},
                                    p.name, err))
                return false;
        }
        char bone[8];
        std::snprintf(bone, sizeof bone, "%02d", p.node);
        lines += std::string("attach.") + bone + " = parts\\magician\\" + name + "\r\nattach_frames." + bone + " = " + std::to_string(kFrames) + "\r\n";
        builder.files().dropCache();
    }
    return true;
}

BuildResult magicianMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress,
                           std::vector<std::string>&, std::string& err)
{
    std::error_code ec;
    std::filesystem::create_directories(root / "models", ec);
    if (!ec) std::filesystem::create_directories(root / "hud", ec);
    if (ec) {
        err = "cannot make the member's folders: " + ec.message();
        return BuildResult::Failed;
    }
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    CharacterBuilder builder(cart, files);
    Magician m{builder, root, progress, err,
               "; HOTD2's Magician on HOTD1's Magician (built from your own HOTD2 copy; never share)\n[mod]\n"
               "name = Bosses: Magician (HOTD2 model)\nauthor = ReWrithe\nversion = 1\ntype = models\nmodels = both\n"
               "lighting = source\n"};
    for (const Part& p : kParts) m.total += 1 + kFrames * (int(p.frames) + int(p.overlay)) + (p.stump >= 0 ? 2 : 0);
    m.total += 1 + kBallFrames + 19 + kAuraFrames + kBurstFrames + kLightFrames + (kBookPoses + 3) + 1;
    const bool ok = parts(m) && afterimage(m) && effects(m) && death(m) && book(m) && panel(m) && writeText(root / "mod.ini", m.ini, err);
    return m.cancelled ? BuildResult::Cancelled : ok ? BuildResult::Ok : BuildResult::Failed;
}

} // namespace hotd::hotd2
