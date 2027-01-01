// hudmods: custom HUDs (game/hud_mods.h): the ids, hud.ini parsing (good keys, bad and unknown ones), the registry of the
// active mods' hud\ folders (pictures by model source, priority, style-only elements, broken files skipped), resampling
// and the tint. All pictures here are plain test patterns made by the test; no game data.
#include "check.h"

#include "assets/mods.h"
#include "assets/sprites_pc.h"
#include "game/hud_mods.h"
#include "util/png.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace hotd;
using namespace hotd::game::hudmods;

namespace {

// a w x h test pattern (a gradient, opaque)
void writePattern(const fs::path& file, int w, int h)
{
    std::vector<uint8_t> px(size_t(w) * size_t(h) * 4);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            uint8_t* p = &px[(size_t(y) * size_t(w) + size_t(x)) * 4];
            p[0] = uint8_t(x * 255 / std::max(1, w - 1)), p[1] = uint8_t(y * 255 / std::max(1, h - 1)), p[2] = 128, p[3] = 255;
        }
    fs::create_directories(file.parent_path());
    CHECK(writePngRgba(file.string(), w, h, px));
}

void writeText(const fs::path& file, const std::string& text)
{
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

bool hasProblem(const std::vector<std::string>& v, const std::string& part)
{
    for (const std::string& s : v)
        if (s.find(part) != std::string::npos) return true;
    return false;
}

} // namespace

TEST(hudmods, ids)
{
    CHECK_EQ(spriteId(0xE), std::string("s00e"));
    CHECK_EQ(spriteId(0x275), std::string("s275"));
    CHECK_EQ(pcSpriteId(0x1A3), std::string("p1a3"));
    CHECK_EQ(weaponId(2), std::string("w2"));
    CHECK_EQ(idOfStem("life-frame_S00E"), std::string("s00e"));   // the last token, lower case
    CHECK_EQ(idOfStem("s010"), std::string("s010"));
    CHECK_EQ(idOfStem("my_cool_hud_w3"), std::string("w3"));
    CHECK_EQ(idOfStem("pc-sprite_p01a3"), std::string("p01a3"));
    CHECK_EQ(idOfStem("readme"), std::string(""));       // no id: skipped
    CHECK_EQ(idOfStem("s00e_extra"), std::string(""));   // the id is the LAST token
    CHECK_EQ(idOfStem("sxyz"), std::string(""));
    CHECK_EQ(idOfStem("w"), std::string(""));
    CHECK_EQ(idOfStem(""), std::string(""));
    uint32_t s = 0;
    int p = 0, w = 0;
    CHECK(parseSpriteId("s00e", s) && s == 0xE);
    CHECK(parsePcSpriteId("p01a3", p) && p == 0x1A3);
    CHECK(parseWeaponId("w12", w) && w == 12);
    CHECK(!parseWeaponId("w1f", w));       // weapons are decimal
    CHECK(!parseSpriteId("p00e", s));
    CHECK(!parseSpriteId("s123456789", s));   // too long
}

TEST(hudmods, ini_good)
{
    const IniResult r = parseIni(
        "; a comment\n[S010]\nx = 4\ny=-2.5 ; moved\nscale = 1.5\nhide = no\ntint = #FF8000\nanchor = Left\n"
        "[w3]\nhide = yes\nanchor = right\n[s00e]\nscale=2\nrecolor = player\n[s010]\nrecolour = NONE\n");
    CHECK(r.problems.empty());
    CHECK_EQ(r.styles.size(), size_t(3));
    const Style& a = r.styles.at("s010");
    CHECK_NEAR(a.dx, 4.0, 1e-6);
    CHECK_NEAR(a.dy, -2.5, 1e-6);
    CHECK_NEAR(a.scale, 1.5, 1e-6);
    CHECK(!a.hide && a.tint && a.anchor == 1);
    CHECK_NEAR(a.rgb[0], 1.0, 1e-6);
    CHECK_NEAR(a.rgb[1], 128.0 / 255.0, 1e-6);
    CHECK_NEAR(a.rgb[2], 0.0, 1e-6);
    CHECK(r.styles.at("w3").hide && r.styles.at("w3").anchor == 2);
    CHECK_NEAR(r.styles.at("s00e").scale, 2.0, 1e-6);
    CHECK(r.styles.at("s00e").recolor == 1 && r.styles.at("s010").recolor == 2);
}

