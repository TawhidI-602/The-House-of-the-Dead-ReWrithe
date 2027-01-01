// charsel4 (user 2026-11-09): whose look and sound a seat takes (Game::look_seat): the seat's own (P1 red, P2 blue, P3
// green, P4 yellow) except Rogan and G, "the legacy characters", who keep player 1's / player 2's in any seat; only with
// the seats' characters drawn (PC Mode or a Character Select pick), so the arcade's own games and the proofs keep the
// seat. The gunshot is always the seat's (user 2026-12-27: 0xA01208 player 1 / 3, 0xA01207 player 2 / 4, whoever is
// picked, so two players never share one by their picks). The label recolour
// (player_colours.h rankRecolour) takes the other label's own shades
#include "check.h"

#include "game/player_colours.h"
#include "game/runtime.h"
#include "game/charsel_tabs.h"
#include "game/charkind.h"
#include "game/gallery.h"
#include "game/charmaker.h"
#include "game/modchars.h"
#include "assets/mods.h"

#include <memory>

using namespace hotd;

namespace {

using GameA = port::Game<port::A>;
constexpr int kRogan = 1, kG = 2, kRogan2 = 3, kG2 = 4, kSophie = 5, kResearcher = 6, kNoPlayer = 0;
constexpr uint32_t kShotP1 = 0xA01208, kShotP2 = 0xA01207;

struct World {
    port::Mem mem;
    std::vector<uint32_t> copro = std::vector<uint32_t>(0x8000, 0);
    std::unique_ptr<port::Tgp> tgp;
    std::unique_ptr<game::Runtime> rt;
    World()
    {
        mem.map(port::Mem::kRam, port::Mem::kRamSize);
        tgp = std::make_unique<port::Tgp>(copro.data(), copro.size());
        rt = std::make_unique<game::Runtime>(mem, *tgp);
    }
    void picks(int a, int b, int c, int d)
    {
        rt->pm_char[0] = a, rt->pm_char[1] = b, rt->pm_char[2] = c, rt->pm_char[3] = d;
    }
};

} // namespace

TEST(charsel, legacy_rule_table)
{
    for (int seat = 0; seat < 4; ++seat) {
        CHECK_EQ(GameA::look_seat_of(seat, kRogan), 0);   // Rogan: player 1's in any seat
        CHECK_EQ(GameA::look_seat_of(seat, kG), 1);       // G: player 2's in any seat
        for (int ch : {kNoPlayer, kRogan2, kG2, kSophie, kResearcher, 7, 12, 19})
            CHECK_EQ(GameA::look_seat_of(seat, ch), seat);   // everyone else: the seat's own
    }
    CHECK_EQ(GameA::shot_cue_of(0), kShotP1);
    CHECK_EQ(GameA::shot_cue_of(1), kShotP2);
    CHECK_EQ(GameA::shot_cue_of(2), kShotP1);   // (player 3: player 1's gunshot, as before)
    CHECK_EQ(GameA::shot_cue_of(3), kShotP2);
}

TEST(charsel, arcade_games_keep_the_seat)
{
    // no PC Mode and no pick: the seat, whatever pm_char holds (its default {1, 0, 1, 2}: Rogan in seat 3, G in seat 4)
    World w;
    w.rt->pcmode = 0, w.rt->charpick = 0;
    w.picks(kG, kRogan, kRogan, kG);
    for (int p = 0; p < 4; ++p) {
        CHECK_EQ(w.rt->look_seat(p), p);
        CHECK_EQ(w.rt->shot_cue(p), (p & 1) == 0 ? kShotP1 : kShotP2);
    }
}

