// zombieplay (user 2026-12-17): the playable zombies / Magician / Syndy (port/zombie_chars.h, game/zombieplay.h):
// the roster's rules (every row valid, unique, the online range), the unlock (any Chapter 4 finish, kept in unlocks.ini),
// the hurt cries, the typewriter's places, and that the default characters are untouched.
#include "check.h"

#include "game/runtime.h"
#include "game/unlocks.h"
#include "game/zombieplay.h"
#include "net/session.h"
#include "port/zombie_chars.h"

#include <map>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <set>
#include <string>

using namespace hotd;
namespace fs = std::filesystem;

namespace {
using GameA = port::Game<port::A>;
namespace pz = port::zp;
}

TEST(zombieplay, roster_rows_are_valid)
{
    std::set<std::string> keys, names;
    std::set<int> types;
    for (const pz::Entry& e : pz::kRoster) {
        CHECK(e.name && e.key && e.group && e.stand && e.hurtNote);
        CHECK(keys.insert(e.key).second);     // (a --char word names one character)
        CHECK(names.insert(e.name).second);
        CHECK(types.insert(e.type).second);   // (one card per body)
        CHECK(e.type >= 0 && e.type < 94);
        CHECK(e.base >= 1 && e.base <= 6);    // (plays by one of the PC's six)
        CHECK(e.tw[0] > 0.1f && e.tw[0] < 5.0f);
        CHECK(e.hurtType >= 0 || e.hurtCue != 0);
    }
    // the roster follows the Extra Characters and ends inside an input's 5-bit character field, with room to spare
    // (a value past the last one stays an invalid roster id: refused online)
    CHECK_EQ(pz::kFirst, GameA::kPmPcChars + 13);
    CHECK_EQ(GameA::kPmCharCount, pz::kLastChar + 1);
    CHECK(pz::kLastChar < 31);
    CHECK_EQ(net::kPmCharMax, pz::kLastChar);
    // the exclusions the user asked for are not in it: no monkeys, dogs, slugs / frogs, short ones
    for (int t : {0, 1, 7, 8, 9, 40, 41, 42, 43, 44, 18})
        CHECK(types.count(t) == 0);
    // every character the pick offers has a name and its rules' table row
    for (int ch = pz::kFirst; ch <= pz::kLastChar; ++ch) {
        const auto* x = GameA::pm_extra(ch);
        CHECK(x != nullptr);
        CHECK_EQ(std::string(GameA::pm_table(ch).name), std::string(x->name));
        CHECK_EQ(GameA::pm_table(ch).hp, GameA::pm_table(x->base).hp);   // (the rules are the base's)
    }
    CHECK(GameA::pm_extra(pz::kLastChar + 1) == nullptr);
}

TEST(zombieplay, online_accepts_only_roster_ids)
{
    using net::Input;
    CHECK(Input::flagsOk(Input::kStart | pz::kLastChar << Input::kCharShift));
    CHECK(Input::flagsOk(Input::kStart | pz::kFirst << Input::kCharShift));
    CHECK(!Input::flagsOk(Input::kStart | (pz::kLastChar + 1) << Input::kCharShift));
    CHECK(!Input::flagsOk(0xFF));
}

TEST(zombieplay, unlock_is_kept_and_gates_the_pick)
{
    const fs::path dir = fs::temp_directory_path() / "hotd_zp_unlock_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    game::unlocks::setGameClearedForTest(false);
    game::zp::unlockedFlag() = false;
    CHECK_EQ(game::zp::lastPick(), pz::kLastBase);   // (locked: the pick screens are as before)
    game::zp::init(dir.string(), false);
    CHECK(!game::zp::unlocked());
    CHECK(!fs::exists(dir / "unlocks.ini"));
    game::zp::onGameCleared();                       // (a Chapter 4 finish)
    CHECK(game::zp::unlocked());
    CHECK_EQ(game::zp::lastPick(), pz::kLastChar);
    CHECK(fs::exists(dir / "unlocks.ini"));
    // what a later start reads back: the key the Character Maker's Creature group reads too
    {
        std::ifstream f(dir / "unlocks.ini");
        const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        CHECK(text.find("[unlocks]") != std::string::npos);
        CHECK(text.find("game_cleared = 1") != std::string::npos);
    }
    // a read-only run (a test without its own settings folder) never writes it
    fs::remove(dir / "unlocks.ini", ec);
    game::unlocks::setGameClearedForTest(false);
    game::zp::unlockedFlag() = false;
    game::zp::init(dir.string(), true);
    game::zp::onGameCleared();
    CHECK(!fs::exists(dir / "unlocks.ini"));
    game::unlocks::setGameClearedForTest(false);
    game::zp::unlockedFlag() = false;
    fs::remove_all(dir, ec);
}

TEST(zombieplay, typewriter_defaults_are_rogans_and_gs)
{
    // (user 2026-12-17: Rogan and G keep their tuned values; a body without a row has them too)
    for (int t : {2, 13, 14, 15, 17, 34, 60, 77}) {
        const game::zp::TypewriterPlace p = game::zp::typewriterPlace(t);
        CHECK_EQ(p.scale, 1.1f);
        CHECK_EQ(p.at[0], 1.6f);
        CHECK_EQ(p.at[1], 1.5f);
        CHECK_EQ(p.at[2], 0.0f);
        CHECK_EQ(p.tiltDeg, 18.0f);
    }
}

namespace {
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
};
}

