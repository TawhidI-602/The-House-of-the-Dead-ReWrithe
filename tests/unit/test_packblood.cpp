// packblood (game/pack_blood.h): a pack's [blood.creature] / [blood.player], the pick from the saved settings (a fresh pack:
// its start; a Blood Color of the player's own: kept), and the marks' paint (hudmods::bloodPaint: the color as the
// typical tone, the shading's ratios kept, nothing clipped). Test files made here, no game data.
#include "check.h"

#include "assets/mods.h"
#include "game/hud_mods.h"
#include "game/pack_blood.h"
#include "game/pack_page.h"

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace hotd;
namespace pb = hotd::game::packblood;

namespace {
std::vector<ModPack> makePack(const std::string& name, const std::string& ini)
{
    const fs::path root = test::tempDir(name), pack = root / "packs" / "p";
    fs::create_directories(pack / "textures" / "t" / "textures");
    std::ofstream(pack / "pack.ini", std::ios::binary) << ini;
    return findMods({ModRoot{root.string(), true}});
}
const ModPack* packOf(const std::vector<ModPack>& m)
{
    for (const ModPack& p : m)
        if (p.id == "p") return &p;
    return nullptr;
}
std::vector<uint8_t> reds(std::initializer_list<int> v)
{
    std::vector<uint8_t> px;
    for (int r : v) px.insert(px.end(), {uint8_t(r), 0, 0, 255});
    return px;
}
}

TEST(packblood, pick)
{
    const auto mods = makePack("packblood_pick", "[pack]\nname = P\n[blood.creature]\ndefault = #00FF00\noptional = #FF0000\n"
                                                 "labels = HOTD2 Default, HOTD2 Optional\n[blood.player]\ndefault = #CC7711\noptional = #660000\nstart = optional\n");
    const ModPack* p = packOf(mods);
    CHECK(p != nullptr);
    if (!p) return;
    CHECK_EQ(p->blood[0].label[0], std::string("HOTD2 Default"));
    CHECK_EQ(p->blood[1].label[1], std::string("Optional"));
    game::LaunchConfig c;
    pb::Pick a = pb::pickOf(c, *p, pb::kCreature), b = pb::pickOf(c, *p, pb::kPlayer);
    CHECK(a.on && b.on);
    CHECK_EQ(a.rgb, 0x00FF00u);
    CHECK_EQ(b.rgb, 0x660000u);   // (start = optional)
    c.modSettings["p.blood.creature"] = "optional";
    c.modSettings["p.blood.player"] = "default";
    CHECK_EQ(pb::pickOf(c, *p, pb::kCreature).rgb, 0xFF0000u);   // independent
    CHECK_EQ(pb::pickOf(c, *p, pb::kPlayer).rgb, 0xCC7711u);
    pb::Pick mine;
    mine.choice = pb::kCustom, mine.rgb = 0x3080FF, mine.rainbow = true;
    pb::store(c, "p", pb::kCreature, mine);
    a = pb::pickOf(c, *p, pb::kCreature);
    CHECK_EQ(a.rgb, 0x3080FFu);
    CHECK(a.rainbow);
    c.modSettings.clear();
    c.blood = 1;   // the player's own green from before: kept
    a = pb::pickOf(c, *p, pb::kCreature);
    CHECK(!a.on && a.kept);
    c.modSettings["p.blood.creature"] = "default";   // a pick on the pack's page wins
    CHECK_EQ(pb::pickOf(c, *p, pb::kCreature).rgb, 0x00FF00u);
}

TEST(packblood, no_section)
{
    const auto mods = makePack("packblood_none", "[pack]\nname = P\n");
    game::LaunchConfig c;
    CHECK(packOf(mods) && !pb::pickOf(c, *packOf(mods), pb::kCreature).on);
    CHECK(!pb::pickAmong(c, mods, pb::kPlayer).on);
}

TEST(packblood, paint)
{
    auto a = reds({51, 102, 102, 102, 153});
    game::hudmods::bloodPaint(a.data(), 5, 0x660000);   // the typical tone: the picture as it is
    CHECK(a == reds({51, 102, 102, 102, 153}));
    auto o = reds({51, 102, 102, 102, 153});
    game::hudmods::bloodPaint(o.data(), 5, 0xCC7711);
    CHECK_EQ(int(o[4]), 0xCC);
    CHECK_EQ(int(o[5]), 0x77);
    CHECK_EQ(int(o[6]), 0x11);
    CHECK_EQ(int(o[0]), 102);   // half the typical: half the color
    CHECK(o[16] > o[4] && o[16] <= 255);   // lighter stays lighter
    auto w = reds({51, 102, 102, 102, 153});
    game::hudmods::bloodPaint(w.data(), 5, 0xFF0000);   // full color: the lights go toward white (still lighter), shadows in ratio
    CHECK_EQ(int(w[0]), 128);
    CHECK_EQ(int(w[16]), 255);
    CHECK(int(w[17]) >= 100);   // the light pixel is still lighter than the typical one (not flat)
    CHECK_EQ(int(w[5]), 0);
    std::vector<uint8_t> grey = {90, 90, 90, 255, 200, 200, 200, 255};
    const auto g0 = grey;
    game::hudmods::bloodPaint(grey.data(), 2, 0x00FF00);
    CHECK(grey == g0);
}

