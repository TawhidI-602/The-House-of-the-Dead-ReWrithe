// HOTD2 add-on: the recap scene (recap_scene_member.h).
#include "addon/hotd2/recap_scene_member.h"

#include "addon/hotd2/body_data.h"
#include "addon/hotd2/evt_walk.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/static_glb.h"
#include "util/file64.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <memory>
#include <set>

namespace hotd::hotd2 {

namespace {

namespace fs = std::filesystem;

constexpr double kMirror = -1;   // the scene's x against HOTD2's (checked against the trailer: Rogan right of G)

struct Who {
    int kind;
    const char* name;
    const char* body;
    // HOTD1's own body shown when the pack's part is off: the arcade's body number ("" none)
    const char* standin;
};
const Who kWho[] = {{0x43, "rogan", "logan_hod1", "2"},     {0x42, "g", "hou_hod1", "13"},
                    {0x15, "samson", "samson", ""},         {0x41, "curien", "curien", "60"},
                    {0x53, "hangedman", "boss2_hod1", "50"}, {0x54, "hermit", "boss3_hod1", "64"},
                    {0x55, "magician", "boss4_hod1", "76"}, {0x3D, "goldman", "player_gold", ""}};
// HOTD1 motions that move like HOTD2's (matched by their joint angles)
const std::pair<int, int> kMotion[] = {{234, 293}, {237, 285}, {238, 288}, {217, 16},  {218, 16},  {216, 26},  {221, 57},
                                       {220, 40},  {222, 57},  {223, 55},  {142, 80},  {147, 91},  {145, 89},  {146, 90},
                                       {250, 541}, {251, 551}, {252, 550}, {243, 493}};
// the narration's lines, at its voices
const std::pair<int, const char*> kCaptions[] = {{233, "The curien case."},
                                                 {234, "2 AMS agents 'Rogan' and 'G'."},
                                                 {235, "Mad scientist Dr. Curien."},
                                                 {236, "Atrocious enemy one after another."},
                                                 {237, "Though wounded, Rogan and G kept on fighting."},
                                                 {238, "Formidable enemy."},
                                                 {239, "What awaited them at the end..."},
                                                 {240, "They thought they had solved the case..."}};
constexpr uint32_t kMusic = 0x10000014;   // sound\bgm\HOD1_ADV.wav
// skies: which models sky number 1 and 2 show (3: none)
const std::vector<int> kSky[4] = {{}, {6048, 6911}, {6049, 6912}, {}};
constexpr int kMoon = 4994;
constexpr int kWingFrame = 18;

struct Ini {
    std::string text;
    void line(const char* f, ...)
#ifdef __GNUC__
        __attribute__((format(printf, 2, 3)))
#endif
    {
        char b[768];
        va_list a;
        va_start(a, f);
        std::vsnprintf(b, sizeof b, f, a);
        va_end(a);
        text += b;
        text += '\n';
    }
};

double z(double v) { return v == 0 ? 0 : v; }   // (no "-0")

struct Actor {   // one body's model in the scene: its file and clips by motion number
    bool made = false;
    std::map<int, std::pair<std::string, int>> clips;   // motion -> name, 30 Hz frames
    std::map<int, std::array<double, 2>> ends;          // motion -> the root's x, z at its last frame
};

struct Builder {
    PcGame& game;
    fs::path root;
    std::string& err;
    std::map<std::string, Actor> actors;

    const Actor* actor(const std::string& body)
    {
        Actor& a = actors[body];
        if (a.made) return &a;
        const Body* b = game.body(body);
        CharacterModel model;
        CharacterStats stats;
        if (!b) {
            err = body + " is not in the PC version";
            return nullptr;
        }
        if (!buildBody(game, *b, model, stats, err) || !writeCharacterGlb(model, utf8Path(root / "models" / (body + ".glb")), err))
            return nullptr;
        for (const CharClip& c : model.clips) {
            a.clips.emplace(c.id, std::make_pair(c.name, c.frames));
            for (const ClipChannel& ch : c.channels)
                if (ch.node == 0 && !ch.rotation && ch.values.size() >= 3)
                    a.ends.emplace(c.id, std::array<double, 2>{ch.values[ch.values.size() - 3], ch.values.back()});
        }
        a.made = true;
        return &a;
    }