TEST(charsel, character_select_picks)
{
    World w;
    w.rt->charpick = 1;
    // the user's examples: G solo in seat 1 = blue; Rogan in seat 2 = red; Sophie in seat 1 = red (the seat). The
    // gunshot stays the seat's (user 2026-12-27)
    w.picks(kG, kG, kRogan2, kG2);
    CHECK_EQ(w.rt->look_seat(0), 1);
    CHECK_EQ(w.rt->shot_cue(0), kShotP1);
    w.picks(kSophie, kRogan, kRogan2, kG2);
    CHECK_EQ(w.rt->look_seat(0), 0);
    CHECK_EQ(w.rt->shot_cue(0), kShotP1);
    CHECK_EQ(w.rt->look_seat(1), 0);
    CHECK_EQ(w.rt->shot_cue(1), kShotP2);
    // both players G: both blue
    w.picks(kG, kG, kRogan2, kG2);
    CHECK_EQ(w.rt->look_seat(0), 1);
    CHECK_EQ(w.rt->look_seat(1), 1);
    // seats 3 / 4: a legacy character takes its own colour (not green / yellow), the others the seat's
    w.picks(kSophie, kResearcher, kG, kRogan);
    CHECK_EQ(w.rt->look_seat(2), 1);
    CHECK_EQ(w.rt->look_seat(3), 0);
    CHECK_EQ(w.rt->shot_cue(2), kShotP1);
    CHECK_EQ(w.rt->shot_cue(3), kShotP2);
    w.picks(kSophie, kResearcher, kRogan2, kG2);
    for (int p = 0; p < 4; ++p)
        CHECK_EQ(w.rt->look_seat(p), p);
    // the unpicked seats' defaults (main.cpp: k + 1: Rogan, G, Rogan 2, G 2) keep the seat
    w.picks(1, 2, 3, 4);
    for (int p = 0; p < 4; ++p)
        CHECK_EQ(w.rt->look_seat(p), p);
}

TEST(charsel, pc_mode_defaults_unchanged)
{
    World w;
    w.rt->pcmode = 1;
    // PC Mode's defaults: P1 Rogan, P2 G (or No Player until joining), 4 panels Rogan, G, Rogan 2, G 2: the seats' own
    w.picks(kRogan, kG, kRogan2, kG2);
    for (int p = 0; p < 4; ++p)
        CHECK_EQ(w.rt->look_seat(p), p);
    w.picks(kRogan, kNoPlayer, kRogan2, kG2);
    CHECK_EQ(w.rt->look_seat(1), 1);
    // swapped: G in seat 1, Rogan in seat 2
    w.picks(kG, kRogan, kRogan2, kG2);
    CHECK_EQ(w.rt->look_seat(0), 1);
    CHECK_EQ(w.rt->look_seat(1), 0);
    CHECK_EQ(w.rt->shot_cue(0), kShotP1);
    CHECK_EQ(w.rt->shot_cue(1), kShotP2);
}

TEST(charsel, online_same_on_both_pcs)
{
    // the picks are synced (pm_char, charpick): two runtimes with the same picks compute the same looks / cues
    World a, b;
    for (int mode = 0; mode < 3; ++mode)
        for (int c0 = 0; c0 < 8; ++c0)
            for (int c1 = 0; c1 < 8; ++c1) {
                for (World* w : {&a, &b}) {
                    w->rt->pcmode = mode == 1, w->rt->charpick = mode == 2;
                    w->picks(c0, c1, (c0 + 3) % 8, (c1 + 5) % 8);
                }
                for (int p = 0; p < 4; ++p) {
                    CHECK_EQ(a.rt->look_seat(p), b.rt->look_seat(p));
                    CHECK_EQ(a.rt->shot_cue(p), b.rt->shot_cue(p));
                }
            }
}

TEST(charsel, label_rank_recolour)
{
    // a 4 x 1 "label" of player 1's art: a dark rim (neutral), two reds of different brightness, a white core
    uint8_t px[4 * 4] = {20, 20, 20, 255, 120, 10, 10, 255, 250, 40, 30, 255, 255, 255, 255, 255};
    // player 2's label's coloured texels (blue) and one neutral one that must not be used
    const uint8_t ref[3 * 4] = {30, 60, 200, 255, 200, 200, 200, 255, 10, 20, 90, 255};
    CHECK(game::artTexelColoured(px + 4, 0));
    CHECK(!game::artTexelColoured(px + 0, 0));
    CHECK(!game::artTexelColoured(px + 12, 0));
    CHECK(game::artTexelColoured(ref + 0, 1));
    CHECK(!game::artTexelColoured(ref + 4, 1));
    CHECK(game::rankRecolour(px, 4, 1, 0, 0, 4, 1, 0, ref, 3, 1));
    // the darker red takes the darker blue, the brighter red the brighter blue; rim and core stay
    CHECK_EQ(int(px[4]), 10);
    CHECK_EQ(int(px[6]), 90);
    CHECK_EQ(int(px[8]), 30);
    CHECK_EQ(int(px[10]), 200);
    CHECK_EQ(int(px[0]), 20);
    CHECK_EQ(int(px[12]), 255);
    // again: nothing red is left (the arcade pass may run it on the same picture twice)
    CHECK(!game::rankRecolour(px, 4, 1, 0, 0, 4, 1, 0, ref, 3, 1));
}

