// mods: the built-in mods' manifests (data\mods\<id>\mod.ini) and the game's own copies of them agree, every setting's
// default is one of its choices, every choice configures the mod (older values still read), mod.ini parsing
#include "check.h"
#include "render/afterimage.h"
#include "render/packflat.h"

#include "assets/mods.h"
#include "assets/shared_pictures.h"
#include "assets/rig.h"
#include "game/cosmods.h"
#include "game/jukebox.h"
#include "game/hotd2fx.h"
#include "game/hotd2magician.h"
#include "game/hud_mods.h"
#include "game/ragdoll.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>

namespace fs = std::filesystem;
using namespace hotd;

namespace {
// the shipped mods: <source>/mods/<category>/<mod> (modsfolder, 2026-12-19; they were in data/mods)
std::vector<ModRoot> shipped() { return {ModRoot{(fs::path(test::sourceDir()) / "mods").string(), true}}; }
const ModPack* byType(const std::vector<ModPack>& v, const std::string& t)
{
    for (const ModPack& p : v)
        if (p.type == t) return &p;
    return nullptr;
}
} // namespace

TEST(mods, manifests_well_formed)
{
    const auto packs = findModPacks(shipped());
    CHECK(packs.size() >= 5);
    std::set<std::string> ids;
    for (const ModPack& p : packs) {
        CHECK_MSG(ids.insert(p.id).second, p.id);
        CHECK_MSG(!p.name.empty() && p.name != p.id, p.id + ": no name in mod.ini");
        CHECK_MSG(!p.description.empty(), p.id + ": no description");
        CHECK_MSG(p.depth >= -1 && p.depth <= 1, p.id);
        CHECK_MSG(p.targets >= 1 && p.targets <= 3, p.id);
        std::set<std::string> keys;
        for (const ModSetting& s : p.settings) {
            CHECK_MSG(keys.insert(s.key).second, p.id + ": setting twice: " + s.key);
            CHECK_MSG(!s.label.empty() && !s.help.empty(), p.id + "." + s.key);
            CHECK_MSG(s.choices.size() >= 2, p.id + "." + s.key + ": fewer than two choices");
            CHECK_MSG(std::find(s.choices.begin(), s.choices.end(), s.def) != s.choices.end(),
                      p.id + "." + s.key + ": the default " + s.def + " is not a choice");
            std::set<std::string> ch(s.choices.begin(), s.choices.end());
            CHECK_MSG(ch.size() == s.choices.size(), p.id + "." + s.key + ": a choice twice");
        }
        if (p.type != "textures") CHECK_MSG(!p.defaultOn, p.id + ": a built-in mod on by default");
    }
    for (const char* t : {"ragdoll", "rainbowblood", "bighead", "hermithead"}) CHECK_MSG(byType(packs, t), t);
}

TEST(mods, builtin_copies_match_folders)
{
    // without data\mods the game makes the same mods itself (findMods' built-ins): the same texts and settings
    const std::string empty = test::tempDir("mods_none");
    const auto builtin = findMods({empty});
    const auto folders = findMods(shipped());
    for (const char* t : {"ragdoll", "rainbowblood", "bighead", "hermithead"}) {
        const ModPack* b = byType(builtin, t);
        const ModPack* f = byType(folders, t);
        if (!CHECK_MSG(b && f, t)) continue;
        CHECK(b->builtin && !f->builtin);
        CHECK_EQ(b->id, f->id);
        CHECK_EQ(b->name, f->name);
        CHECK_EQ(b->description, f->description);
        CHECK_EQ(b->defaultOn, f->defaultOn);
        if (!CHECK_EQ(b->settings.size(), f->settings.size())) continue;
        for (size_t i = 0; i < b->settings.size(); ++i) {
            const ModSetting &x = b->settings[i], &y = f->settings[i];
            CHECK_EQ(x.key, y.key);
            CHECK_MSG(x.label == y.label && x.def == y.def && x.help == y.help, std::string(t) + "." + x.key);
            CHECK_MSG(x.choices == y.choices, std::string(t) + "." + x.key + ": choices differ");
        }
    }
    // an older folder (a setting missing in its mod.ini): the built-in's setting is added after its own
    const fs::path old = fs::path(test::tempDir("mods_old")) / "ragdoll";
    fs::create_directories(old);
    std::ofstream(old / "mod.ini") << "[mod]\nname = Ragdoll\ntype = ragdoll\ndefault = off\n[settings]\n"
                                      "friction = Friction | Normal | Rough, Normal, Smooth | help\n";
    const auto withOld = findMods({old.parent_path().string()});
    const ModPack* r = byType(withOld, "ragdoll");
    if (CHECK(r)) {
        CHECK_EQ(r->settings.size(), byType(builtin, "ragdoll")->settings.size());
        CHECK_EQ(r->settings[0].key, std::string("friction"));
    }
}

