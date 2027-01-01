// h2front (the user's playtest of 2026-12-22): the HOTD2 pack in the front end. The own clips upright whatever the fit's lean
// (suite "rig"), Character Select's HOTD2 order and notes ("charsel"), a mod's own crosshairs over the players' ("launcher"),
// [item] / order / gallery_gun ("mods"), the Jukebox's HOTD2 list ("mods")
#include "check.h"

#include "assets/mods.h"
#include "assets/rig.h"
#include "game/charkind.h"
#include "game/charmaker.h"
#include "game/charsel_tabs.h"
#include "game/frontend.h"
#include "game/jukebox.h"
#include "game/launcher.h"
#include "game/mod_sights.h"
#include "game/modchars.h"
#include "util/png.h"

#include <cmath>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace hotd;
using namespace hotd::game;

// "james is slanted forward same for gary ... with hotd2 animations they slant forward": the Gallery's own clips take only
// the fit's heading; a fit that leans (HOTD1's Rogan: 22 degrees) leaves the clip upright
TEST(rig, own_clip_stands_upright)
{
    rig::TestRigOptions o;
    o.clip = true;
    const std::string f = (fs::path(test::tempDir("h2front_clip")) / "clip.gltf").string();
    std::string err;
    if (!CHECK_MSG(rig::writeTestRig(f, o, err), err)) return;
    rig::RigModel m;
    if (!CHECK_MSG(rig::loadRig(f, rig::RigOptions{}, rig::kGameForwardZ, m, err), err)) return;
    if (!CHECK_EQ(m.skin->clips.size(), size_t(1))) return;
    const float lean = 22.0f * 3.14159265f / 180.0f, turn = 1.1f;
    const float cl = std::cos(lean), sl = std::sin(lean), ct = std::cos(turn), st = std::sin(turn);
    const rig::M3 L{1, 0, 0, 0, cl, -sl, 0, sl, cl}, Y{ct, 0, st, 0, 1, 0, -st, 0, ct};
    rig::Fit fit;
    fit.B = rig::M3{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k) fit.B[size_t(i * 3 + j)] += Y[size_t(i * 3 + k)] * L[size_t(k * 3 + j)];
    const rig::M3 b = rig::clipBody(m, fit, m.skin->clips[0]);
    CHECK_NEAR(b[1], 0.0f, 1e-5f);   // (up stays up)
    CHECK_NEAR(b[4], 1.0f, 1e-5f);
    CHECK_NEAR(b[7], 0.0f, 1e-5f);
    const rig::V3 f0 = rig::clipFacing(m, &m.skin->clips[0], 0.0f);   // the clip's front goes where the fit's front goes
    const float x = b[0] * f0[0] + b[2] * f0[2], z = b[6] * f0[0] + b[8] * f0[2];
    CHECK_NEAR(std::atan2(x, z), turn, 1e-3f);
}

TEST(charsel, hotd2_order_line_first)
{
    ModPack p;
    p.id = "pack";
    ModPack::CharDef c;
    CHECK(parseCharLine(p, c, "order", "3") && c.order == 3);
    for (const char* bad : {"0", "x", "-1", "1000", ""}) CHECK(!parseCharLine(p, c, "order", bad) && c.order == 3);
    CHECK(c.galleryGun && parseCharLine(p, c, "gallery_gun", "off") && !c.galleryGun);
    CHECK(!parseCharLine(p, c, "gallery_gun", "maybe") && !c.galleryGun);
    namespace ck = charkind;
    CHECK(ck::selectKey(999, ck::kBoss, -1) < ck::selectKey(0, ck::kPlayer, 0));
    CHECK(ck::selectKey(2, ck::kBoss, 5) < ck::selectKey(3, ck::kPlayer, 1));
    CHECK_EQ(ck::selectKey(0, ck::kHuman, 2), ck::orderKey(ck::kHuman, 2));
    // James, a zombie, G, Rogan, the recap Magician (a boss), Amy: the numbered ones by number, then the rest as before
    const struct { const char* n; int kind, order; } rows[] = {{"james", 0, 1}, {"zombie", 2, 0}, {"g", 0, 4}, {"rogan", 0, 3}, {"magician", 3, 8}, {"amy", 1, 0}};
    for (const auto& r : rows) {
        ModPack::CharDef d;
        d.name = r.n, d.rig = std::string("C:/p/rig/") + r.n + ".glb", d.kind = r.kind, d.order = r.order, d.franchise = 2;
        p.chars.push_back(d);
    }
    auto& lib = charmaker::library().list;
    lib.clear();
    modchars::load({p});
    if (!CHECK_EQ(lib.size(), size_t(6))) return;
    std::vector<int> l = {60, 61, 62, 63, 64, 65};
    charsel::orderByKind(l);
    CHECK(l == std::vector<int>({60, 63, 62, 64, 65, 61}));   // (Rogan directly before G)
    // "get rid of the yellow text": a HOTD2 character's group line is empty; what it plays as stays
    const std::vector<std::string> notes = Frontend::pcExtraNotes(60, 0);
    CHECK(notes.size() == 2 && notes[0].empty() && notes[1].rfind("Plays as ", 0) == 0);
    modchars::load({});
    lib.clear();
}