TEST(packblood, page_all_on_off)
{
    // All On / All Off (user 12-27): every part's members at once, a choice's "none" with them
    game::LaunchConfig c;
    std::vector<ModPack> mods(4);
    ModPack& p = mods[0];
    p.id = "p", p.type = "pack", p.defaultOn = true, p.members = {"p/a", "p/b", "p/x", "p/y"};
    for (int i = 1; i < 4; ++i) mods[size_t(i)].parent = "p", mods[size_t(i)].defaultOn = true;
    mods[1].id = "p/a", mods[2].id = "p/b", mods[3].id = "p/x";
    p.pageParts.resize(3);
    p.pageParts[0].label = "A", p.pageParts[0].members = {"p/a"};
    p.pageParts[1].label = "B", p.pageParts[1].members = {"p/b"};
    p.pageParts[2].label = "C", p.pageParts[2].choices = {"k"};
    ModPack::Choice ch;
    ch.key = "k", ch.label = "K", ch.defId = "p/x", ch.optionIds = {"p/x", "none"}, ch.optionNames = {"X", "Off"};
    p.choices = {ch};
    game::PackPageState s;
    s.pack = "p";
    int changes = 0;
    auto view = [&]() { return game::packPageView(c, mods, s, [&]() { ++changes; }); };
    CHECK(view().allOn && view().allOff);
    if (!view().allOff) return;
    view().allOff();
    CHECK(!game::packMemberOn(c, mods, "p/a"));
    CHECK(!game::packMemberOn(c, mods, "p/b"));
    CHECK_EQ(c.modSettings["p.k"], std::string("Off"));
    CHECK_EQ(view().parts[0].state, std::string("Off"));
    view().allOn();
    CHECK(game::packMemberOn(c, mods, "p/a"));
    CHECK(game::packMemberOn(c, mods, "p/b"));
    CHECK(c.modSettings.find("p.k") == c.modSettings.end());
    CHECK_EQ(view().parts[1].state, std::string("On"));
    CHECK_EQ(changes, 2);
}

// .. a choice's "none" as a pack.ini gives it: an empty id (user 2026-12-27's test list: the prototype pack's logo and dogs
// stayed on after All Off)
TEST(packblood, all_off_reaches_a_choice_whose_none_is_empty)
{
    game::LaunchConfig c;
    std::vector<ModPack> mods(2);
    ModPack& p = mods[0];
    p.id = "p", p.type = "pack", p.members = {"p/x"};
    mods[1].id = "p/x";
    p.pageParts.resize(1);
    p.pageParts[0].label = "C", p.pageParts[0].choices = {"k"};
    ModPack::Choice ch;
    ch.key = "k", ch.label = "K", ch.defId = "p/x", ch.optionIds = {"p/x", ""}, ch.optionNames = {"X", "Off"};
    p.choices = {ch};
    game::PackPageState s;
    s.pack = "p";
    auto view = [&]() { return game::packPageView(c, mods, s, {}); };
    CHECK_EQ(view().parts[0].state, std::string("On"));
    view().allOff();
    CHECK_EQ(c.modSettings["p.k"], std::string("Off"));
    CHECK_EQ(view().parts[0].state, std::string("Off"));
    view().allOn();
    CHECK_EQ(view().parts[0].state, std::string("On"));
}

