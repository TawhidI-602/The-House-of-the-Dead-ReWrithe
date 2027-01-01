// roster3 (user 2026-12-28): every humanoid HOTD1 creature playable (port/zombie_chars.h kMore), each seen online as
// itself (protocol 25: 16-bit input flags): the new rows, the numbers the wire accepts and refuses.
#include "check.h"

#include "game/charmaker.h"
#include "game/frontend.h"
#include "game/gallery.h"
#include "game/modchars.h"
#include "game/pm_portraits.h"
#include "game/runtime.h"
#include "net/session.h"
#include "port/zombie_chars.h"

#include <cstring>
#include <set>
#include <string>

using namespace hotd;

namespace {
using GameA = port::Game<port::A>;
namespace pz = port::zp;
using net::Input;
}

TEST(roster3, every_row_is_a_character)
{
    std::set<std::string> keys;
    std::set<int> types;
    pz::each([&](const pz::Entry& e) { CHECK(keys.insert(e.key).second); CHECK(types.insert(e.type).second); });
    for (int t : {57, 3, 47, 84, 83, 33, 30, 32, 52, 5, 56, 12}) CHECK(types.count(t) == 1);
    CHECK_EQ(GameA::kPmCharEnd, pz::kMoreLast + 1);
    CHECK(GameA::kPmCharEnd <= GameA::kPmCustomFirst);
    for (int ch = pz::kMoreFirst; ch <= pz::kMoreLast; ++ch) {
        const auto* x = GameA::pm_extra(ch);
        CHECK(x != nullptr);
        CHECK_EQ(std::string(GameA::pm_table(ch).name), std::string(x->name));
        CHECK_EQ(GameA::pm_table(ch).hp, GameA::pm_table(x->base).hp);
    }
}

// the large ones (enemy_voice's set 0) cry 0xA01321, the others the creatures' two in turn
TEST(roster3, hurt_sounds)
{
    for (int t : {3, 12, 30, 32, 33, 47, 84}) CHECK(pz::voiceSet0(t));
    for (int t : {57, 83, 52, 5, 56}) CHECK(!pz::voiceSet0(t));
}

TEST(roster3, the_wire_takes_the_new_numbers_only)
{
    std::set<int> good;
    for (int c = 0; c < 64; ++c) {
        const bool known = c == 0 || GameA::pm_extra(c) != nullptr || c < GameA::kPmPcChars;
        CHECK_EQ(net::netChar(c), known);
        CHECK_EQ(Input::flagsOk(uint16_t(Input::kStart | c << Input::kCharShift)), known);
    }
    CHECK(net::netChar(57) && !net::netChar(31) && !net::netChar(58) && !net::netChar(60));
    CHECK(!Input::flagsOk(0x200));   // (past the character's bits, and no Survival code)
    CHECK(!Input::flagsOk(uint16_t(Input::kStart | 0x400)));
}

TEST(roster3, settings_and_roster_round_trip)
{
    net::Settings s;
    s.pcMode = 1;
    const int pick[4] = {57, 40, 46, 1};
    for (int k = 0; k < 4; ++k) s.pmChar[k] = uint8_t(pick[k]);
    std::vector<uint8_t> v = net::encodeSettings(s);
    net::Settings t;
    CHECK(net::decodeSettings(v.data(), v.size(), t));
    for (int k = 0; k < 4; ++k) CHECK_EQ(int(t.pmChar[k]), pick[k]);
    s.pmChar[0] = 58;
    v = net::encodeSettings(s);
    CHECK(!net::decodeSettings(v.data(), v.size(), t));
    net::RosterSeat r[4] = {}, d[4];
    r[1] = {true, 3, "Debu", -1, 57};
    std::vector<uint8_t> rv = net::encodeRoster(r);
    CHECK(net::decodeRoster(rv.data(), rv.size(), d));
    CHECK_EQ(d[1].pcChar, 57);
}

// the input log of a running game: a character past 31 travels ("WL": two bytes of flags); a bad one is refused
TEST(roster3, input_log_wide)
{
    const auto log = [](uint16_t flags) {
        std::vector<uint8_t> v = {'W', 'L', 1, 0, 0, 0, 0, 0, 1, 0};   // 1 frame, no restarts, a run of 1
        for (int pc = 0; pc < 2; ++pc) {
            v.push_back(uint8_t(flags)), v.push_back(uint8_t(flags >> 8));
            for (int k = 0; k < 8; ++k) v.push_back(0);
        }
        return v;
    };
    std::vector<std::array<Input, 2>> frames;
    std::vector<uint32_t> restarts;
    CHECK(net::decodeInputLog(log(uint16_t(Input::kStart | 57 << Input::kCharShift)), frames, restarts));
    CHECK_EQ(int(frames[0][1].flags >> Input::kCharShift), 57);
    CHECK(!net::decodeInputLog(log(uint16_t(Input::kStart | 58 << Input::kCharShift)), frames, restarts));
}