TEST(hudmods, ini_bad_never_throws)
{
    const IniResult r = parseIni(
        "orphan = 1\n[nonsense]\nx = 1\n[s010]\nx = abc\nscale = -3\nscale = 99999\nhide = maybe\ntint = red\nanchor = up\nrecolor = blue\n"
        "wobble = 7\njust text\n[s011\ny = 2\n");
    CHECK(hasProblem(r.problems, "before any"));
    CHECK(hasProblem(r.problems, "[nonsense]"));
    CHECK(hasProblem(r.problems, "x = abc"));
    CHECK(hasProblem(r.problems, "scale = -3"));
    CHECK(hasProblem(r.problems, "scale = 99999"));
    CHECK(hasProblem(r.problems, "hide = maybe"));
    CHECK(hasProblem(r.problems, "tint = red"));
    CHECK(hasProblem(r.problems, "anchor = up"));
    CHECK(hasProblem(r.problems, "recolor = blue"));
    CHECK(hasProblem(r.problems, "unknown key \"wobble\""));
    CHECK(hasProblem(r.problems, "not key = value"));
    // the bad values changed nothing; the valid [s011 (unclosed) section still read its y
    CHECK(!r.styles.at("s010").any());
    CHECK_NEAR(r.styles.at("s011").dy, 2.0, 1e-6);
    // garbage bytes: no crash
    std::string junk;
    for (int i = 0; i < 600; ++i) junk += char((i * 37) & 255);
    (void)parseIni(junk);
    (void)parseIni("");
    CHECK(true);
}

TEST(hudmods, registry_layers_and_priority)
{
    const fs::path root = test::tempDir("hudmods_reg");
    // mod A (first = highest priority): s00e plain, s010 for the PC only, a style for s036 (no picture), a broken PNG,
    // a file with no id, a bad hud.ini line
    writePattern(root / "A" / "hud" / "frame_s00e.png", 8, 4);
    writePattern(root / "A" / "hud" / "pc" / "bullets_s010.png", 6, 6);
    writePattern(root / "A" / "hud" / "frame_s00e.mask.png", 8, 4);
    writeText(root / "A" / "hud" / "broken_s011.png", "not a png at all");
    writePattern(root / "A" / "hud" / "notes.png", 2, 2);
    writeText(root / "A" / "hud" / "README.txt", "hello");
    writeText(root / "A" / "hud" / "hud.ini", "[s036]\ntint = #00FF00\n[s00e]\nbogus = 1\n");
    // mod B: s00e too (loses to A), s014 (wins: A has none), a weapon icon
    writePattern(root / "B" / "hud" / "s00e.png", 4, 4);
    writePattern(root / "B" / "hud" / "s014.png", 3, 3);
    writePattern(root / "B" / "hud" / "arcade" / "w2.png", 5, 5);
    writeText(root / "B" / "hud" / "hud.ini", "[s036]\ntint = #FF0000\n[s014]\nscale = 2\n");
    // mod C has no hud folder at all
    fs::create_directories(root / "C");

    Registry reg;
    reg.load({{"A", (root / "A").string()}, {"B", (root / "B").string()}, {"C", (root / "C").string()}});
    CHECK(reg.any());
    const Element* e = reg.find(kArcade, "s00e");
    CHECK(e && e->image && e->image->w == 8 && e->image->h == 4 && e->mod == "A");   // A's picture wins
    CHECK(reg.find(kPc, "s00e") && reg.find(kPc, "s00e")->image->w == 8);
    CHECK(e->mask && e->mask->w == 8 && !reg.find(kArcade, "s010"));   // the mask goes with its picture (and is no id of its own)
    CHECK(!hasProblem(reg.problems(), "mask"));
    CHECK(!reg.find(kArcade, "s010"));                                               // hud\pc\ only
    CHECK(reg.find(kPc, "s010") && reg.find(kPc, "s010")->image->w == 6);
    CHECK(!reg.find(kArcade, "s011") && !reg.find(kPc, "s011"));                     // the broken PNG skipped
    const Element* st = reg.find(kArcade, "s036");                                   // style only: A's tint wins
    CHECK(st && !st->image && st->style.tint && st->style.rgb[1] == 1.0f && st->style.rgb[0] == 0.0f);
    const Element* b14 = reg.find(kArcade, "s014");
    CHECK(b14 && b14->image && b14->style.scale == 2.0f && b14->mod == "B");
    CHECK(reg.find(kArcade, "w2") && !reg.find(kPc, "w2"));                          // hud\arcade\ only
    CHECK(!reg.find(kArcade, "s0ff"));                                               // nothing: the original
    CHECK(hasProblem(reg.problems(), "broken_s011.png"));
    CHECK(hasProblem(reg.problems(), "notes.png"));
    CHECK(hasProblem(reg.problems(), "unknown key \"bogus\""));
    CHECK(!hasProblem(reg.problems(), "README"));
    // a model-specific picture comes before the plain one of the same id in one mod
    writePattern(root / "A" / "hud" / "pc" / "s00e.png", 2, 2);
    reg.load({{"A", (root / "A").string()}});
    CHECK(reg.find(kPc, "s00e")->image->w == 2 && reg.find(kArcade, "s00e")->image->w == 8);
    // mod.ini models = pc: nothing for the arcade models
    reg.load({{"A", (root / "A").string(), 1}});
    CHECK(!reg.find(kArcade, "s00e") && reg.find(kPc, "s00e"));
    // no mods: nothing, and the version moved
    const uint64_t v = reg.version();
    reg.load({});
    CHECK(!reg.any() && reg.version() == v + 1);
}