TEST(mods, gallery_items)
{
    const fs::path root = test::tempDir("h2front_items"), d = root / "m";
    fs::create_directories(d / "items");
    std::ofstream(d / "items" / "coin.glb") << "x";
    std::ofstream(d / "mod.ini") << "[mod]\nname = M\ntype = models\nfranchise = HOTD2\ncrosshair = Red\n"
                                    "[item]\nname = Gold coin\nfile = items/coin.glb\ntext = Shiny\nchapter = 2, intro\n"
                                    "[item]\nname = Gone\nfile = items/none.glb\n[item]\nfile = items/coin.glb\n";
    std::vector<ModPack> v = findMods(std::vector<std::string>{root.string()});
    std::erase_if(v, [](const ModPack& p) { return p.id != "m"; });   // (the game's own mods are always listed too)
    if (!CHECK_EQ(v.size(), size_t(1))) return;
    CHECK_EQ(v[0].crosshair, std::string("Red"));
    if (!CHECK_EQ(v[0].items.size(), size_t(1))) return;   // (no file / no name: left out)
    CHECK_EQ(v[0].items[0].name, std::string("Gold coin"));
    CHECK_EQ(v[0].items[0].text, std::string("Shiny"));
    CHECK(v[0].items[0].chapters == std::vector<int>({2, 0}));
    CHECK(v[0].modelRepls.empty());   // (it replaces nothing)
}