// charsel5 (user 2026-12-21): Character Select's tabs: the roster in HOTD1, a rig character by its mod.ini franchise
// (HOTD1 / HOTD2; none: Mods), a character mod's preset in Mods, the player's own Character Maker characters in Custom
TEST(charsel, franchise_tabs)
{
    ModPack p;
    p.id = "pack";
    ModPack::CharDef c;
    CHECK(parseCharLine(p, c, "franchise", "HOTD2") && c.franchise == 2);
    CHECK(parseCharLine(p, c, "series", "The House of the Dead") && c.franchise == 1);
    CHECK(parseCharLine(p, c, "franchise", "hotd-2") && c.franchise == 2);
    CHECK(parseCharLine(p, c, "franchise", "none") && c.franchise == 0);
    CHECK(!parseCharLine(p, c, "franchise", "Resident Evil"));
    CHECK_EQ(c.franchise, 0);   // (not understood: unchanged)
    CHECK_EQ(game::charsel::tabOfEntry(2, true), int(game::charsel::kTabHotd2));
    CHECK_EQ(game::charsel::tabOfEntry(1, true), int(game::charsel::kTabHotd1));
    CHECK_EQ(game::charsel::tabOfEntry(0, true), int(game::charsel::kTabMods));
    CHECK_EQ(game::charsel::tabOfEntry(-1, true), int(game::charsel::kTabMods));
    CHECK_EQ(game::charsel::tabOfEntry(-1, false), int(game::charsel::kTabCustom));
    // the list as main builds it: the player's own first, then the rig mods' characters (modchars::load)
    auto& lib = game::charmaker::library().list;
    lib.clear();
    lib.emplace_back();   // 60: the player's own
    lib.emplace_back();   // 61: a character mod's preset
    lib.back().mod = "charmod", lib.back().readOnly = true;
    ModPack pk;
    pk.id = "hotd2pack";
    for (int f : {2, 0, 1}) {
        ModPack::CharDef d;
        d.name = "C" + std::to_string(f);
        d.franchise = f;
        pk.chars.push_back(d);
    }
    game::modchars::load({pk});
    if (!CHECK_EQ(lib.size(), size_t(5))) return;
    CHECK_EQ(game::charsel::tabOf(1), int(game::charsel::kTabHotd1));
    CHECK_EQ(game::charsel::tabOf(19), int(game::charsel::kTabHotd1));
    CHECK_EQ(game::charsel::tabOf(60), int(game::charsel::kTabCustom));
    CHECK_EQ(game::charsel::tabOf(61), int(game::charsel::kTabMods));
    CHECK_EQ(game::charsel::tabOf(62), int(game::charsel::kTabHotd2));
    CHECK_EQ(game::charsel::tabOf(63), int(game::charsel::kTabMods));
    CHECK_EQ(game::charsel::tabOf(64), int(game::charsel::kTabHotd1));
    std::vector<int> tabs[game::charsel::kTabCount];
    game::charsel::split({1, 2, 60, 61, 62, 63, 64}, tabs);
    CHECK(tabs[game::charsel::kTabHotd1] == std::vector<int>({1, 2, 64}));
    CHECK(tabs[game::charsel::kTabHotd2] == std::vector<int>({62}));
    CHECK(tabs[game::charsel::kTabMods] == std::vector<int>({61, 63}));
    CHECK(tabs[game::charsel::kTabCustom] == std::vector<int>({60}));
    game::modchars::load({});
    lib.clear();
}