    // the model with this id from the PC version as <file>; `patch`: the skies'
    bool still(int id, const std::string& file, const StaticPatch& patch = {})
    {
        const auto at = game.models().find(id);
        if (at == game.models().end()) {
            err = "scenery model " + std::to_string(id) + " is not in the PC version";
            return false;
        }
        const std::string pol = at->second.file;
        const CartFiles::Pol* p = game.pol(pol);
        std::optional<Model> m;
        if (p && at->second.index >= 0 && size_t(at->second.index) < p->entries.size())
            m = parseModel(p->data, p->entries[size_t(at->second.index)].root, p->entries[size_t(at->second.index)].end);
        if (!m) {
            err = "the PC version's pol/" + pol + " cannot be read";
            return false;
        }
        const std::string name = std::to_string(at->second.index) + "_m" + std::to_string(id);
        return writeStaticGlb(root / "models" / file, *m, [&](int t) { return game.texture(pol, t); },
                              pol.substr(0, pol.size() - 4), name, err, patch);
    }
};

// HOTD2's sky chunks as its hardware draws them: the domes flip their picture on every repeat (baked: the picture beside
// its mirror image, u halved), the bands blend
StaticPatch skyPatch()
{
    return [](int texture, Image* img, std::vector<float>& uv) {
        if (texture == 41 || texture == 42) return true;
        if (texture != 82 && texture != 84) return false;
        Image wide{img->w * 2, img->h, std::vector<uint8_t>(img->rgba.size() * 2)};
        const size_t row = size_t(img->w) * 4;
        for (size_t y = 0; y < size_t(img->h); ++y) {
            std::memcpy(&wide.rgba[2 * row * y], &img->rgba[row * y], row);
            for (size_t x = 0; x < size_t(img->w); ++x)
                std::memcpy(&wide.rgba[2 * row * y + row + 4 * x], &img->rgba[row * y + 4 * (size_t(img->w) - 1 - x)], 4);
        }
        *img = std::move(wide);
        for (size_t i = 0; i < uv.size(); i += 2) uv[i] *= 0.5f;
        return false;
    };
}

struct Key {
    float t, v, out, in;
};
// cam\cp_demo2.bin: cameras 18..28, seven curves each (position, target, roll)
bool readCameras(const std::vector<uint8_t>& d, std::map<int, std::array<std::vector<Key>, 7>>& out)
{
    auto u32 = [&](size_t a) -> uint32_t {
        if (a + 4 > d.size()) return 0xFFFFFFFFu;
        uint32_t v;
        std::memcpy(&v, &d[a], 4);
        return v;
    };
    std::vector<uint32_t> offs;
    while (offs.size() < 256 && u32(4 * offs.size()) != 0xFFFFFFFFu) offs.push_back(u32(4 * offs.size()));
    const size_t area = 4 + 4 * offs.size();
    for (size_t k = 0; k < offs.size(); ++k)
        for (size_t c = 0; c < 7; ++c) {
            if (size_t(offs[k]) + 4 * c + 4 > d.size()) return false;
            const size_t o = area + 4 * size_t(u32(offs[k] + 4 * c));
            if (o + 4 > d.size()) return false;
            const size_t n = size_t(d[o]) | size_t(d[o + 1]) << 8;
            if (o + 4 + 16 * n > d.size()) return false;
            std::vector<Key>& keys = out[18 + int(k)][c];
            for (size_t i = 0; i < n; ++i) {
                Key key;
                std::memcpy(&key, &d[o + 4 + 16 * i], 16);
                if (!keys.empty() && key.t <= keys.back().t) continue;   // (the padding repeats the last key)
                keys.push_back(key);
            }
        }
    return !offs.empty();
}

double degrees(uint32_t pitch) { return -(double((int64_t(pitch) + 32768) % 65536) - 32768) * 360.0 / 65536.0; }

} // namespace

BuildResult recapSceneMember(PcGame& game, const PcSource& pc, const fs::path& root,
                             const std::string& font, const Progress& progress, std::string& err)
{
    std::error_code ec;
    for (const char* dir : {"models", "audio", "fonts"}) fs::create_directories(root / dir, ec);
    if (ec) {
        err = "cannot make " + utf8Path(root) + ": " + ec.message();
        return BuildResult::Failed;
    }
    const std::optional<std::vector<uint8_t>> events = pc.read("evt/adv2evtbl.bin"), camFile = pc.read("cam/cp_demo2.bin"),
                                              music = pc.read("sound/bgm/HOD1_ADV.wav");
    std::map<int, std::array<std::vector<Key>, 7>> cameras;
    RecapTimeline ev;
    if (!events || !camFile || !music || !readCameras(*camFile, cameras)) {
        err = "the recap's events, cameras or music cannot be read from the PC version";
        return BuildResult::Failed;
    }
    if (!walkRecap(*events, ev, err)) return BuildResult::Failed;
    game.sceneMotions(true);
    struct Off {
        PcGame& g;
        ~Off() { g.sceneMotions(false); }
    } off{game};
    Builder b{game, root, err, {}};
    const std::map<int, std::vector<int>> sections = game.recapSections();
    std::set<int> scenery;
    for (const auto& [s, models] : sections) scenery.insert(models.begin(), models.end());
    const int steps = int(scenery.size()) + 6 + int(ev.actors.size()) + 2;
    int done = 0;
    auto step = [&](const char* what) { return !progress || progress(done++, steps, what); };

    bool fontThere = false;
    if (!font.empty()) {
        fs::copy_file(fs::path(std::u8string(font.begin(), font.end())), root / "fonts" / "msgothic.ttc",
                      fs::copy_options::overwrite_existing, ec);
        fontThere = !ec;
        ec.clear();
    }

    Ini o;
    o.line("; HOTD1 Recap: HOTD2's real-time recap of HOTD1 (built from your own HOTD2 copy; never share)");
    o.line("[scene]");
    o.line("name = HOTD1 Recap");
    o.line("length = %d", ev.length);
    o.line("fov = 41.1\nnear = 0.8\nfar = 8000\nambient = 0.3\ndiffuse = 1.4\nintro = on\nmenu_filter = off\nclear = 0, 0, 0");
    o.line("rigs_with = hotd2-in-hotd1/characters-hotd2");
    // HOTD2 draws its captions with Windows' Japanese face: the player's own copy of it
    if (fontThere) o.line("caption_font = fonts/msgothic.ttc\ncaption_size = 30\ncaption_spacing = 0.18\ncaption_bold = on");
    o.line("%s", "");
    o.line("[environment]");
    for (const auto& e : ev.env) o.line("fog = %d, %d, %d, %d, %g, %g", e.t, e.fog[0], e.fog[1], e.fog[2], z(e.near_), z(e.far_));
    for (const auto& l : ev.light) o.line("light = %d, %g, %g, %g, %g", l.t, l.color[0], l.color[1], l.color[2], l.intensity);
    for (const auto& t : ev.lightTurn)
        o.line("light_dir = %d, %g, %g", t.t, z(degrees(t.pitch)), z(kMirror * t.yaw * 360.0 / 65536.0));
    std::map<int, RecapTimeline::Light> lights;
    for (const auto& l : ev.actorLight) lights[l.t] = l;   // (one key a frame: the last wins)
    for (const auto& [t, l] : lights) o.line("actor_light = %d, %g, %g, %g, %g", t, l.color[0], l.color[1], l.color[2], l.intensity);
    for (const auto& t : ev.actorTurn)
        o.line("actor_light_dir = %d, %g, %g", t.t, z(degrees(t.pitch)), z(kMirror * t.yaw * 360.0 / 65536.0));
    o.line("black = 0, %d", ev.cams.front().from - 1);   // (the date caption's black)
    for (const auto& [from, to] : ev.black) o.line("black = %d, %d", from, to);
    o.line("%s", "");

    // ---- the scenery, section by section
    for (const int m : scenery) {
        if (!step("scenery")) return BuildResult::Cancelled;
        const std::string file = "scenery_m" + std::to_string(m) + ".glb";
        if (!b.still(m, file)) return BuildResult::Failed;
        for (size_t k = 0; k < ev.sections.size(); ++k) {
            const auto [from, s] = ev.sections[k];
            const auto at = sections.find(s);
            if (at == sections.end() || std::find(at->second.begin(), at->second.end(), m) == at->second.end()) continue;
            o.line("[piece]\n; model %d, section %d\nfile = models/%s\nscale = %g, 1, 1\nfrom = %d\nto = %d", m, s, file.c_str(),
                   kMirror, from, k + 1 < ev.sections.size() ? ev.sections[k + 1].first - 1 : ev.length);
        }
    }
    o.line("%s", "");

    // ---- the skies and the moon
    for (const int m : {6048, 6049, 6911, 6912}) {
        if (!step("sky")) return BuildResult::Cancelled;
        if (!b.still(m, "sky_m" + std::to_string(m) + ".glb", skyPatch())) return BuildResult::Failed;
    }
    {
        int which = 1;
        bool on = false;
        std::vector<RecapTimeline::Sky> marks = ev.sky;
        std::stable_sort(marks.begin(), marks.end(), [](const auto& x, const auto& y) { return x.t < y.t; });
        for (size_t k = 0; k <= marks.size(); ++k) {
            const int t = k < marks.size() ? marks[k].t : ev.length;
            if (k < marks.size()) {
                if (marks[k].shows) on = marks[k].value != 0;
                else which = marks[k].value;
            }
            const int next = k + 1 < marks.size() ? marks[k + 1].t : k < marks.size() ? ev.length : t;
            if (!on || next <= t || which < 1 || which > 3) continue;
            for (const int m : kSky[which])
                o.line("[piece]\n; sky model %d\nfile = models/sky_m%d.glb\nsky = follow\nscale = %g, 1, 1\nfrom = %d\nto = %d", m, m,
                       kMirror, t, next - 1);
        }
    }
    const auto hang = std::find_if(ev.actors.begin(), ev.actors.end(), [](const RecapActor& r) { return r.kind == 0x53; });
    const bool loaded = std::any_of(ev.loaded.begin(), ev.loaded.end(), [](const auto& m) { return m.second == kMoon; });
    if (!step("sky")) return BuildResult::Cancelled;
    if (loaded && hang != ev.actors.end()) {
        // the moon, a flat square (its place is the boss's code's): stood up behind the Hangedman's first night shot
        if (!b.still(kMoon, "sky_m4994.glb")) return BuildResult::Failed;
        o.line("[piece]\n; model 4994: the moon (placed by eye)\nfile = models/sky_m4994.glb\nrotation = 90, 90, 0\n"
               "scale = 2.5\noffset = %g, 1300, 80\nfrom = %d\nto = %d", kMirror * 2760, hang->from, hang->to);
    }
    o.line("%s", "");

    // ---- the cameras
    const char* const curves[7] = {"pos.x", "pos.y", "pos.z", "target.x", "target.y", "target.z", "roll"};
    for (const auto& c : ev.cams) {
        const auto at = cameras.find(c.camera);
        if (at == cameras.end()) {
            err = "camera " + std::to_string(c.camera) + " is not in cp_demo2.bin";
            return BuildResult::Failed;
        }
        o.line("[camera]\n; camera %d\nfrom = %d\nto = %d\nstart = %d", c.camera, c.from, c.to, c.start);
        for (size_t i = 0; i < 7; ++i) {
            const double s = i == 0 || i == 3 || i == 6 ? kMirror : 1.0;
            for (const Key& k : at->second[i])
                o.line("%s = %g, %g, %g, %g", curves[i], k.t, z(k.v * s), z(k.out * s), z(k.in * s));
        }
        o.line("%s", "");
    }

    // ---- the actors
    bool wings = false, bats = false;
    for (const RecapActor& r : ev.actors) {
        const Who* who = nullptr;
        for (const Who& w : kWho)
            if (w.kind == r.kind) who = &w;
        if (!who) continue;
        if (!step(who->body)) return BuildResult::Cancelled;
        const Actor* a = b.actor(who->body);
        if (!a) return BuildResult::Failed;
        const std::string name = who->name;
        auto clip = [&](int motion) {
            const auto c = a->clips.find(motion);
            return c == a->clips.end() ? std::make_pair(std::string(), 0) : c->second;
        };
        // Dr. Curien's sub 1: already down (the motion's last frame, held). The game moves a body by its root's step from
        // frame to frame, so one that starts at the last frame lies with its root ON the record's place; the clip's own
        // root offset is taken off again (measured on the PC game's last two shots: the root 0.1, 0.3 off the record's place)
        const bool down = r.kind == 0x41 && r.sub == 1 && a->ends.count(r.motion) && clip(r.motion).second > 1;
        auto placed = [&] {
            double x = kMirror * r.pos[0], depth = r.pos[2];
            if (down) {
                const double turn = kMirror * r.yaw * 3.14159265358979323846 / 180, c = std::cos(turn), s = std::sin(turn);
                const double ex = kMirror * a->ends.at(r.motion)[0], ez = a->ends.at(r.motion)[1];
                x -= ex * c + ez * s, depth -= ez * c - ex * s;
            }
            o.line("pos = %g, %g, %g", z(x), r.pos[1], depth);
            o.line("rotation = 0, %g, 0", z(kMirror * r.yaw));
        };
        std::string params;
        for (uint16_t p : r.params) {
            char s[8];
            std::snprintf(s, sizeof s, "%s%x", params.empty() ? "" : " ", p);
            params += s;
        }
        o.line("[actor]\n; variant %d, record @%05x: type 0x%x kind 0x%02x sub %d motion %d params %s\nname = %s", r.variant, r.at,
               r.type, r.kind, r.sub, r.motion, params.c_str(), who->name);
        o.line("rig = models/%s.glb", who->body);
        if (name == "hangedman") {
            if (!wings) {
                const CartFiles::Pol* pol = game.pol("boss2_hane_hod1.bin");
                std::optional<Model> m;
                if (pol && size_t(kWingFrame) < pol->entries.size())
                    m = parseModel(pol->data, pol->entries[kWingFrame].root, pol->entries[kWingFrame].end);
                if (!m || !writeStaticGlb(root / "models" / "hangedman_wings.glb", *m,
                                          [&](int t) { return game.texture("boss2_hane_hod1.bin", t); }, "boss2_hane_hod1",
                                          "18_m2535", err))
                    return BuildResult::Failed;
                wings = true;
            }
            o.line("attach = 01, models/hangedman_wings.glb");
        }
        if (!clip(r.motion).first.empty()) o.line("clip = %s", clip(r.motion).first.c_str());
        o.line("loop = %s", r.type == 0x25 ? "on" : "off");
        const std::vector<std::pair<int, int>> list = r.walks ? walkerSteps(*events, r.path, r.motion) : std::vector<std::pair<int, int>>{};
        if (!list.empty()) {   // a walker's commands: one actor a step
            int at = r.from, k = 0;
            for (const auto& [motion, frames] : list) {
                if (at > r.to) break;
                const auto c = clip(motion);
                const int length = frames >= 0 ? frames
                                   : !c.first.empty() ? std::max(1, int(std::lround(double(c.second - 1) / 30.0 * 60))) : 30;
                if (k) o.line("\n[actor]\n; %s, step %d: motion %d\nname = %s\nrig = models/%s.glb", who->name, k, motion, who->name, who->body);
                if (!c.first.empty()) o.line("clip = %s", c.first.c_str());
                o.line("loop = %s\nfrom = %d\nto = %d", frames >= 0 ? "on" : "off", at, std::min(r.to, at + length - 1));
                placed();
                if (*who->standin) o.line("standin = %s\nstandin_rotation = 0, 180, 0", who->standin);
                at += length;
                ++k;
            }
            o.line("%s", "");
            continue;
        }
        if (down) o.line("clip_start = %g", (clip(r.motion).second - 1) / 30.0);
        o.line("from = %d\nto = %d", r.from, r.to);
        placed();
        if (*who->standin) {
            o.line("standin = %s", who->standin);
            for (const auto& [theirs, ours] : kMotion)
                if (theirs == r.motion) o.line("standin_motion = %d", ours);
            o.line("standin_loop = off\nstandin_rotation = 0, 180, 0");
        }
        o.line("%s", "");
        if (name == "hangedman" && r.variant == 5 && !bats) {
            // the bats round it (their spawns are the boss's code's): eight of HOTD2's circling, as the trailer's shot
            const Actor* bat = b.actor("zabat");
            if (!bat) return BuildResult::Failed;
            bats = true;
            for (int n = 0; n < 8; ++n) {
                o.line("[actor]\n; a bat round the Hangedman (approximation)\nname = bat%d\nrig = models/zabat.glb", n);
                if (!bat->clips.empty()) o.line("clip = %s", bat->clips.begin()->second.first.c_str());
                o.line("loop = on\nclip_start = %g\nfrom = %d\nto = %d", n * 0.13, r.from, r.to);
                const double radius = 40 + 12 * (n % 3), height = 10 + 9 * (n % 4);
                for (int k = 0; k < r.to - r.from + 60; k += 30) {
                    const double angle = (n * 45 + k * 0.8) * 3.14159265358979323846 / 180;
                    o.line("move = %d, %g, %g, %g", r.from + k, kMirror * r.pos[0] + radius * std::cos(angle), r.pos[1] + height,
                           r.pos[2] + radius * std::sin(angle));
                }
                o.line("%s", "");
            }
        }
    }

    // ---- music and captions
    if (!step("music")) return BuildResult::Cancelled;
    for (const auto& [t, sound] : ev.sounds) {
        if (sound != kMusic) continue;
        std::FILE* f = hotd::fopenLong(utf8Path(root / "audio" / "hod1_adv.wav"), "wb");
        const bool ok = f && std::fwrite(music->data(), 1, music->size(), f) == music->size();
        if (!f || std::fclose(f) != 0 || !ok) {
            err = "cannot write the recap's music";
            return BuildResult::Failed;
        }
        o.line("[sound]\n; sound\\bgm\\HOD1_ADV.wav\nfile = audio/hod1_adv.wav\nmusic = on\nat = %d\n", t);
        break;
    }
    std::vector<std::pair<int, int>> voices = ev.voices;
    std::sort(voices.begin(), voices.end());
    for (size_t k = 0; k < voices.size(); ++k)
        for (const auto& [voice, line] : kCaptions) {
            if (voice != voices[k].second) continue;
            const int t = voices[k].first, end = k + 1 < voices.size() ? std::min(t + 240, voices[k + 1].first - 1) : t + 240;
            o.line("[caption]\n; voice %d\ntext = %s\nfrom = %d\nto = %d\nfade = 12\nrect = 0, 410, 640, 30\n", voice, line, t, end);
        }

    const std::string mod = "; HOTD1 Recap: HOTD2's real-time recap of HOTD1 as a ReWrithe scene (built from your own HOTD2 copy)\n"
                            "[mod]\nname = HOTD1 Recap\nauthor = ReWrithe\nversion = 1\n"
                            "description = HOTD2's 3D recap of the first game (the red mansion, Rogan and G, the bosses) as an intro / "
                            "menu background\ntype = scene\ndefault = on\n";
    if (!writeText(root / "scene.ini", o.text, err) || !writeText(root / "mod.ini", mod, err)) return BuildResult::Failed;
    return BuildResult::Ok;
}

} // namespace hotd::hotd2