TEST(hudmods, sync_follows_the_active_mods)
{
    const fs::path root = test::tempDir("hudmods_sync");
    writePattern(root / "m" / "hud" / "s00e.png", 4, 4);
    ModPack p;
    p.id = "m", p.name = "M", p.dir = (root / "m").string();
    texturePacks().setActive({p});
    hotd::game::hudmods::sync();
    CHECK(registry().find(kArcade, "s00e") != nullptr);
    texturePacks().setActive({});
    hotd::game::hudmods::sync();
    CHECK(registry().find(kArcade, "s00e") == nullptr);
    CHECK(!registry().any());
}

TEST(hudmods, resample_and_tint)
{
    Image a;
    a.w = 2, a.h = 2;
    a.rgba = {255, 0, 0, 255, 0, 0, 255, 255, 255, 0, 0, 255, 0, 0, 255, 255};
    const std::vector<uint8_t> same = resample(a, 2, 2);
    CHECK(same == a.rgba);
    const std::vector<uint8_t> one = resample(a, 1, 1);   // the average of red, blue, red, blue
    CHECK(one.size() == 4 && one[0] == 127 && one[1] == 0 && one[2] == 127 && one[3] == 255);
    const std::vector<uint8_t> big = resample(a, 4, 4);   // up: the nearest source pixel
    CHECK(big.size() == 64 && big[0] == 255 && big[2] == 0 && big[(3 * 4 + 3) * 4 + 2] == 255);
    CHECK(resample(a, 0, 3).empty());
    Image bad;
    CHECK(resample(bad, 2, 2).empty());
    // a transparent pixel does not bleed its color into the average
    Image t;
    t.w = 2, t.h = 1;
    t.rgba = {200, 0, 0, 255, 0, 255, 0, 0};
    const std::vector<uint8_t> tt = resample(t, 1, 1);
    CHECK(tt[0] == 200 && tt[1] == 0 && tt[3] == 127);
    Style s;
    s.tint = true;
    s.rgb[0] = 0.5f, s.rgb[1] = 1.0f, s.rgb[2] = 0.0f;
    std::vector<uint8_t> px = {100, 100, 100, 255};
    tintRgba(px, s);
    CHECK(px[0] == 50 && px[1] == 100 && px[2] == 0 && px[3] == 255);
}

TEST(hudmods, pc_picture_soft_alpha)
{
    // srclook: a HUD mod's p<hex> picture (PcSprites::addImage over = true) keeps its soft texels see-through on the PC's
    // empty 2D canvas (a haze over the 3D), and composites over what the canvas holds; the PC Mode pictures (over =
    // false) blend into the canvas's colour and come out opaque, as before
    hotd::assets::PcSprites spr;
    std::vector<uint8_t> canvas(2 * 1 * 4, 0);
    spr.addImage(9001, 1, 1, {200, 100, 50, 128}, 0, 0, true);
    spr.draw(canvas, 9001, 0, 0, 0, 0, 2, 1, 2);
    CHECK(canvas[0] == 200 && canvas[1] == 100 && canvas[2] == 50 && canvas[3] == 128);
    canvas = {0, 0, 0, 0, 40, 40, 40, 255};
    spr.draw(canvas, 9001, 1, 0, 0, 0, 2, 1, 2);   // over an opaque canvas pixel: the plain mix, opaque
    CHECK(canvas[4] == (200 * 128 + 40 * 127) / 255 && canvas[7] == 255);
    std::vector<uint8_t> old(2 * 1 * 4, 0);
    spr.addImage(9002, 1, 1, {200, 100, 50, 128}, 0, 0);
    spr.draw(old, 9002, 0, 0, 0, 0, 2, 1, 2);
    CHECK(old[0] == 200 * 128 / 255 && old[3] == 255);
}

TEST(hudmods, spacing)
{
    // srclook: hud.ini spacing = <px> (0 .. 496) and its layout: per row and player side, from the copy nearest the edge
    const IniResult r = parseIni("[s010]\nspacing = 18.6\n[s0a8]\nspacing = -3\n[s0a9]\nspacing = x\n");
    CHECK(r.styles.count("s010") && std::fabs(r.styles.at("s010").spacing - 18.6f) < 1e-5f && r.styles.at("s010").any());
    CHECK(hasProblem(r.problems, "spacing = -3") && hasProblem(r.problems, "spacing = x"));
    CHECK(r.styles.count("s0a8") && r.styles.at("s0a8").spacing == 0.0f);
    std::vector<SpacedCopy> c = {{46, 300, 20}, {30, 300, 20}, {62, 300, 20},   // 1P bullets (out of order)
                                 {400, 300, 20}, {384, 300, 20},                // 2P: from the rightmost leftward
                                 {30, 320, 20},                                 // another row: alone
                                 {100, 300, 0}};                                // not spaced
    const std::vector<float> dx = spacingShifts(c);
    CHECK(dx.size() == c.size());
    CHECK(dx[1] == 0.0f && dx[0] == 4.0f && dx[2] == 8.0f);
    CHECK(dx[3] == 0.0f && dx[4] == -4.0f);
    CHECK(dx[5] == 0.0f && dx[6] == 0.0f);
}