// charsel5 (user 2026-12-20): a mod's [character] is selectable as soon as its mod is On, creatures too (no clear
// needed); the unlock rule is the built-in zombies' only (a Character Maker character with a creature body). Character
// Select's offer and the game's table (pm_custom_locked) agree
TEST(charsel, mod_characters_never_locked)
{
    using game::charsel::entryUsable;
    CHECK(entryUsable(0, true, false));     // a mod's creature character, game not cleared: offered
    CHECK(entryUsable(5, false, false));    // a mod's human character
    CHECK(!entryUsable(-1, true, false));   // a Character Maker zombie before the clear: locked
    CHECK(entryUsable(-1, true, true));     // ... after it
    CHECK(entryUsable(-1, false, false));   // a Character Maker human: always
    auto& lib = game::charmaker::library().list;
    lib.clear();
    lib.emplace_back();   // 60: the player's own zombie
    lib.back().preset.body = 11;
    lib.back().preset = game::charmaker::sanitized(lib.back().preset);
    ModPack pk;
    pk.id = "pack";
    ModPack::CharDef d;
    d.name = "Zombie";
    d.group = "creature";
    d.franchise = 2;
    pk.chars.push_back(d);
    game::modchars::load({pk});   // 61: a mod's creature character
    if (!CHECK_EQ(lib.size(), size_t(2))) return;
    CHECK(lib[0].preset.group() == game::charmaker::kCreature && lib[1].preset.group() == game::charmaker::kCreature);
    game::charmaker::syncCharacterTable(false);
    CHECK(GameA::pm_custom_locked[0]);
    CHECK(!GameA::pm_custom_locked[1]);
    game::modchars::load({});
    lib.clear();
    game::charmaker::syncCharacterTable(true);
}

// fe2 (user 2026-12-22: "I would like the hotd2 characters to be categorized by types like players, human npcs,
// creatures, and bosses if they are humanoid while separated by chapters"; "make the same format for hotd2"): the
// [character] category / chapter keys, the type a character with none takes (its rig file's family) and the HOTD2 tab's
// grid order (type, then first chapter, ties in the mods' order); the HOTD1 tab is never reordered
namespace {
struct H2Row { const char* rig; const char* group; int kind; std::vector<int> chapters; int franchise; };
ModPack h2Pack(const std::vector<H2Row>& rows)
{
    ModPack pk;
    pk.id = "hotd2pack";
    for (const H2Row& r : rows) {
        ModPack::CharDef d;
        d.name = r.rig;
        d.rig = std::string("C:/pack/rig/") + r.rig + ".glb";
        d.group = r.group, d.kind = r.kind, d.chapters = r.chapters, d.franchise = r.franchise;
        pk.chars.push_back(d);
    }
    return pk;
}
// a boss, a zombie (chapters 2, 3), a civilian (training, 3), a player (every chapter), an HOTD1 character, a zombie
// (chapter 1), a police officer with no chapter, the tutorial agent (training), a recap character (the prologue)
const std::vector<H2Row> kH2Rows = {{"boss5", "human", 3, {5}, 2},          {"znken", "creature", -1, {3, 2}, 2},
                                    {"hito_fem", "human", -1, {11, 3}, 2},  {"player1", "human", 0, {1, 2, 10}, 2},
                                    {"hotd1guy", "human", -1, {}, 1},       {"znsam2", "creature", 2, {1}, 2},
                                    {"deka_otoko", "human", 1, {}, 2},      {"tutorial", "human", 1, {11}, 2},
                                    {"logan_hod1", "human", 1, {0}, 2}};
} // namespace

