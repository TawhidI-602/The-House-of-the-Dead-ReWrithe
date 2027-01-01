// Zombies with the HOTD2 pack: HOTD1 | HOTD2 | Mixed (mod.ini [mod] mix_looks = on; the pack page's Zombies row, saved
// as modset.<pack>.zombies=). A creature's look comes from its task's serial number: game state, the same on every PC
// online and in a replay, and no game random number is used, so gameplay is unchanged. A HOTD1-look body takes no rig,
// its part models are drawn from untouched copies and its voice is the game's own. Draw and sound only.
#pragma once

#include <cstdint>
#include <set>
#include <string>

namespace hotd {
struct StageData;
}

namespace hotd::game::zombielooks {

enum class Look { Hotd2, Hotd1, Mixed };
Look parseLook(const std::string& s);   // "HOTD1" / "Mixed" (any case); else Hotd2

struct Config {
    Look look = Look::Hotd2;
    std::set<int> types;          // the creature types the mixable mod's rigs replace, and wholeTypes
    std::set<int> wholeTypes;     // the types its [model] entries replace whole ([mod] whole_types =): no belly skin of HOTD1's
    std::set<uint32_t> models;    // the model IDs its [model] entries replace
    std::string packDir;          // the pack's folder: its sound files are left out for a HOTD1-look creature
};
void configure(Config c);
const Config& config();
inline bool activeLook(const Config& c) { return c.look != Look::Hotd2 && !c.types.empty(); }
bool active();

bool mixedIsHotd1(uint32_t serial);   // Mixed: about half of all serials
bool isHotd1(Look look, uint32_t serial);
// the skin the game itself stretches from the chest to the hips is left out: the creature's replaced parts close by themselves
bool hidesBelly(const Config& c, int type, uint32_t serial);

// the untouched copy of model `id` a HOTD1-look body draws
constexpr uint32_t kAliasBase = 0xE8000000;
constexpr uint32_t aliasKey(uint32_t id) { return kAliasBase | id; }
void addAliases(StageData& sd);   // before the upload
void addAliases(StageData& sd, const std::set<uint32_t>& models);   // (Config::models as they were: a worker's copy)

}   // namespace hotd::game::zombielooks