// a pack's characters online: 6 bytes (a number and the HOTD1 character drawn without the pack), every byte checked
TEST(roster3, rig_identity_round_trip_and_bad_data)
{
    namespace cm = game::charmaker;
    const std::vector<uint8_t> b = cm::wireRig(0xDEADBEEFu, 57);
    CHECK_EQ(int(b.size()), cm::kWireRigBytes);
    CHECK_EQ(size_t(cm::kWireRigBytes), net::Session::kCharPresetRigBytes);
    uint32_t id = 0;
    int as = 0;
    CHECK(cm::decodeRig(b.data(), b.size(), id, as));
    CHECK(id == 0xDEADBEEFu && as == 57);
    for (int bad : {0, 31, 39, 58, 60, 255}) {   // a stand-in that is no HOTD1 character
        std::vector<uint8_t> v = b;
        v[5] = uint8_t(bad);
        CHECK(!cm::decodeRig(v.data(), v.size(), id, as));
    }
    std::vector<uint8_t> v = b;
    v[0] = 1;
    CHECK(!cm::decodeRig(v.data(), v.size(), id, as));
    CHECK(!cm::decodeRig(b.data(), b.size() - 1, id, as));
    const std::vector<uint8_t> none = cm::wireRig(0, 1);
    CHECK(!cm::decodeRig(none.data(), none.size(), id, as));
    cm::clearRemote();
    CHECK(cm::takeRemote(1, b.data(), b.size(), 100));
    CHECK_EQ(cm::library().remoteRig[1], 0xDEADBEEFu);
    CHECK_EQ(cm::library().remoteAs[1], 57);
    CHECK(!cm::takeRemote(1, v.data(), v.size(), 5000));   // (garbage: the seat's own character again)
    CHECK(!cm::library().remote[1] && cm::library().remoteRig[1] == 0);
    cm::clearRemote();
}

// a PC without the pack draws the closest HOTD1 character; the logic's character is untouched
TEST(roster3, unknown_pack_draws_the_stand_in)
{
    namespace cm = game::charmaker;
    CHECK_EQ(game::modchars::byNetId(0x12345678u), -1);
    port::Mem mem;
    mem.map(port::Mem::kRam, port::Mem::kRamSize);
    std::vector<uint32_t> copro(0x8000, 0);
    port::Tgp tgp(copro.data(), copro.size());
    game::Runtime rt(mem, tgp);
    rt.charpick = 1;
    rt.pm_char[1] = 1;
    cm::clearRemote();
    const std::vector<uint8_t> b = cm::wireRig(0x12345678u, 46);
    CHECK(cm::takeRemote(1, b.data(), b.size(), 100));
    rt.actor_pm_sync();
    CHECK_EQ(rt.actorSwap[1], 57);   // character 46: Bourbon, type 57
    CHECK_EQ(rt.pm_char[1], 1);
    cm::clearRemote();
}

TEST(roster3, stand_ins)
{
    namespace mc = game::modchars;
    const auto key = [](int c) { return std::string(c < GameA::kPmPcChars ? (c == 1 ? "rogan" : c == 2 ? "g" : c == 5 ? "sophie" : "?") : GameA::pm_extra(c)->key); };
    CHECK_EQ(key(mc::standInFor("logan", "human")), std::string("rogan"));
    CHECK_EQ(key(mc::standInFor("Hou_HOD1", "human")), std::string("g"));
    CHECK_EQ(key(mc::standInFor("player3", "human")), std::string("sophie"));
    CHECK_EQ(key(mc::standInFor("boss5", "human")), std::string("magician"));
    CHECK_EQ(key(mc::standInFor("zsass", "creature")), std::string("drake"));
    CHECK_EQ(key(mc::standInFor("hito_galjk", "human")), std::string("w1"));
    CHECK_EQ(key(mc::standInFor("hito_man", "human")), std::string("r1"));
    CHECK_EQ(key(mc::standInFor("znunknown", "creature")), std::string("sam"));
    // a Creator character of a pack's parts without the pack: a HOTD1 one of its group, no pack numbers
    game::charmaker::Preset p;
    p.body = p.part[1] = p.part[2] = p.part[3] = 23;
    for (uint32_t& v : p.pack) v = 7;
    const game::charmaker::Preset s = game::charmaker::standIn(p);
    CHECK(!s.packed() && s.body == 23);
}

TEST(roster3, one_frontend_layout)
{
    // the portraits' code (hotd_engine) and the game see one Frontend layout (the portrait sheet's crash)
    CHECK_EQ(game::pmFrontendSize(), sizeof(game::Frontend));
}

TEST(roster3, portrait_sources)
{
    // Harris's Gallery entry is keyed t31 and draws type 47: it is tried first, not another body's stage
    const std::vector<int> e = game::pmPortraitEntries(47);
    CHECK(!e.empty());
    if (!e.empty()) CHECK_EQ(game::galleryEntries()[size_t(e[0])].type, 47);
}