TEST(zombieplay, hurt_cry_only_for_the_extras_never_the_defaults)
{
    World w;
    w.rt->charpick = 1;
    // the defaults (and the PC's six): the arcade's choice exactly (the formula as it was before zombieplay)
    auto original = [](int p, int ch, uint32_t cue) {
        const int look = GameA::look_seat_of(p, ch);
        if (cue < 0xA01455u || cue > 0xA0145Au || look == p)
            return cue;
        return ((look & 1) != 0 ? 0xA01458u : 0xA01455u) + (cue - 0xA01455u) % 3;
    };
    for (int ch = 0; ch <= 6; ++ch)
        for (int p = 0; p < 4; ++p) {
            w.rt->pm_char[p] = ch;
            for (uint32_t cue : {0xA01455u, 0xA01456u, 0xA01457u, 0xA01458u, 0xA01459u, 0xA0145Au, 0xA0120Au}) {
                const uint32_t got = w.rt->voice_cue(p, cue);
                if (ch >= 5 && cue != 0xA0120Au)   // (user 2026-12-28: Sophie and the Researcher cry as the civilians, no more as Rogan / G)
                    CHECK(ch == 5 ? (got >= 0xA0F3FBu && got <= 0xA0F3FCu) : got == 0xA0133Du || got == 0xA01335u || got == 0xA0132Cu);
                else CHECK_EQ(got, original(p, ch, cue));
            }
        }
    // the Magician: his own boss cry for any of the player's hit cries, nothing else changed
    int mag = -1;
    for (int ch = pz::kFirst; ch <= pz::kLastChar; ++ch)
        if (std::string(GameA::pm_extra(ch)->key) == "magician")
            mag = ch;
    CHECK(mag > 0);
    w.rt->pm_char[0] = mag;
    for (uint32_t cue : {0xA01455u, 0xA01456u, 0xA01457u, 0xA01458u, 0xA01459u, 0xA0145Au})
        CHECK_EQ(w.rt->voice_cue(0, cue), 0xA0145Cu);   // (0xA01466, before, only stops a sound: he was silent)
    // every other built-in character: the user's picks (2026-12-28), each cry of the set heard in turn
    const auto heard = [&](const std::string& key) {
        std::set<uint32_t> s;
        for (int ch = 7; ch < GameA::kPmCharEnd; ++ch)
            if (const GameA::PmExtra* x = GameA::pm_extra(ch); x && key == x->key) {
                w.rt->pm_char[1] = ch;
                for (int i = 0; i < 12; ++i) s.insert(w.rt->voice_cue(1, i % 2 ? 0xA01458u : 0xA01459u));
            }
        return s;
    };
    const std::set<uint32_t> men = {0xA0133Du, 0xA01335u, 0xA0132Cu}, women = {0xA0F3FBu, 0xA0F3FCu}, none = {0xA0F3FFu}, curien = {0xA0133Du};
    for (const char* k : {"r1", "r2", "r3", "r4", "r5", "r6"}) CHECK(heard(k) == men);
    CHECK(heard("curien") == curien);   // (his groan when the Magician hits him)
    for (const char* k : {"w1", "w2", "w3", "w4"}) CHECK(heard(k) == women);
    for (const char* k : {"curien2", "zsophie"}) CHECK(heard(k) == none);
    CHECK(heard("syndy") == (std::set<uint32_t>{0xA01321u, 0xA0145Cu}));
    CHECK_EQ(w.rt->voice_cue(0, 0xA01208u), 0xA01208u);   // (other cues pass)
}

// the scream of a fall (user 2026-12-28): each character's own; the arcade's own players as the arcade
TEST(zombieplay, fall_scream_by_the_character)
{
    World w;
    w.rt->charpick = 1;
    for (int p = 0; p < 2; ++p) {   // Rogan and G, in either seat
        const uint32_t cue = p ? 0xA0145Au : 0xA01457u;
        for (int ch = 0; ch <= 4; ++ch) {
            w.rt->pm_char[p] = ch;
            CHECK_EQ(w.rt->fall_cue(p, cue), w.rt->voice_cue(p, cue));
        }
        w.rt->pm_char[p] = 5;
        CHECK_EQ(w.rt->fall_cue(p, cue), 0xA0132Bu);   // Sophie
        w.rt->pm_char[p] = 6;
        CHECK_EQ(w.rt->fall_cue(p, cue), (GameA::look_seat_of(p, 6) & 1) != 0 ? 0xA0145Au : 0xA01457u);   // the Researcher: Rogan's / G's
    }
    // (0: Rogan's or G's. The large ones' hurt cue comes from the game's table, not mapped here: they are played in a run)
    const std::map<std::string, uint32_t> want = {{"r1", 0}, {"r6", 0}, {"w1", 0xA01329}, {"w4", 0xA01329}, {"curien", 0xA0133D},
        {"curien2", 0xA0F3FF}, {"zsophie", 0xA0F3FF}, {"syndy", 0xA01322}, {"magician", 0xA0145B},
        {"sam", 0xA0131F}, {"kageo", 0xA0131F}, {"moody", 0xA0131F}, {"lubin", 0xA0131F}};
    size_t seen = 0;
    for (const auto& [k, code] : want)
        for (int ch = 7; ch < GameA::kPmCharEnd; ++ch)
            if (const GameA::PmExtra* x = GameA::pm_extra(ch); x && k == x->key) {
                ++seen;
                w.rt->pm_char[0] = ch;
                const uint32_t got = w.rt->fall_cue(0, 0xA01457u);
                if (code) CHECK_EQ(got, code);
                else CHECK(got == 0xA01457u || got == 0xA0145Au);
            }
    CHECK_EQ(seen, want.size());
}
