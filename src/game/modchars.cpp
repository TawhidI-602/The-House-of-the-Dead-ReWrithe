// rigchars: rig mods' playable characters (see modchars.h)
#include "game/modchars.h"

#include "assets/mod_audio.h"
#include "assets/mod_log.h"
#include "game/charmaker.h"
#include "game/packparts.h"
#include "port/game.h"

#include <filesystem>

namespace hotd::game::modchars {

namespace {
std::vector<Def>& defs()
{
    static std::vector<Def> d;
    return d;
}
} // namespace

const std::vector<Def>& list() { return defs(); }

namespace {
std::vector<std::string>& bossNames()
{
    static std::vector<std::string> n;
    return n;
}
} // namespace

int bossPlayer(int seat)
{
    if (seat < 0 || size_t(seat) >= bossNames().size() || bossNames()[size_t(seat)].empty()) return 0;
    const auto& l = charmaker::library().list;
    for (size_t i = 0; i < l.size(); ++i)
        if (l[i].rigChar >= 0 && l[i].preset.name == bossNames()[size_t(seat)]) return charmaker::kCharFirst + int(i);
    return 0;
}

void cryFiles(const ModPack::CharDef& c, std::string out[3])
{
    for (int k = 0; k < 3; ++k) out[k].clear();
    if (!c.hurt.empty()) {
        out[0] = c.hurt[0];
        out[1] = c.hurt[c.hurt.size() > 1 ? 1 : 0];
        out[2] = c.hurt[c.hurt.size() > 2 ? 2 : 0];
    }
    if (!c.death.empty()) out[2] = c.death;
    if (c.hurt.empty() && !c.death.empty()) out[0] = out[1] = c.death;   // (one file for every cry)
}

bool isMagician(const std::string& rigFile)
{
    const std::string s = std::filesystem::path(rigFile).stem().string();
    return s == "boss5" || s == "b6boss5" || s == "boss4_hod1";
}

bool hasCries(int i)
{
    if (i < 0 || i >= int(defs().size())) return false;
    return !defs()[size_t(i)].c.hurt.empty() || !defs()[size_t(i)].c.death.empty();
}

int voiceOf(int i)
{
    return i >= 0 && i < int(defs().size()) ? defs()[size_t(i)].c.voice : 0;
}

uint32_t fallCode(int i)
{
    return i >= 0 && i < int(defs().size()) && !defs()[size_t(i)].c.fall.empty() ? hurtCode(i) + 3u : 0u;
}

void load(const std::vector<ModPack>& active)
{
    std::vector<Def>& d = defs();
    for (size_t i = 0; i < d.size(); ++i)
        for (int k = 0; k < 4; ++k) registerModCode(hurtCode(int(i)) + uint32_t(k), "");
    d.clear();
    packparts::forget();
    bossNames().clear();
    for (const ModPack& p : active)
        if (!p.bossPlayers.empty()) {   // (the highest On pack's)
            bossNames() = p.bossPlayers;
            break;
        }
    for (const ModPack& p : active)
        for (const ModPack::CharDef& c : p.chars) {
            if (int(d.size()) >= kMaxChars) {
                modlog::warn("mods: %s: [character] %s: more than %d mod characters (left out)\n", p.id.c_str(), c.name.c_str(), kMaxChars);
                continue;
            }
            d.push_back({p.id, c});
        }
    charmaker::Library& l = charmaker::library();
    for (size_t i = 0; i < d.size(); ++i) {
        const ModPack::CharDef& c = d[i].c;
        std::string f[3];
        cryFiles(c, f);
        for (int k = 0; k < 3; ++k) registerModCode(hurtCode(int(i)) + uint32_t(k), f[k]);
        registerModCode(hurtCode(int(i)) + 3u, c.fall);
        if (l.list.size() >= size_t(charmaker::kMaxCharacters)) {
            modlog::warn("mods: %s: [character] %s: the character list is full (%d): not offered\n", d[i].mod.c_str(), c.name.c_str(), charmaker::kMaxCharacters);
            continue;
        }
        charmaker::Entry e;
        e.file = c.rig;
        e.mod = d[i].mod;
        e.readOnly = true;
        e.rigChar = int(i);
        // (the preset names the card and keeps its group: a human character a man's body, a creature a zombie's; it is
        // never drawn nor sent)
        e.preset.name = c.name;
        e.preset.body = c.group == "creature" ? 11 : 17;
        for (int& s : e.preset.part) s = e.preset.body;
        e.preset = charmaker::sanitized(e.preset);
        e.preset.name = c.name;
        l.list.push_back(e);
        modlog::note("mods: %s: character %s: rig %s, plays as %s, %zu hurt cr%s%s\n", d[i].mod.c_str(), c.name.c_str(), c.rig.c_str(),
                     c.base == 0 ? "the seat's own character" : ("PC character " + std::to_string(c.base)).c_str(), c.hurt.size(),
                     c.hurt.size() == 1 ? "y" : "ies", c.death.empty() ? "" : ", a death cry");
    }
    for (size_t k = 0; k < bossNames().size(); ++k)
        if (!bossNames()[k].empty() && bossPlayer(int(k)) == 0)
            modlog::warn("mods: pack.ini boss_players: %s: no such character among the On mods' (the game's own plays)\n", bossNames()[k].c_str());
}

} // namespace hotd::game::modchars