TEST(mods, every_choice_configures)
{
    const auto packs = findMods(shipped());
    // Rainbow Blood
    const ModPack* rb = byType(packs, "rainbowblood");
    if (CHECK(rb)) {
        for (const ModSetting& s : rb->settings) {
            std::set<std::string> seen;
            for (const std::string& c : s.choices) {
                game::rainbowBloodConfigure(true, {{s.key, c}});
                game::magicianAfterimageConfigure(true, {{s.key, c}});
                const auto& r = game::rainbowBloodSettings();
                const auto& m = game::magicianAfterimageSettings();
                char b[160];
                std::snprintf(b, sizeof b, "%d %.3f %d %d %d %d %d", r.together, r.speed, r.creature, r.hud, r.menu, m.phase1, m.phase2);
                seen.insert(b);
                CHECK(r.on);
            }
            // each choice its own effect (afterimage colours: each its own colour)
            CHECK_MSG(seen.size() == s.choices.size(), "rainbow-blood." + s.key + ": two choices do the same");
        }
        // the old (v1.3.0) spelling still read
        game::rainbowBloodConfigure(true, {{"creature", "Own Colour Each"}});
        CHECK_EQ(game::rainbowBloodSettings().creature, 0);
        game::rainbowBloodConfigure(true, {{"creature", "Own Color Each"}});
        CHECK_EQ(game::rainbowBloodSettings().creature, 0);
        // the defaults (no values) are the manifest's defaults
        std::map<std::string, std::string> defs;
        for (const ModSetting& s : rb->settings) defs[s.key] = s.def;
        game::rainbowBloodConfigure(true, {});
        const auto a = game::rainbowBloodSettings();
        game::rainbowBloodConfigure(true, defs);
        const auto d = game::rainbowBloodSettings();
        CHECK(a.together == d.together && a.speed == d.speed && a.creature == d.creature && a.hud == d.hud && a.menu == d.menu);
        game::rainbowBloodConfigure(false, {});
        game::magicianAfterimageConfigure(false, {});
        CHECK(!game::rainbowBloodSettings().on);
    }
    // Big Head
    const ModPack* bh = byType(packs, "bighead");
    if (CHECK(bh)) {
        game::bigHeadConfigure(true, {{"size", "1.5x"}});
        CHECK_NEAR(game::bigHeadSettings().scale, 1.5, 1e-6);
        game::bigHeadConfigure(true, {{"size", "3x"}});
        CHECK_NEAR(game::bigHeadSettings().scale, 3.0, 1e-6);
        game::bigHeadConfigure(true, {{"size", "nonsense"}});
        CHECK_NEAR(game::bigHeadSettings().scale, 2.0, 1e-6);
        game::bigHeadConfigure(true, {{"who", "Enemies"}, {"bosses", "Off"}});
        CHECK(!game::bigHeadSettings().everyone && !game::bigHeadSettings().bosses);
        game::bigHeadConfigure(true, {});
        CHECK(game::bigHeadSettings().everyone && game::bigHeadSettings().bosses);
        game::bigHeadConfigure(false, {});
    }
    // Ragdoll: each Bodies Stay choice its own time, Arcade 0
    const ModPack* rd = byType(packs, "ragdoll");
    if (CHECK(rd)) {
        for (const ModSetting& s : rd->settings) {
            std::set<std::string> seen;
            for (const std::string& c : s.choices) {
                game::ragdollConfigure(true, {{s.key, c}});
                const auto& r = game::ragdollSettings();
                char b[96];
                std::snprintf(b, sizeof b, "%.3f %d %.3f %d", r.friction, r.stayFrames, r.gravity, r.dismember);
                seen.insert(b);
            }
            CHECK_MSG(seen.size() == s.choices.size(), "ragdoll." + s.key + ": two choices do the same");
        }
        game::ragdollConfigure(true, {{"stay", "Arcade"}});
        CHECK_EQ(game::ragdollSettings().stayFrames, 0);
        game::ragdollConfigure(true, {{"stay", "15 s"}});
        CHECK_EQ(game::ragdollSettings().stayFrames, 15 * 60);
        game::ragdollConfigure(false, {});
    }
}

TEST(mods, parsing)
{
    ModSetting s;
    CHECK(parseModSetting("size", "Head Size | 2x | 1.5x, 2x, 3x | How big", s));
    CHECK_EQ(s.key, std::string("size"));
    CHECK_EQ(s.label, std::string("Head Size"));
    CHECK_EQ(s.def, std::string("2x"));
    CHECK_EQ(s.choices.size(), size_t(3));
    CHECK_EQ(s.choices[0], std::string("1.5x"));
    CHECK_EQ(s.help, std::string("How big"));
    ModSetting t;
    CHECK(!parseModSetting("x", "just a label", t));
    CHECK_EQ(parseModDepth("auto"), -1);
    CHECK_EQ(parseModDepth(" Buffer "), 0);
    CHECK_EQ(parseModDepth("SORT"), 1);
    CHECK_EQ(parseModDepth("zbuffer"), -2);
    // a texture pack folder: mod.ini keys, comments after values, [recolour] rules, models = pc / arcade
    const fs::path root = test::tempDir("mods_parse");
    fs::create_directories(root / "MyPack" / "textures");
    std::ofstream(root / "MyPack" / "mod.ini") << "; comment\n[mod]\nname = My Pack ; trailing comment\nauthor = me\n"
                                                  "models = pc\ndepth = sort\ndefault = off\n[recolour]\nblood = #30C040\n"
                                                  "*-c1023 = tint #30C040\nzonbi_* = hue 90\n";
    std::ofstream(root / "MyPack" / "textures" / "world_p0517.png") << "x";
    fs::create_directories(root / "lang");   // (data/mods/lang: the languages' packs, never a mod)
    const auto v = findModPacks({root.string()});
    if (CHECK_EQ(v.size(), size_t(1))) {
        const ModPack& p = v[0];
        CHECK_EQ(p.id, std::string("MyPack"));
        CHECK_EQ(p.name, std::string("My Pack"));
        CHECK_EQ(p.author, std::string("me"));
        CHECK_EQ(p.targets, 1);
        CHECK_EQ(p.depth, 1);
        CHECK(!p.defaultOn);
        CHECK_EQ(p.bloodRgb, 0x30C040);
        CHECK_EQ(p.rules.size(), size_t(2));
        CHECK_EQ(p.pngs.size(), size_t(1));
        CHECK(p.pngs.count("p0517"));
        CHECK_EQ(modDepthFor(p, true), 1);
    }
    // depth: a mod's depth = switches what it draws (the engine's own check on a synthetic stage)
    CHECK_EQ(modDepthTest(), 0);
}

// bloodmask (2026-12-19): the blood shape file names (<id>-c1023.blood.png arcade, p<page>.blood.png PC) and what a folder scan makes of them
TEST(mods, blood_shape_names)
{
    std::string id;
    CHECK(bloodShapeKind("zombie_63749d296fdbe8ae-c1023.blood", id) == BloodShapeKind::Arcade);
    CHECK_EQ(id, std::string("63749d296fdbe8ae-c1023"));
    CHECK(bloodShapeKind("63749d296fdbe8ae-c01023.blood", id) == BloodShapeKind::Arcade);   // (leading zeros: the same ID)
    CHECK_EQ(id, std::string("63749d296fdbe8ae-c1023"));
    CHECK(bloodShapeKind("page_p0550.blood", id) == BloodShapeKind::PcMask);
    CHECK_EQ(id, std::string("p0550"));
    CHECK(bloodShapeKind("p0550.blood", id) == BloodShapeKind::PcMask);
    CHECK(bloodShapeKind("zombie_63749d296fdbe8ae-c1023", id) == BloodShapeKind::None);   // (a plain picture)
    CHECK(bloodShapeKind("world_p0550", id) == BloodShapeKind::None);
    CHECK(bloodShapeKind("zombie_63749d296fdbe8ae.blood", id) == BloodShapeKind::Bad);     // (arcade: only the blood colour entry)
    CHECK(bloodShapeKind("zombie_63749d296fdbe8ae-c500.blood", id) == BloodShapeKind::Bad);
    CHECK(bloodShapeKind("nonsense.blood", id) == BloodShapeKind::Bad);
    CHECK(id.empty());
    CHECK(bloodShapeKind(".blood", id) == BloodShapeKind::None);
}

