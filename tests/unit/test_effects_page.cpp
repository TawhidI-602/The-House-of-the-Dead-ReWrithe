// The Effects page (game/effects_page.h): its four mods, their switches and options saved as the Mods page saved them
#include "game/effects_page.h"
#include "game/menu_pages.h"
#include "check.h"

#include <algorithm>
#include <filesystem>

using namespace hotd;

TEST(effects_page, four_effects_saved_as_mods)
{
    const auto mods = findMods({ModRoot{(std::filesystem::path(test::sourceDir()) / "mods").string(), true}});
    game::LaunchConfig c;
    game::PackPageState s;
    int changes = 0;
    auto view = [&]() { return game::effectsPageView(c, mods, s, [&]() { ++changes; }); };
    auto on = [&](const char* id) {
        for (const auto& [p, o] : game::modOrderTop(c, mods))
            if (p->id == id) return o;
        return false;
    };
    game::PackView v = view();
    CHECK_EQ(v.parts.size(), size_t(5));
    if (v.parts.size() != 5) return;
    CHECK_EQ(v.parts[0].name, std::string("Rainbow Blood"));
    CHECK_EQ(v.parts[3].name, std::string("HOTD2 Effects"));
    CHECK(!on("rainbow-blood") && v.demo == 0);
    v.rows[0].pick(1);
    CHECK(on("rainbow-blood") && !on("big-head") && changes == 1);
    v.select(1), v = view();
    CHECK_EQ(v.rows[1].label, std::string("Head Size"));
    v.rows[1].pick(2);
    CHECK_EQ(c.modSettings["big-head.size"], std::string("3x"));
    // Off | On in this order on every switch, the pick saved by its word
    const auto bosses = std::find_if(v.rows.begin(), v.rows.end(), [](const game::PackView::Row& r) { return r.label == "Bosses"; });
    CHECK(bosses != v.rows.end());
    if (bosses == v.rows.end()) return;
    CHECK(bosses->options.front() == "Off" && bosses->now == 1);
    bosses->pick(0);
    CHECK_EQ(c.modSettings["big-head.bosses"], std::string("Off"));
    // the afterimages' colors: squares, and the Magician as the example
    v.select(0), v = view();
    size_t squares = 0;
    for (size_t i = 0; i < v.rows.size(); ++i)
        if (!v.rows[i].colors.empty()) {
            ++squares;
            CHECK_EQ(v.rows[i].colors.size(), v.rows[i].options.size());
            v.focusRow(int(i));
            CHECK_EQ(view().demo, 1);
        }
    CHECK_EQ(squares, size_t(2));
    // they are not on the Mods page; the Hermit's head stays there
    for (const ModPack& p : mods)
        CHECK_EQ(game::isEffectMod(p), p.id == "rainbow-blood" || p.id == "big-head" || p.id == "ragdoll" || p.type == "hotd2effects" || p.id == "bodies-stay");
    v.reset();
    CHECK(!on("rainbow-blood") && c.modSettings.empty());
}

// 2027-01-01 (user: "where is the custom color picker?"): the last square of an afterimage row is the player's own color: kept
// as #RRGGBB, edited by the bars, remembered while another square is picked
TEST(effects_page, an_afterimage_takes_a_color_of_its_own)
{
    const auto mods = findMods({ModRoot{(std::filesystem::path(test::sourceDir()) / "mods").string(), true}});
    game::LaunchConfig c;
    game::PackPageState s;
    auto view = [&]() { return game::effectsPageView(c, mods, s, []() {}); };
    game::PackView v = view();
    size_t row = 0;
    while (row < v.rows.size() && v.rows[row].colors.empty()) ++row;
    CHECK(row < v.rows.size());
    if (row >= v.rows.size()) return;
    const int last = int(v.rows[row].options.size()) - 1;
    CHECK_EQ(v.rows[row].options.back(), std::string("Custom"));
    CHECK(!v.color);
    v.rows[row].pick(last), v = view();
    CHECK(v.color && v.barsOnly && v.rows[row].now == last);
    if (!v.setRgb) return;
    v.setRgb(0x30E0A0), v = view();
    CHECK_EQ(c.modSettings["rainbow-blood.afterimage1"], std::string("#30E0A0"));
    CHECK(v.rgb == 0x30E0A0 && v.rows[row].colors.back() == 0x30E0A0 && v.rows[row].now == last);
    // the game reads it
    game::magicianAfterimageConfigure(true, {{"afterimage1", "#30E0A0"}});
    CHECK_EQ(game::magicianAfterimageSettings().phase1, 0x30E0A0);
    // another square, and back: still his color
    v.rows[row].pick(2), v = view();
    CHECK(!v.color && v.rows[row].now == 2);
    v.rows[row].pick(last);
    CHECK_EQ(c.modSettings["rainbow-blood.afterimage1"], std::string("#30E0A0"));
    // the second row's own beside it: the bars are the last one picked's
    v = view();
    v.rows[row + 1].pick(last), v = view();
    CHECK(v.color && v.rgb != 0x30E0A0);
}