TEST(charsel, hotd2_by_type_then_chapter)
{
    namespace ck = game::charkind;
    ModPack p;
    p.id = "pack";
    ModPack::CharDef c;
    CHECK(parseCharLine(p, c, "category", "player") && c.kind == ck::kPlayer);
    CHECK(parseCharLine(p, c, "category", "Human") && c.kind == ck::kHuman);
    CHECK(parseCharLine(p, c, "category", "creature") && c.kind == ck::kCreature);
    CHECK(parseCharLine(p, c, "category", "boss") && c.kind == ck::kBoss);
    CHECK(!parseCharLine(p, c, "category", "child") && c.kind == ck::kBoss);   // (not understood: unchanged)
    CHECK(parseCharLine(p, c, "group", "human") && c.group == "human");
    CHECK(!parseCharLine(p, c, "group", "boss"));   // (the body: human / creature only, as before)
    CHECK(parseCharLine(p, c, "chapter", "1, 2, 3, intro, ending") && c.chapters == std::vector<int>({1, 2, 3, 0, 10}));
    CHECK(parseCharLine(p, c, "chapter", "recap") && c.chapters == std::vector<int>({0}));
    CHECK(parseCharLine(p, c, "chapter", "training") && c.chapters == std::vector<int>({11}));
    CHECK(!parseCharLine(p, c, "chapter", "2, bonus") && c.chapters == std::vector<int>({11}));   // (refused whole)
    CHECK(!parseCharLine(p, c, "chapter", "12"));
    // no type said: the rig file's family, else the group
    CHECK_EQ(ck::kindOf(-1, "human", "rig/player1.glb"), int(ck::kPlayer));
    CHECK_EQ(ck::kindOf(-1, "human", "rig/player_gold.glb"), int(ck::kPlayer));
    CHECK_EQ(ck::kindOf(-1, "human", "rig/deka_musume.glb"), int(ck::kHuman));
    CHECK_EQ(ck::kindOf(-1, "human", "rig/logan.glb"), int(ck::kHuman));
    CHECK_EQ(ck::kindOf(-1, "human", "rig/b6boss5.glb"), int(ck::kBoss));
    CHECK_EQ(ck::kindOf(-1, "human", "rig/boss4_hod1.glb"), int(ck::kBoss));
    CHECK_EQ(ck::kindOf(-1, "creature", "rig/znken.glb"), int(ck::kCreature));
    CHECK_EQ(ck::kindOf(ck::kHuman, "human", "rig/player1.glb"), int(ck::kHuman));   // (said: wins)
    CHECK_EQ(ck::first({3, 0, 10}), 3);   // (a numbered chapter before the prologue / ending)
    CHECK_EQ(ck::first({11, 4}), 4);
    CHECK_EQ(ck::first({10, 0}), 0);
    CHECK_EQ(ck::first({}), -1);
    CHECK(ck::orderKey(ck::kPlayer, -1) < ck::orderKey(ck::kHuman, ck::kPrologue));
    CHECK(ck::orderKey(ck::kHuman, ck::kPrologue) < ck::orderKey(ck::kHuman, 1));
    CHECK(ck::orderKey(ck::kHuman, 9) < ck::orderKey(ck::kHuman, ck::kEnding));
    CHECK(ck::orderKey(ck::kHuman, ck::kTraining) < ck::orderKey(ck::kHuman, -1));
    CHECK(ck::orderKey(ck::kCreature, -1) < ck::orderKey(ck::kBoss, 1));
    CHECK_EQ(ck::groupLine(ck::kCreature, 2), std::string("Creatures, Chapter 2"));
    CHECK_EQ(ck::groupLine(ck::kBoss, ck::kPrologue), std::string("Bosses, Prologue"));
    CHECK_EQ(ck::groupLine(ck::kHuman, ck::kTraining), std::string("Human NPCs, Training"));
    CHECK_EQ(ck::groupLine(ck::kPlayer, -1), std::string("Players"));
    CHECK_EQ(ck::appears({6}), std::string("Chapter 6"));
    CHECK_EQ(ck::appears({3, 1, 2, 0, 10, 2}), std::string("Chapters 1, 2, 3, Prologue, Ending"));
    CHECK_EQ(ck::appears({11}), std::string("Training"));
    CHECK_EQ(ck::appears({}), std::string());
    auto& lib = game::charmaker::library().list;
    lib.clear();
    game::modchars::load({h2Pack(kH2Rows)});
    if (!CHECK_EQ(lib.size(), size_t(9))) return;
    std::vector<int> tabs[game::charsel::kTabCount];
    game::charsel::split({1, 2, 60, 61, 62, 63, 64, 65, 66, 67, 68}, tabs);
    CHECK(tabs[game::charsel::kTabHotd1] == std::vector<int>({1, 2, 64}));   // (the HOTD1 tab: as it was)
    std::vector<int> h2 = tabs[game::charsel::kTabHotd2];
    CHECK(h2 == std::vector<int>({60, 61, 62, 63, 65, 66, 67, 68}));
    game::charsel::orderByKind(h2);
    // the player; the people: prologue, chapter 3, training, none; the creatures by chapter; the boss
    CHECK(h2 == std::vector<int>({63, 68, 62, 67, 66, 65, 61, 60}));
    int kind = -1, chapter = -9;
    CHECK(game::charsel::kindOf(61, kind, chapter) && kind == ck::kCreature && chapter == 2);
    CHECK(game::charsel::kindOf(66, kind, chapter) && kind == ck::kHuman && chapter == -1);
    CHECK(!game::charsel::kindOf(1, kind, chapter));   // (the roster: no mod character)
    game::modchars::load({});
    lib.clear();
}