TEST(mods, blood_shape_scan)
{
    const fs::path root = test::tempDir("mods_bloodshape");
    const fs::path tex = root / "BloodPack" / "textures";
    fs::create_directories(tex);
    std::ofstream(root / "BloodPack" / "mod.ini") << "[mod]\nname = Blood\n";
    for (const char* n : {"a_63749d296fdbe8ae-c1023.blood.png",   // a shape
                          "b_1111111111111111-c1023.blood.png",   // a shape whose plain picture is there too: left out
                          "b_1111111111111111-c1023.png", "world_p0550.png", "world_p0550.blood.png",   // a page and its mask
                          "p0551.blood.png",                       // a mask with no page picture: left out
                          "c_2222222222222222.blood.png"})         // not the blood colour entry: left out
        std::ofstream(tex / n) << "x";
    const auto v = findModPacks({root.string()});
    if (CHECK_EQ(v.size(), size_t(1))) {
        const ModPack& p = v[0];
        CHECK_EQ(p.bloodShapes.size(), size_t(1));
        CHECK(p.bloodShapes.count("63749d296fdbe8ae-c1023"));
        CHECK(p.pngs.count("63749d296fdbe8ae-c1023"));
        CHECK(!p.bloodShapes.count("1111111111111111-c1023"));
        CHECK(p.pngs.count("1111111111111111-c1023"));
        CHECK(p.pngs.count("p0550"));
        CHECK_EQ(p.bloodMasks.size(), size_t(1));
        CHECK(p.bloodMasks.count("p0550"));
        CHECK(!p.pngs.count("2222222222222222"));
    }
}

// hotd2fx: the HOTD2 Effects mod (game/hotd2fx.h): its folder and its built-in copy agree, every choice configures it,
// and HOTD2's corpse timings (HOTD2RE: 120 frames, 0.04 a frame; the pool's 58 frames)
TEST(mods, hotd2_effects)
{
    const auto folders = findMods(shipped()), builtins = findMods({test::tempDir("mods_none_fx")});
    const ModPack* f = byType(folders, "hotd2effects");
    const ModPack* b = byType(builtins, "hotd2effects");
    if (CHECK(f && b)) {
        CHECK(!f->builtin && b->builtin && !f->defaultOn && !b->defaultOn);
        CHECK_EQ(f->id, std::string("hotd2-effects"));
        CHECK_EQ(b->id, f->id);
        CHECK_EQ(b->name, f->name);
        CHECK_EQ(b->description, f->description);
        if (CHECK_EQ(b->settings.size(), f->settings.size()))
            for (size_t i = 0; i < b->settings.size(); ++i) {
                const ModSetting &x = b->settings[i], &y = f->settings[i];
                CHECK_MSG(x.key == y.key && x.label == y.label && x.def == y.def && x.help == y.help && x.choices == y.choices,
                          "hotd2-effects." + x.key);
            }
    }
    // the settings: defaults (nothing given = the mod.ini defaults), every choice, unknown values = the default
    game::hotd2fxConfigure(true, {});
    game::Hotd2FxSettings d = game::hotd2fxSettings();
    CHECK(d.on && d.sink && d.fade && d.pool && d.corpseFrames == 120);
    CHECK_NEAR(d.poolRadius, 6.0, 1e-6);
    game::hotd2fxConfigure(true, {{"sink", "Off"}, {"dissolve", "Off"}, {"time", "Arcade"}, {"pool", "Off"}, {"poolsize", "Small"}});
    d = game::hotd2fxSettings();
    CHECK(!d.sink && !d.fade && !d.pool && d.corpseFrames == 40);
    CHECK_NEAR(d.poolRadius, 4.0, 1e-6);
    game::hotd2fxConfigure(true, {{"poolsize", "Large"}, {"time", "nonsense"}});
    CHECK_NEAR(game::hotd2fxSettings().poolRadius, 8.5, 1e-6);
    CHECK_EQ(game::hotd2fxSettings().corpseFrames, 120);
    if (f)
        for (const ModSetting& s : f->settings)
            for (const std::string& c : s.choices) {
                game::hotd2fxConfigure(true, {{s.key, c}});
                const game::Hotd2FxSettings& x = game::hotd2fxSettings();
                const bool off = c == "Off";
                if (s.key == "sink") CHECK_MSG(x.sink == !off, "sink=" + c);
                if (s.key == "dissolve") CHECK_MSG(x.fade == !off, "dissolve=" + c);
                if (s.key == "pool") CHECK_MSG(x.pool == !off, "pool=" + c);
                if (s.key == "time") CHECK_MSG(x.corpseFrames == (c == "Arcade" ? 40 : 120), "time=" + c);
            }
    game::hotd2fxConfigure(false, {});
    CHECK(!game::hotd2fxSettings().on);
    // the timings: HOTD2's 120 frames at 0.04 a frame, the dissolve over the last third, the pool full at 58 frames
    game::Hotd2FxSettings s;
    s.on = true;
    CHECK(!game::hotd2fxCorpseLook(s, -1).drawn);
    CHECK(game::hotd2fxCorpseLook(s, 0).drawn && game::hotd2fxCorpseLook(s, 119).drawn);
    CHECK(!game::hotd2fxCorpseLook(s, 120).drawn);
    CHECK_NEAR(game::hotd2fxCorpseLook(s, 0).sink, 0.0, 1e-6);
    CHECK_NEAR(game::hotd2fxCorpseLook(s, 100).sink, 4.0, 1e-4);
    CHECK_EQ(int(game::hotd2fxCorpseLook(s, 79).dissolve), 0);
    CHECK(game::hotd2fxCorpseLook(s, 80).dissolve > 0);
    CHECK_EQ(int(game::hotd2fxCorpseLook(s, 119).dissolve), 255);
    for (int f2 = 81; f2 < 120; ++f2)
        CHECK(game::hotd2fxCorpseLook(s, f2).dissolve >= game::hotd2fxCorpseLook(s, f2 - 1).dissolve);
    CHECK(game::hotd2fxCorpseLook(s, 0).pool > 0 && game::hotd2fxCorpseLook(s, 0).pool < game::hotd2fxCorpseLook(s, 30).pool);
    CHECK_NEAR(game::hotd2fxCorpseLook(s, game::kPoolGrowFrames - 1).pool, s.poolRadius, 1e-5);
    CHECK_NEAR(game::hotd2fxCorpseLook(s, 110).pool, s.poolRadius, 1e-5);
    s.sink = s.fade = s.pool = false;
    const game::CorpseLook none = game::hotd2fxCorpseLook(s, 100);
    CHECK(none.drawn && none.sink == 0 && none.dissolve == 0 && none.pool == 0);
    s.corpseFrames = 40;
    CHECK(game::hotd2fxCorpseLook(s, 39).drawn && !game::hotd2fxCorpseLook(s, 40).drawn);
}