TEST(packblood, page_picture_is_the_picked_rows)
{
    // user 12-27: a picked row shows its own picture or none, never another row's
    namespace fs = std::filesystem;
    const fs::path dir = fs::path(hotd::test::tempDir("packpage_pic"));
    fs::create_directories(dir);
    std::ofstream(dir / "logo.png") << "x";
    game::LaunchConfig c;
    std::vector<ModPack> mods(4);
    ModPack& p = mods[0];
    p.id = "p", p.type = "pack", p.defaultOn = true, p.members = {"p/pic", "p/sound", "p/logo"};
    for (int i = 1; i < 4; ++i) mods[size_t(i)].parent = "p", mods[size_t(i)].defaultOn = true;
    mods[1].id = "p/pic", mods[1].dir = dir.string();
    mods[2].id = "p/sound", mods[2].dir = (dir / "none").string();
    mods[3].id = "p/logo", mods[3].dir = dir.string();
    p.pageParts.resize(2);
    p.pageParts[0].label = "A", p.pageParts[0].members = {"p/pic", "p/sound"};
    p.pageParts[1].label = "Logo", p.pageParts[1].choices = {"k"};
    ModPack::Choice ch;
    ch.key = "k", ch.label = "K", ch.defId = "p/logo", ch.optionIds = {"p/logo", "none"}, ch.optionNames = {"X", "Off"};
    p.choices = {ch};
    game::PackPageState s;
    s.pack = "p";
    auto view = [&]() { return game::packPageView(c, mods, s, {}); };
    CHECK(!view().image.empty());   // (the part's first row with one)
    s.row = 1;                      // the sound's row picked
    CHECK(view().image.empty());
    s.row = 0;
    CHECK(!view().image.empty());
    s.part = 1, s.row = -1;         // a choice of picture mods: the chosen one's
    CHECK(!view().image.empty());
    c.modSettings["p.k"] = "Off";
    CHECK(view().image.empty());
}

TEST(packblood, page)
{
    const auto mods = makePack("packblood_page", "[pack]\nname = P\n[blood.creature]\ndefault = #00FF00\noptional = #FF0000\n"
                                                 "[part.gore]\nlabel = Gore\nmembers = t\nblood = yes\n");
    game::LaunchConfig c;
    game::PackPageState s;
    s.pack = "p";
    int changes = 0;
    auto view = [&]() { return game::packPageView(c, mods, s, [&]() { ++changes; }); };
    game::PackView v = view();
    CHECK_EQ(v.parts.size(), size_t(1));
    if (v.parts.size() != 1 || v.rows.size() != 2) { CHECK_EQ(v.rows.size(), size_t(2)); return; }
    CHECK_EQ(v.parts[0].name, std::string("Gore"));
    CHECK_EQ(v.parts[0].state, std::string("On"));
    CHECK(v.packOn && !v.color);
    v.rows[1].pick(2);   // Creature Blood: Custom
    v = view();
    CHECK(v.color);
    CHECK_EQ(v.parts[0].state, std::string("Custom"));
    v.setRgb(0x2060FF);
    CHECK_EQ(c.modSettings["p.blood.creature.color"], std::string("2060FF"));
    view().rows[0].pick(0);   // the member off
    CHECK(!game::packMemberOn(c, mods, "p/t"));
    view().toggle();
    CHECK(!view().packOn);
    view().reset();
    v = view();
    CHECK_EQ(v.rows[1].now, 0);
    CHECK(game::packMemberOn(c, mods, "p/t"));
    CHECK_EQ(changes, 5);
}

// the pack's own Rainbow is the Rainbow Blood mod with the mod's own settings (user 2026-12-28 "we already did rainbow for the hotd1 stuff")
TEST(packblood, rainbow_is_the_mods)
{
    game::LaunchConfig c;
    pb::Rainbow r = pb::rainbowOf(c, "p");
    CHECK(!r.on && !r.blood && !r.images);   // (Off until the player wants it)
    c.modSettings["p.rainbow.blood"] = "Each Splash";
    r = pb::rainbowOf(c, "p");
    CHECK(r.on && r.blood && !r.images);
    const game::RainbowBloodSettings mod = game::rainbowBloodOf(true, {}), mine = game::rainbowBloodOf(r.on, r.values);   // (the mod as it is when switched on)
    CHECK(mine.blood() && mine.together == mod.together && mine.speed == mod.speed && mine.creature == mod.creature && mine.hud == mod.hud && mine.menu == mod.menu);
    c.modSettings["p.rainbow.blood"] = "Together", c.modSettings["p.rainbow.speed"] = "Slow", c.modSettings["p.rainbow.creature"] = "Own Color Each";
    r = pb::rainbowOf(c, "p");
    game::RainbowBloodSettings s = game::rainbowBloodOf(r.on, r.values);
    CHECK(s.together == 1 && s.speed == 0.1f && s.creature == 0);
    c.modSettings["p.rainbow.blood"] = "Off", c.modSettings["p.rainbow.sights"] = "On";   // (the crosshairs alone: no blood, no wounds)
    r = pb::rainbowOf(c, "p");
    s = game::rainbowBloodOf(r.on, r.values);
    CHECK(r.on && !r.blood && !s.blood() && s.creature == 2 && s.hud == 1);
    c.modSettings["p.rainbow.hud"] = "On";
    CHECK(game::rainbowBloodOf(true, pb::rainbowOf(c, "p").values).hud == 3);
}