// fe2 (user 2026-12-22: "better categorizing of the hotd2 ... They need to be structured and work like hotd1 side"): the
// Gallery's HOTD2 section files the [character]s under the type Character Select gives them, by first chapter inside
// each, with their chapters as the Appears line
TEST(charsel, gallery_hotd2_categories)
{
    auto& lib = game::charmaker::library().list;
    lib.clear();
    const ModPack pk = h2Pack(kH2Rows);
    game::modchars::load({pk});
    texturePacks().setActive({pk});
    game::galleryRegisterMods([](const std::string&) { return std::vector<int>(); });
    std::vector<std::pair<std::string, int>> got;
    for (const game::GalleryEntry& e : game::galleryEntries())
        if (game::galleryIsHotd2(e.category)) got.push_back({e.name, e.category});
    const std::vector<std::pair<std::string, int>> want = {
        {"player1", game::kGalH2Players},     {"logan_hod1", game::kGalH2Humans}, {"hito_fem", game::kGalH2Humans},
        {"tutorial", game::kGalH2Humans},     {"deka_otoko", game::kGalH2Humans}, {"znsam2", game::kGalH2Creatures},
        {"znken", game::kGalH2Creatures},     {"boss5", game::kGalH2Bosses}};
    CHECK(got == want);
    for (const game::GalleryEntry& e : game::galleryEntries()) {
        if (std::string(e.name) == "znken") CHECK_EQ(std::string(e.where), std::string("Chapters 2, 3"));
        if (std::string(e.name) == "deka_otoko") CHECK_EQ(std::string(e.where), std::string());
    }
    texturePacks().setActive({});
    game::modchars::load({});
    game::galleryRegisterMods([](const std::string&) { return std::vector<int>(); });
    CHECK(!game::galleryHasHotd2());   // (no HOTD2 mod: the Gallery as before)
    lib.clear();
}

// launchqa (QA 12-22 #L2): the Classic select's seat boxes: inside the 640-unit page with its 20-unit margins, never
// narrower than the 4-player 150 that v1.5.0 used, and wider with fewer players (2: 300, 3: 200) so HOTD2 names fit
TEST(charsel, seat_boxes_fit_the_page)
{
    for (int n = 2; n <= 4; ++n) {
        const int w = game::charsel::seatBoxWidth(n);
        CHECK(n * w <= 600);
        CHECK(w >= 150);
    }
    CHECK_EQ(game::charsel::seatBoxWidth(2), 300);
    CHECK_EQ(game::charsel::seatBoxWidth(3), 200);
    CHECK_EQ(game::charsel::seatBoxWidth(4), 150);
}

// 2026-12-31: a custom or a pack's character in seats 3 / 4 plays by Rogan's or G's rules (pm_char), but shows its seat's
// color: it took red / blue for green / yellow
TEST(charsel, custom_characters_keep_seats_3_4_colors)
{
    World w;
    w.rt->charpick = 1;
    w.picks(kRogan, kG, kRogan, kG);
    w.rt->own_look = 0;
    CHECK_EQ(w.rt->look_seat(2), 0);   // (the game's own Rogan and G: theirs in any seat)
    CHECK_EQ(w.rt->look_seat(3), 1);
    w.rt->own_look = 1u << 2 | 1u << 3;
    CHECK_EQ(w.rt->look_seat(0), 0);
    CHECK_EQ(w.rt->look_seat(1), 1);
    CHECK_EQ(w.rt->look_seat(2), 2);
    CHECK_EQ(w.rt->look_seat(3), 3);
}