// hotd2fx #4 / #9: the bleeding bursts (5, 20 frames apart, 29 frames each, inside the corpse time) and the fade-in
TEST(mods, hotd2_effects_bleed_fadein)
{
    game::hotd2fxConfigure(true, {});
    CHECK(game::hotd2fxSettings().bleed && !game::hotd2fxSettings().fadeIn);
    game::hotd2fxConfigure(true, {{"bleed", "Off"}, {"fadein", "On"}});
    CHECK(!game::hotd2fxSettings().bleed && game::hotd2fxSettings().fadeIn);
    game::hotd2fxConfigure(false, {});
    game::Hotd2FxSettings s;
    s.on = true;
    CHECK_EQ(game::hotd2fxBurstFrame(s, 0, 0), 0);
    CHECK_EQ(game::hotd2fxBurstFrame(s, 28, 0), 28);
    CHECK_EQ(game::hotd2fxBurstFrame(s, 29, 0), -1);
    CHECK_EQ(game::hotd2fxBurstFrame(s, 19, 1), -1);
    CHECK_EQ(game::hotd2fxBurstFrame(s, 20, 1), 0);
    CHECK_EQ(game::hotd2fxBurstFrame(s, 85, 4), 5);
    CHECK_EQ(game::hotd2fxBurstFrame(s, 100, 5), -1);
    CHECK_EQ(game::hotd2fxBurstFrame(s, 120, 4), -1);   // (past the corpse time)
    s.corpseFrames = 40;
    CHECK_EQ(game::hotd2fxBurstFrame(s, 45, 2), -1);
    s.bleed = false;
    CHECK_EQ(game::hotd2fxBurstFrame(s, 0, 0), -1);
    CHECK_EQ(int(game::hotd2fxFadeIn(s, 0)), 0);   // (off by default)
    s.fadeIn = true;
    CHECK(game::hotd2fxFadeIn(s, 0) > 200);
    for (int f = 1; f < game::kFadeInFrames; ++f) CHECK(game::hotd2fxFadeIn(s, f) <= game::hotd2fxFadeIn(s, f - 1));
    CHECK_EQ(int(game::hotd2fxFadeIn(s, game::kFadeInFrames - 1)), 0);
    CHECK_EQ(int(game::hotd2fxFadeIn(s, 500)), 0);
}

// bossopt (user 2026-12-22: "the hotd2 magician has different afterimages"): HOTD2's afterimage look (render/afterimage.h,
// read from Hod2.exe 0x47D4A0 / 0x47D580): drawn 27 frames (fade 0xFF - 6 a frame, gone at <= 0x5A), colour 0.8 x the
// phase's colour while fade >= 128 (21 frames), 0.4 after; and a pack model's afterimage = hotd2 key
TEST(mods, hotd2_afterimage_look)
{
    int drawn = 0, bright = 0, dim = 0;
    for (int age = 0; age < 60; ++age) {
        const AfterimageLook l = hotd2Afterimage(age, 1, nullptr);
        if (!l.draw) continue;
        ++drawn;
        CHECK_MSG(l.rgb[2] == 0.0f && std::fabs(l.rgb[1] - 0.125f * l.rgb[0]) < 1e-6f, "red at age " + std::to_string(age));
        if (std::fabs(l.rgb[0] - 0.8f) < 1e-6f) ++bright;
        else if (std::fabs(l.rgb[0] - 0.4f) < 1e-6f) ++dim;
    }
    CHECK_EQ(drawn, 27);
    CHECK_EQ(bright, 21);
    CHECK_EQ(dim, 6);
    CHECK(!hotd2Afterimage(27, 1, nullptr).draw && hotd2Afterimage(26, 1, nullptr).draw && !hotd2Afterimage(-1, 1, nullptr).draw);
    const AfterimageLook blue = hotd2Afterimage(0, 0, nullptr), white = hotd2Afterimage(0, 2, nullptr);
    CHECK(blue.rgb[0] == 0.0f && std::fabs(blue.rgb[1] - 0.1f) < 1e-6f && std::fabs(blue.rgb[2] - 0.8f) < 1e-6f);
    CHECK(std::fabs(white.rgb[0] - 0.8f) < 1e-6f && white.rgb[0] == white.rgb[1] && white.rgb[1] == white.rgb[2]);
    const float pink[3] = {1.0f, 0.5f, 0.25f};   // (the Magician Afterimages mod's colour, scaled the same)
    const AfterimageLook own = hotd2Afterimage(22, 1, pink);
    CHECK(std::fabs(own.rgb[0] - 0.4f) < 1e-6f && std::fabs(own.rgb[1] - 0.2f) < 1e-6f && std::fabs(own.rgb[2] - 0.1f) < 1e-6f);
    // HOTD1's task: fade 0xFF - 5 before its first draw (age 0), 5 a frame
    CHECK_EQ(hotd1AfterimageAge(250), 0);
    CHECK_EQ(hotd1AfterimageAge(245), 1);
    CHECK_EQ(hotd1AfterimageAge(95), 31);
    // mod.ini: afterimage = hotd2 marks the model's key; hotd1 / none leaves it; a bad value is refused
    const fs::path root = test::tempDir("mods_afterimage"), dir = root / "ai";
    fs::create_directories(dir / "models");
    {
        std::ofstream o(dir / "models" / "q.obj");
        o << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    }
    {
        std::ofstream o(dir / "mod.ini");
        o << "[mod]\nname = Ai\ntype = models\nmodels = pc\n"
             "[model]\nid = 1c20\nfile = models\\q.obj\nafterimage = hotd2\n"
             "[model]\nid = 1c21\nfile = models\\q.obj\nafterimage = hotd1\n"
             "[model]\nid = 1c22\nfile = models\\q.obj\n";
    }
    StageData st;
    st.source = Source::PC;
    for (uint32_t k : {0x1C20u, 0x1C21u, 0x1C22u}) st.models[k].key = k;
    TexturePacks tp;
    tp.setActive(findModPacks({root.string()}));
    const StageReplacements r = tp.build(st);
    CHECK(r.models.count(0x1C20) && r.models.count(0x1C21) && r.models.count(0x1C22));
    CHECK(r.afterimageHotd2.count(0x1C20) && !r.afterimageHotd2.count(0x1C21) && !r.afterimageHotd2.count(0x1C22));
}