// "the hotd2 crosshair is not on by default and it looks wrong. i need all crosshairs from hotd2 to work in hotd1 and be on
// by default when the mod pack is on": the mod's crosshair over the players' own ones while it is On; a later pick wins;
// Off: what they had; launcher.ini keeps all three apart
TEST(launcher, mod_crosshairs)
{
    const fs::path root = test::tempDir("h2front_sights"), mod = root / "mod", sets = mod / "crosshairs";
    fs::create_directories(sets / "HOTD2");
    fs::create_directories(sets / "Plain");
    const std::vector<uint8_t> px(32 * 32 * 4, 255);
    for (const char* f : {"p1.png", "p2.png"}) writePngRgba((sets / "HOTD2" / f).string(), 32, 32, px);
    writePngRgba((sets / "Plain" / "p1.png").string(), 32, 32, px);
    std::ofstream(sets / "HOTD2" / "sight.ini") << "; for a 480-line screen\nlines = 480\n";
    ModPack p, none;
    p.id = "pack/hud", p.dir = mod.string(), p.crosshair = "hotd2";
    none.id = "other", none.dir = root.string();
    std::string m, set;
    CHECK(modSightOf({none, p}, m, set) && m == "pack/hud" && set == "HOTD2");
    CHECK(modSightDirs({none, p}) == std::vector<std::string>{sets.string()});
    CHECK(!modSightOf({none}, m, set) && m.empty());
    // its size: 32 of 480 lines, not 32 of 1080: 72 pixels at 1080 lines, 32 at 480
    const std::vector<CustomSight> v = findCustomSights(modSightDirs({p}));
    if (!CHECK_EQ(v.size(), size_t(2))) return;
    SightArt a;
    CHECK(sightPixelArt(kSightCustom, 2, 1, findSight(v, "HOTD2"), 1080, 0, a) && a.dw == 72 && a.dh == 72);
    CHECK(sightPixelArt(kSightCustom, 2, 1, findSight(v, "HOTD2"), 480, 1, a) && a.dw == 32);
    CHECK(sightPixelArt(kSightCustom, 2, 1, findSight(v, "Plain"), 1080, 0, a) && a.dw == 32);   // (no sight.ini: as before)
    const std::string f = (root / "launcher.ini").string();
    LaunchConfig c;
    c.sights[0].style = 4, c.sights[0].colour = 3;
    c.sights[1].style = 7;
    modSightsApply(c.modSights, c.sights, "pack/hud", "HOTD2");   // On
    for (const SeatSight& s : c.sights) CHECK(s.style == kSightCustom && s.custom == "HOTD2");
    c.sights[1].style = 6, c.sights[1].custom.clear();              // player 2 picks another one
    c.save(f);
    LaunchConfig d;
    d.load(f);
    CHECK_EQ(d.sights[0].style, 4);   // (the players' own, kept)
    CHECK_EQ(d.sights[0].colour, 3);
    CHECK_EQ(d.sights[1].style, 7);
    modSightsApply(d.modSights, d.sights, "pack/hud", "HOTD2");
    CHECK(d.sights[0].style == kSightCustom && d.sights[0].custom == "HOTD2");
    CHECK_EQ(d.sights[1].style, 6);   // (the later pick)
    d.sights[0] = modSightDefault("HOTD2");
    modSightsApply(d.modSights, d.sights, "", "");                  // Off
    CHECK_EQ(d.sights[0].style, 4);
    CHECK_EQ(d.sights[1].style, 7);
    modSightsApply(d.modSights, d.sights, "other", "Plain");        // another mod: its own default, not the pick made over the first
    CHECK(d.sights[1].custom == "Plain");
    modSightsApply(d.modSights, d.sights, "pack/hud", "HOTD2");
    CHECK_EQ(d.sights[1].style, 6);
    d.sights[1] = modSightDefault("HOTD2");                         // back on the mod's: no pick any more
    d.save(f);
    LaunchConfig e;
    e.load(f);
    CHECK(e.modSights.ownFor[1].empty() && e.sights[1].style == 7);
}

// "i also need you to make sure they color swappable": a set with sight.ini recolor = on takes the Crosshair Color: the colored
// parts change color and keep their brightness, grey and black stay, the player's own color leaves the picture untouched
TEST(launcher, picture_crosshair_colors)
{
    const fs::path d = test::tempDir("sight_recolor");
    const std::vector<uint8_t> src = {255, 6, 6, 255,  128, 3, 3, 255,  90, 90, 90, 255,  0, 0, 0, 255,  255, 6, 6, 0};
    for (const char* n : {"On", "Off"}) {
        fs::create_directories(d / n);
        writePngRgba((d / n / "p1.png").string(), 5, 1, src);
        std::ofstream(d / n / "sight.ini") << "lines = 480\n" << (std::string(n) == "On" ? "recolor = on\n" : "");
    }
    const std::vector<CustomSight> v = findCustomSights({d.string()});
    const CustomSight *on = findSight(v, "On"), *off = findSight(v, "Off");
    if (!CHECK(on && off && on->recolor && !off->recolor)) return;
    SightArt a;
    CHECK(sightPixelArt(kSightCustom, 2, 1, on, 480, 0, a) && a.rgba == src);                       // the player's own color
    CHECK(sightPixelArt(kSightCustom, 2, 1, off, 480, 0, a, nullptr, 0x20FF40) && a.rgba == src);   // not asked for
    CHECK(sightPixelArt(kSightCustom, 2, 1, on, 480, 0, a, nullptr, 0x00FF00));
    const std::vector<uint8_t> want = {0, 255, 0, 255,  0, 128, 0, 255,  90, 90, 90, 255,  0, 0, 0, 255,  255, 6, 6, 0};
    CHECK(a.rgba == want);
}