// the lamps and one going out (a wider box, 8 pixels further out; user 2026-12-28): each keeps its place in the row
TEST(hudmods, spacing_of_two_box_sizes)
{
    const std::vector<SpacedCopy> left = {{56, 336, 24.8f, 24}, {88, 336, 24.8f, 24}, {112, 336, 24.8f, 32}};
    std::vector<float> dx = spacingShifts(left);
    CHECK(dx[0] == 0.0f && std::abs(dx[1] + 7.2f) < 0.01f && std::abs(dx[2] + 14.4f) < 0.01f);
    const std::vector<SpacedCopy> right = {{416, 336, 24.8f, 24}, {384, 336, 24.8f, 24}, {352, 336, 24.8f, 32}};
    dx = spacingShifts(right);
    CHECK(dx[0] == 0.0f && std::abs(dx[1] - 7.2f) < 0.01f && std::abs(dx[2] - 14.4f) < 0.01f);
}

TEST(hudmods, recolor_blood)
{
    // h2hud: hud.ini recolor = blood, and its recolor (hudmods::bloodRecolor, the shader's CPU twin): each pixel's red
    // share (red over its larger other channel) laid on the Blood Color, the rest kept; red (1, 0, 0) changes nothing
    const IniResult r = parseIni("[s028]\nrecolor = blood\n[s029]\nrecolour = Blood\n[s02a]\nrecolor = bloody\n");
    CHECK(r.styles.count("s028") && r.styles.at("s028").recolor == 3 && r.styles.at("s028").any());
    CHECK(r.styles.count("s029") && r.styles.at("s029").recolor == 3);
    CHECK(hasProblem(r.problems, "recolor = bloody"));
    std::vector<uint8_t> px = {200, 20, 10, 255,   // blood: share 180 over 20
                               90, 90, 90, 255,    // grey: no share, kept
                               40, 60, 200, 255,   // blue: no red share, kept
                               200, 20, 10, 0};    // transparent: kept
    const std::vector<uint8_t> was = px;
    const float red[3] = {1.0f, 0.0f, 0.0f};
    bloodRecolor(px.data(), 4, red);
    CHECK(px == was);
    const float green[3] = {0.25f, 1.0f, 0.0f};
    bloodRecolor(px.data(), 4, green);
    CHECK(px[0] == 65 && px[1] == 200 && px[2] == 10 && px[3] == 255);   // 20 + 180 x 0.25, 20 + 180, 10
    CHECK(std::equal(px.begin() + 4, px.end(), was.begin() + 4));
}

TEST(hudmods, outline)
{
    // launchqa (QA 12-22 #L3): hud.ini outline = N: a black edge N pixels round the ink, under the picture, size kept
    const IniResult r = parseIni("[s0da]\noutline = 2\n[s0db]\noutline = 40\n[s1ca]\noutline = thick\n");
    CHECK(r.styles.count("s0da") && r.styles.at("s0da").outline == 2 && r.styles.at("s0da").any());
    CHECK(hasProblem(r.problems, "outline = 40"));
    CHECK(hasProblem(r.problems, "outline = thick"));
    // a 9 x 1 strip, one white ink pixel in the middle
    Image in;
    in.w = 9, in.h = 1;
    in.rgba.assign(9 * 4, 0);
    for (int c = 0; c < 4; ++c) in.rgba[4 * 4 + size_t(c)] = 255;
    const Image o = outlined(in, 2);
    CHECK_EQ(o.w, 9);
    CHECK_EQ(o.h, 1);
    for (int x = 0; x < 9; ++x) {
        const uint8_t* p = &o.rgba[size_t(x) * 4];
        const int d = std::abs(x - 4);
        if (d == 0) CHECK(p[0] == 255 && p[1] == 255 && p[2] == 255 && p[3] == 255);   // the ink unchanged
        else if (d <= 2) CHECK(p[0] == 0 && p[1] == 0 && p[2] == 0 && p[3] == 255);    // the edge: black, as opaque as the ink
        else CHECK(p[3] == 0);                                                          // beyond it: untouched
    }
    CHECK(outlined(in, 0).rgba == in.rgba);
}