// bossopt (the HOTD2 Magician's "big dark-red layer"): HOTD1 draws the Magician's arms flat in entry 0x3BF; a pack model
// with flat = hit keeps only the white hit flash (entry 7); without the key every flat draw stays (as the original)
TEST(mods, flat_hit_only)
{
    CHECK(flatKept(7, true) && !flatKept(0x3BF, true) && !flatKept(0, true));
    CHECK(flatKept(7, false) && flatKept(0x3BF, false));
    const fs::path root = test::tempDir("mods_flathit"), dir = root / "fh";
    fs::create_directories(dir / "models");
    {
        std::ofstream o(dir / "models" / "q.obj");
        o << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    }
    {
        std::ofstream o(dir / "mod.ini");
        o << "[mod]\nname = Fh\ntype = models\nmodels = pc\n"
             "[model]\nid = 1c24\nfile = models\\q.obj\nflat = hit\n"
             "[model]\nid = 1c27\nfile = models\\q.obj\nflat = all\n"
             "[model]\nid = 1c66\nfile = models\\q.obj\n";
    }
    StageData st;
    st.source = Source::PC;
    for (uint32_t k : {0x1C24u, 0x1C27u, 0x1C66u}) st.models[k].key = k;
    TexturePacks tp;
    tp.setActive(findModPacks({root.string()}));
    const StageReplacements r = tp.build(st);
    CHECK(r.models.count(0x1C24) && r.models.count(0x1C27) && r.models.count(0x1C66));
    CHECK(r.flatHitOnly.count(0x1C24) && !r.flatHitOnly.count(0x1C27) && !r.flatHitOnly.count(0x1C66));
}

// fxanim (2026-12-21, the HOTD2 Magician's worms and veins): a [model]'s loop (frames = / overlay = / frame_count =) and a
// rig's loop attachment (attach_frames.<bone>): frame (game frame counter) mod N, the frame's own triangles
TEST(mods, model_loops)
{
    CHECK_EQ(frameFile("parts/worms_%02d.glb", 7), std::string("parts/worms_07.glb"));
    CHECK_EQ(frameFile("parts\\w%d.glb", 12), std::string("parts\\w12.glb"));
    CHECK_EQ(frameFile("p%c/w.glb", 1), std::string());          // (a % in a folder: not a pattern)
    CHECK_EQ(frameFile("w.glb", 1), std::string());
    CHECK_EQ(frameFile("w_%02d_%02d.glb", 1), std::string());     // (one number at most)
    const fs::path root = test::tempDir("mods_model_loops"), dir = root / "loops";
    fs::create_directories(dir / "models");
    auto tri = [&](const std::string& name, float x, float y) {   // one triangle at (x, y, 0)
        std::ofstream o(dir / "models" / name);
        o << "v " << x << " " << y << " 0\nv " << x + 1 << " " << y << " 0\nv " << x << " " << y + 1 << " 0\nf 1 2 3\n";
    };
    for (int f = 0; f < 3; ++f) tri("f_0" + std::to_string(f) + ".obj", 10.0f * float(f), 0), tri("o_0" + std::to_string(f) + ".obj", 0, 100.0f + float(f));
    tri("base.obj", -5, -5);
    {
        std::ofstream o(dir / "mod.ini");
        o << "[mod]\nname = Loops\ntype = models\nmodels = pc\n"
             "[model]\nid = 1\nframes = models\\f_%02d.obj\noverlay = models\\o_%02d.obj\nframe_count = 3\n"   // both in turn
             "[model]\nid = 2\nfile = models\\base.obj\noverlay = models\\o_%02d.obj\nframe_count = 3\n"      // a fixed part + its loop
             "[model]\nid = 3\nframes = models\\f_%02d.obj\nframe_count = 4\n"                               // frame 3 missing: left out
             "[model]\nid = 4\nframes = models\\f_%02d.obj\n";                                              // no count: left out
    }
    StageData st;
    st.source = Source::PC;
    for (uint32_t k = 1; k <= 4; ++k) st.models[k].key = k;
    TexturePacks tp;
    tp.setActive(findModPacks({root.string()}));
    const StageReplacements r = tp.build(st);
    CHECK(!r.models.count(3) && !r.models.count(4));
    // the frame the renderer draws for a game frame counter (Renderer::draw: animFrameOf over animFrames + 1)
    auto drawn = [&](uint32_t id, uint64_t counter) -> const std::vector<Vertex>* {
        auto m = r.models.find(id);
        if (m == r.models.end()) return nullptr;
        auto a = r.animFrames.find(id);
        const int n = a == r.animFrames.end() ? 1 : int(a->second.size()) + 1;
        const int f = animFrameOf(counter, n);
        return f == 0 ? &m->second : &a->second[size_t(f - 1)].verts;
    };
    if (CHECK(r.animFrames.count(1) && r.animFrames.count(2)) && CHECK_EQ(r.animFrames.at(1).size(), size_t(2))) {
        for (uint64_t c : {0ull, 1ull, 2ull, 3ull, 4ull, 5ull, 299ull, 1000000007ull}) {
            const std::vector<Vertex>* v1 = drawn(1, c);
            const std::vector<Vertex>* v2 = drawn(2, c);
            const int want = int(c % 3);
            if (!CHECK(v1 && v2 && v1->size() == 6 && v2->size() == 6)) break;
            CHECK_MSG((*v1)[0].pos[0] == 10.0f * float(want) && (*v1)[3].pos[1] == 100.0f + float(want), "model 1 at counter " + std::to_string(c));
            CHECK_MSG((*v2)[0].pos[0] == -5.0f && (*v2)[3].pos[1] == 100.0f + float(want), "model 2 at counter " + std::to_string(c));
        }
    }
    // a rig's loop attachment: triangles of the other frames hidden
    rig::RigModel rm;
    rm.triLoop = {0, 3u << 16 | 0, 3u << 16 | 1, 3u << 16 | 2};
    for (uint64_t c : {0ull, 1ull, 2ull, 3ull, 7ull}) {
        std::vector<char> shown;
        rig::hideLoopFrames(rm, c, shown);
        const std::vector<char> want = {1, char(c % 3 == 0), char(c % 3 == 1), char(c % 3 == 2)};
        CHECK_MSG(shown == want, "rig loop at counter " + std::to_string(c));
    }
    // mod.ini: attach_frames.<bone> before or after its attach line
    {
        std::ofstream o(dir / "mod.ini");
        o << "[mod]\nname = Loops\ntype = models\n[rig]\nfile = rig.glb\nreplaces = magician\nattach_frames.arm = 40\nattach.arm = w_%02d.glb\n"
             "attach.leg = l_%02d.glb\nattach_frames.leg = 12\nattach.head = h.glb\nattach_frames.bad = 1\n";
    }
    std::ofstream(dir / "rig.glb") << "x";
    const std::vector<ModPack> v = findModPacks({root.string()});
    if (CHECK_EQ(v.size(), size_t(1)) && CHECK_EQ(v[0].rigs.size(), size_t(1)) && CHECK_EQ(v[0].rigs[0].attach.size(), size_t(3))) {
        const auto& at = v[0].rigs[0].attach;
        CHECK(at[0].first == "arm" && at[0].frames == 40 && at[1].first == "leg" && at[1].frames == 12 && at[2].frames == 0);
    }
}