namespace hotd::game::modchars {
namespace {
std::set<int>& pickedSet()
{
    static std::set<int> s;
    return s;
}
} // namespace
void setPicked(const std::set<int>& p) { pickedSet() = p; }
bool picked(int i) { return pickedSet().count(i) != 0; }
} // namespace hotd::game::modchars

namespace hotd::game::modchars {

uint32_t netId(int i)
{
    const std::string n = packparts::nameOf(i);
    return n.empty() ? 0u : packparts::idOf(n);
}

int byNetId(uint32_t id)
{
    for (int i = 0; id != 0 && i < int(list().size()); ++i)
        if (netId(i) == id) return i;
    return -1;
}

int standInFor(const std::string& rigStem, const std::string& group)
{
    // HOTD2's characters and HOTD1's own they are closest to (by their keys, port/zombie_chars.h and port/game.h)
    static const char* const kTable[][2] = {
        {"logan", "rogan"}, {"logan_hod1", "rogan"}, {"hou", "g"}, {"hou_hod1", "g"}, {"player1", "rogan"}, {"player2", "g"},
        {"player3", "sophie"}, {"player4", "g2"}, {"curien", "curien"}, {"player_gold", "curien"}, {"zngold", "curien"},
        {"boss4_hod1", "magician"}, {"boss5", "magician"}, {"b6boss5", "magician"}, {"samson", "samson"},
        {"zsass", "drake"}, {"zstin", "rubin"}, {"zslman", "moody"}, {"znkage", "kageo"}, {"znkager", "kageo"},
        {"znkagex", "bourbon"}, {"znebi2", "ebitan"}, {"znebi3", "ebitan"}, {"znebi4", "ebitan"}, {"znchain", "samson"},
    };
    std::string s = rigStem;
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c + 32);
    std::string key;
    for (const auto& row : kTable)
        if (s == row[0]) key = row[1];
    if (key.empty())   // HOTD2's people: hito_fem / hito_gal... are women, hito_baba an old one; the rest by the group
        key = group == "creature" ? "sam" : s.rfind("hito_gal", 0) == 0 || s.rfind("hito_fem", 0) == 0 || s.rfind("hito_bab", 0) == 0 ? "w1" : "r1";
    using Gm = port::Game<port::A>;
    static const char* const kBase[Gm::kPmPcChars] = {"", "rogan", "g", "rogan2", "g2", "sophie", "researcher"};
    for (int c = 1; c < Gm::kPmCharEnd; ++c) {
        const Gm::PmExtra* x = Gm::pm_extra(c);
        if (c < Gm::kPmPcChars ? key == kBase[c] : x && key == x->key) return c;
    }
    return 1;
}

int standIn(int i)
{
    if (i < 0 || i >= int(list().size())) return 1;
    const ModPack::CharDef& c = list()[size_t(i)].c;
    return standInFor(std::filesystem::path(c.rig).stem().string(), c.group);
}

} // namespace hotd::game::modchars