// fe2 (user 2026-12-22: "the jukebox doesnt account for hotd2"; the HOTD2 Gallery's Cut-scenes "only include the
// hotd2-hotd1 recap"): which On mods are HOTD2's (their own word, a [character]'s, or another member of their pack's),
// and the Jukebox's HOTD2 list from those mods' music\ folders (track order, titles from the file names)
TEST(mods, hotd2_music_and_scenes)
{
    namespace fs = std::filesystem;
    ModPack chars, music, scene, other, lone;
    chars.id = "h2/characters", chars.parent = "h2";
    ModPack::CharDef d;
    d.name = "James", d.franchise = 2;
    chars.chars.push_back(d);
    music.id = "h2/music", music.parent = "h2";
    scene.id = "h2/recap", scene.parent = "h2";
    other.id = "p/music", other.parent = "p";
    lone.id = "solo", lone.franchise = 2;
    const std::vector<ModPack> on = {chars, music, scene, other, lone};
    CHECK(modIsHotd2(chars, on));
    CHECK(modIsHotd2(music, on));    // (its pack's characters say HOTD2)
    CHECK(modIsHotd2(scene, on));
    CHECK(!modIsHotd2(other, on));   // (another pack)
    CHECK(modIsHotd2(lone, on));     // ([mod] franchise = HOTD2)
    CHECK(!modIsHotd2(music, {music, other}));   // (its characters' member Off: nothing says HOTD2)
    using game::Jukebox;
    CHECK_EQ(Jukebox::songTitle("chapter1"), std::string("Chapter 1"));
    CHECK_EQ(Jukebox::songTitle("final_boss"), std::string("Final Boss"));
    CHECK_EQ(Jukebox::songTitle("name_entry_menu"), std::string("Name Entry Menu"));
    const fs::path dir = fs::temp_directory_path() / "hotd_unit_fe2_music";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir / "music", ec);
    for (const char* f : {"track12_chapter4.wav", "track03_chapter1.ogg", "track13_chapter4.wav", "notes.txt", "cue12_shot.wav"})
        std::ofstream(dir / "music" / f) << "x";
    Jukebox jb;
    CHECK(!jb.hasCategory(Jukebox::kHotd2));   // (no songs: no HOTD2 tab)
    jb.setHotd2Music({{dir.string(), "HOTD2 music"}});
    CHECK(jb.hasCategory(Jukebox::kHotd2));
    const auto& l = jb.list(Jukebox::kPc, Jukebox::kHotd2);
    if (CHECK_EQ(l.size(), size_t(3))) {
        CHECK_EQ(l[0].title, std::string("Chapter 1"));
        CHECK_EQ(l[0].number, std::string("Track 03"));
        CHECK_EQ(l[0].track, 3);
        CHECK_EQ(l[1].title, std::string("Chapter 4"));
        CHECK_EQ(l[2].title, std::string("Chapter 4 (Track 13)"));
        CHECK(!l[0].file.empty() && l[0].info.find("HOTD2 music") != std::string::npos);
    }
    CHECK_EQ(jb.list(Jukebox::kArcade, Jukebox::kHotd2).size(), l.size());   // (the same list with either source)
    jb.setCategory(Jukebox::kHotd2);
    CHECK_EQ(jb.category, int(Jukebox::kHotd2));
    jb.setHotd2Music({});
    CHECK(!jb.hasCategory(Jukebox::kHotd2) && jb.category == Jukebox::kMusic);   // (gone: back on Music)
    jb.setCategory(Jukebox::kHotd2);
    CHECK_EQ(jb.category, int(Jukebox::kMusic));   // (an empty HOTD2 list is not offered)
    fs::remove_all(dir, ec);
}

// names (user 2026-12-22: "then seperate them all into the hotd2 tab"): a mod's jukebox\ folder lists its songs as they
// are, in songs.ini's order with its titles and places (a song the folder lacks left out), then the other files by
// name; the mod's HOTD1 track files are not listed again; a WAV's length from its header
TEST(mods, hotd2_jukebox_folder)
{
    using game::Jukebox;
    const fs::path dir = fs::temp_directory_path() / "hotd_unit_names_jukebox", other = dir / "other";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir / "jukebox", ec);
    fs::create_directories(dir / "music", ec);
    fs::create_directories(other / "music", ec);
    auto wav = [](const fs::path& p, uint32_t rate, uint32_t bytes) {   // 16-bit stereo PCM: byte rate = rate * 4
        std::ofstream f(p, std::ios::binary);
        auto u32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) f.put(char(v >> (8 * i))); };
        auto u16 = [&](uint16_t v) { f.put(char(v)); f.put(char(v >> 8)); };
        f.write("RIFF", 4); u32(36 + 8 + bytes); f.write("WAVE", 4);
        f.write("LIST", 4); u32(3); f.write("abc", 3); f.put(0);   // (an odd-sized chunk before fmt: skipped with its pad)
        f.write("fmt ", 4); u32(16); u16(1); u16(2); u32(rate); u32(rate * 4); u16(4); u16(16);
        f.write("data", 4); u32(bytes);
        f << std::string(bytes, '\0');
    };
    wav(dir / "jukebox" / "ST1_AR.wav", 22050, 22050 * 4 * 2);   // 2 s
    wav(dir / "jukebox" / "ADV_AR.wav", 22050, 22050 * 4 / 2);   // 0.5 s
    std::ofstream(dir / "jukebox" / "EXTRA.ogg") << "x";
    std::ofstream(dir / "jukebox" / "notes.txt") << "x";
    std::ofstream(dir / "music" / "track03_chapter1.wav") << "x";
    std::ofstream(other / "music" / "track05_game_over.wav") << "x";
    std::ofstream(dir / "jukebox" / "songs.ini") << "; title | where\n"
                                                    "st1_ar.wav = Tragedy Again (arcade) | Chapter 1\n"
                                                    "MISSING.wav = Not There | nowhere\n"
                                                    "ADV_AR.wav = THE HOUSE OF THE DEAD 2 (ADVERTISE)\n";
    const auto songs = Jukebox::jukeboxFolder((dir / "jukebox").string(), "HOTD2 music");
    if (CHECK_EQ(songs.size(), size_t(3))) {
        CHECK_EQ(songs[0].title, std::string("Tragedy Again (arcade)"));
        CHECK_EQ(songs[0].number, std::string("ST1_AR"));
        CHECK(std::fabs(songs[0].length - 2.0) < 1e-9);
        CHECK(songs[0].info.rfind("Chapter 1: ST1_AR.wav, 0:02", 0) == 0);
        CHECK(songs[0].streams() && songs[0].track < 0);
        CHECK_EQ(songs[1].title, std::string("THE HOUSE OF THE DEAD 2 (ADVERTISE)"));
        CHECK(std::fabs(songs[1].length - 0.5) < 1e-9);
        CHECK_EQ(songs[2].title, std::string("EXTRA"));   // (not in songs.ini: by its name)
        CHECK_EQ(songs[2].length, 0.0);
    }
    CHECK_EQ(Jukebox::wavSeconds((dir / "jukebox" / "EXTRA.ogg").string()), 0.0);
    CHECK(Jukebox::jukeboxFolder((other / "jukebox").string(), "x").empty());   // (no folder: nothing)
    Jukebox jb;
    jb.setHotd2Music({{dir.string(), "HOTD2 music"}, {other.string(), "Other"}});
    const auto& l = jb.list(Jukebox::kPc, Jukebox::kHotd2);
    if (CHECK_EQ(l.size(), size_t(4))) {   // the jukebox's 3, not its track03; the other mod's track by its track
        CHECK_EQ(l[0].title, std::string("Tragedy Again (arcade)"));
        CHECK_EQ(l[3].title, std::string("Game Over"));
        CHECK_EQ(l[3].number, std::string("Track 05"));
    }
    fs::remove_all(dir, ec);
}

// h2play (user 2026-12-22): HOTD2's Magician's last move (Hod2.exe 0x47D6A0: phase 3: white afterimages, the aura) on
// HOTD1's states, and the afterimages put between two of HOTD1's
TEST(mods, hotd2_magician_last_move)
{
    CHECK(game::hotd2MagicianLast(6, -1));        // the barrage
    CHECK(game::hotd2MagicianLast(3, 6));         // the flight to it
    CHECK(!game::hotd2MagicianLast(3, 5));        // a flight to the swoops: red as before
    CHECK(!game::hotd2MagicianLast(4, 6) && !game::hotd2MagicianLast(5, 6) && !game::hotd2MagicianLast(1, 6));
    // the book before his fight, as HOTD2's turns (the port's boss_page: a leaf every five frames from 15, the cover 0x300 a
    // frame, the others 0x200, over at half; at 80 the page comes in 30 frames, the rest shrinks away in 6, the name in 60)
    CHECK_EQ(game::hotd2BossLeaf(0, 14).angle, 0);
    CHECK_EQ(game::hotd2BossLeaf(0, 15).angle, -0x300);
    CHECK_EQ(game::hotd2BossLeaf(5, 40).angle, -0x200);
    CHECK_EQ(game::hotd2BossLeaf(0, 79).angle, -0x8000);
    CHECK(!game::hotd2BossLeaf(1, 51).over && game::hotd2BossLeaf(1, 52).over);
    CHECK_EQ(game::hotd2BossLeaf(6, 79).angle, 0);
    CHECK(game::hotd2BossLeaf(6, 79).coming == 0.0f && game::hotd2BossLeaf(6, 109).coming == 1.0f && game::hotd2BossLeaf(6, 109).scale == 2.0f);
    CHECK(game::hotd2BossLeaf(7, 79).scale == 1.0f && game::hotd2BossLeaf(7, 86).scale == 0.0f);
    CHECK_EQ(game::hotd2BossLeafPose(0), 0);
    CHECK_EQ(game::hotd2BossLeafPose(-0x4000), game::kBossLeafPoses);
    CHECK_EQ(game::hotd2BossLeafPose(-0x8000), 0);
    CHECK(game::hotd2BossText(80) == 0.0f && game::hotd2BossText(140) == 1.0f);
    // HOTD1's veins (four loops of 25) are not drawn over HOTD2's body; its own parts are
    CHECK(game::hotd1MagicianVein(0x1C07) && game::hotd1MagicianVein(0x1C1F) && game::hotd1MagicianVein(0x1C2A) && game::hotd1MagicianVein(0x1C8D));
    CHECK(!game::hotd1MagicianVein(0x1C20) && !game::hotd1MagicianVein(0x1C21) && !game::hotd1MagicianVein(0x1C43) && !game::hotd1MagicianVein(0x1C60) && !game::hotd1MagicianVein(0x1C72));
    CHECK(game::hotd2ImagesBetween(3, 7) == (std::vector<int>{4, 5, 6}));
    CHECK(game::hotd2ImagesBetween(3, 4).empty() && game::hotd2ImagesBetween(5, 5).empty());
    CHECK(game::hotd2ImagesBetween(0, 40).empty());   // (another flight's)
    const AfterimageLook w = hotd2Afterimage(0, 2, nullptr);
    CHECK(w.draw && w.rgb[0] == w.rgb[1] && w.rgb[1] == w.rgb[2]);   // (white)
}

// h2play: a HOTD2 Effects corpse: lying is every part near its floor (a pool starts then), not standing, falling or far under it
TEST(mods, hotd2_effects_lying)
{
    CHECK(game::hotd2fxLies(-25.0f + 0.5f, -25.0f + 3.0f, -25.0f));
    CHECK(!game::hotd2fxLies(-25.0f + 0.5f, -25.0f + 14.0f, -25.0f));
    CHECK(!game::hotd2fxLies(-76.0f, -73.0f, -25.0f));   // (fallen off the bridge: no pool in the air over it)
}

// h2body: a pack model with sides = front is drawn from its front only (the pool's bursting bubbles); without the key as before
TEST(mods, sides_front_only)
{
    const fs::path root = test::tempDir("mods_sides"), dir = root / "sf";
    fs::create_directories(dir / "models");
    {
        std::ofstream o(dir / "models" / "q.obj");
        o << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    }
    {
        std::ofstream o(dir / "mod.ini");
        o << "[mod]\nname = Sf\ntype = models\nmodels = pc\n"
             "[model]\nid = 1c24\nfile = models\\q.obj\nsides = front\n"
             "[model]\nid = 1c27\nfile = models\\q.obj\nsides = both\n"
             "[model]\nid = 1c66\nfile = models\\q.obj\n";
    }
    StageData st;
    st.source = Source::PC;
    for (uint32_t k : {0x1C24u, 0x1C27u, 0x1C66u}) st.models[k].key = k;
    TexturePacks tp;
    tp.setActive(findModPacks({root.string()}));
    const StageReplacements r = tp.build(st);
    CHECK(r.models.count(0x1C24) && r.models.count(0x1C27) && r.models.count(0x1C66));
    CHECK(r.frontOnly.count(0x1C24) && !r.frontOnly.count(0x1C27) && !r.frontOnly.count(0x1C66));
}

// h2body: HOTD2's pool sequence, against the numbers of its program (0x0C02DB0C / 0x0C02D9F8 / 0x0C02D8A8: angles in 1/65536 turns
// from a counter, 16384 / 120 a frame spreading, 16384 / 40 fading): sizes, the four lumps of foam, the fade, its length
TEST(mods, hotd2_effects_pool_sequence)
{
    const double turn = 6.283185307179586 / 65536.0;
    for (int f = 0; f < 120; ++f) {
        const double ang = std::floor((119 - f) * 16384.0 / 120.0) * turn;   // (its counter: 120 at the start, one less before each draw)
        const game::PoolLook l = game::hotd2fxPoolLook(f);
        CHECK(l.drawn && l.foams == 4);
        CHECK_NEAR(l.size, std::cos(ang), 2e-4);
        CHECK_NEAR(l.alpha, 1.0, 1e-6);
        const double in = 2 * std::sin(ang);
        const double want[4][3] = {{in, 2 * in, 0}, {-in, 2 * in, 8}, {in, -2 * in, 24}, {-in, -2 * in, 16}};
        for (int k = 0; k < 4; ++k) {
            CHECK_NEAR(l.foam[k].x, want[k][0], 1e-3);
            CHECK_NEAR(l.foam[k].z, want[k][1], 1e-3);
            CHECK_NEAR(l.foam[k].scale, 0.5, 1e-6);
            CHECK_EQ(l.foam[k].ahead, int(want[k][2]));
        }
    }
    for (int f = 120; f < 189; ++f) {
        const game::PoolLook l = game::hotd2fxPoolLook(f);
        const int k = std::max(0, f - 149);   // (its fade counter: 1 at the first fading frame)
        CHECK(l.drawn && l.foams == 1);
        CHECK_NEAR(l.foam[0].scale, 0.3, 1e-6);
        CHECK_NEAR(l.foam[0].x, 0.0, 1e-6);
        CHECK_NEAR(l.size, std::cos(std::floor(k * 16384.0 / 40.0) * turn), 2e-4);
        CHECK_NEAR(l.alpha, 1.0 - 0.025 * k, 1e-5);
    }
    CHECK(!game::hotd2fxPoolLook(-1).drawn && !game::hotd2fxPoolLook(189).drawn);
    // a pool that began early waits whole for its body: it never fades under it, and its fade then runs in full
    CHECK_EQ(game::hotd2fxPoolFrame(100, -80), int64_t(100));
    CHECK_EQ(game::hotd2fxPoolFrame(170, -1), int64_t(149));
    CHECK_EQ(game::hotd2fxPoolFrame(171, 0), int64_t(150));
    CHECK_EQ(game::hotd2fxPoolFrame(200, 29), int64_t(179));
    CHECK_EQ(game::hotd2fxPoolFrame(160, 40), int64_t(160));   // (the usual: the body went before the pool's time was up)
}

// P39: HOTD2's pool equally bright in every Blood Color on the arcade models (the levels x the palette entry's strongest channel:
// red 1, green 0.70, blue 1, purple 0.85 measured on screen)
TEST(mods, hotd2_effects_pool_shade)
{
    const float level[4] = {1.0f, 0.70f, 1.0f, 0.85f};
    for (int k = 0; k < 4; ++k) CHECK(std::fabs(float(game::hotd2fxPoolShadeLit(k)) * level[k] / 102.0f - 1.0f) < 0.03f);
    CHECK(game::hotd2fxPoolShadeLit(-1) == game::hotd2fxPoolShadeLit(0));
}

// h2play: the bosses' life bar as one piece (hud.ini [bar0], pictures *_bar0..3): ids, keys, HOTD2's gold part
TEST(mods, hud_boss_bar)
{
    namespace hm = game::hudmods;
    CHECK_EQ(hm::idOfStem("boss-bar_bar2"), std::string("bar2"));
    CHECK(hm::idOfStem("boss-bar_bar4").empty() && hm::idOfStem("bar").empty());
    const hm::IniResult r = hm::parseIni("[bar0]\nsize = 238.4, 19.5\ninset = 8, 7, 248, 23\ny = 8\n");
    CHECK(r.problems.empty());
    if (auto it = r.styles.find("bar0"); CHECK(it != r.styles.end())) {
        CHECK_NEAR(it->second.size[0], 238.4, 1e-3);
        CHECK_NEAR(it->second.inset[2], 248.0, 1e-3);
    }
    CHECK_EQ(hm::parseIni("[bar0]\nsize = 5\n").problems.size(), size_t(1));
    CHECK_NEAR(hm::barRecent(0.8f, 0.5f, 1), 0.799, 1e-5);   // (650 pixels of bar: 0.65 a frame, NAOMI footage)
    CHECK_NEAR(hm::barRecent(0.8f, 0.5f, 400), 0.5, 1e-6);
    CHECK_NEAR(hm::barRecent(0.2f, 0.9f, 1), 0.9, 1e-6);
}

// a stage has 2047 picture keys: models with the same picture share one (the HOTD2 slugs: 76 models, one atlas each)
TEST(mods, the_same_picture_has_one_key)
{
    auto pic = [](uint8_t v, uint8_t last) {
        auto i = std::make_shared<ReplImage>(ReplImage{3, 5, std::vector<uint8_t>(3 * 5 * 4, v)});
        i->rgba.back() = last;
        return std::shared_ptr<const ReplImage>(i);
    };
    SharedPictures s;
    CHECK_EQ(s.find(pic(7, 7), 4, {}), int64_t(-1));
    s.add(pic(7, 7), 4, {}, 11);
    CHECK_EQ(s.find(pic(7, 7), 4, {}), int64_t(11));     // the same pixels from another file
    CHECK_EQ(s.find(pic(7, 8), 4, {}), int64_t(-1));     // one byte of the last pixel
    CHECK_EQ(s.find(pic(7, 7), 1, {}), int64_t(-1));     // drawn another way (a blood shape)
    CHECK_EQ(s.find(pic(7, 7), 4, {3}), int64_t(-1));    // other colour rows
    auto wide = std::make_shared<ReplImage>(*pic(7, 7));
    wide->width = 5, wide->height = 3;                   // the same bytes, another shape
    CHECK_EQ(s.find(wide, 4, {}), int64_t(-1));
    s.add(pic(7, 8), 4, {}, 12);
    CHECK_EQ(s.find(pic(7, 8), 4, {}), int64_t(12));
    CHECK_EQ(s.find(pic(7, 7), 4, {}), int64_t(11));
}
