#include "game/zombie_looks.h"

#include "assets/assets.h"
#include "assets/mods.h"

#include <cctype>
#include <cstdlib>

namespace hotd::game::zombielooks {

namespace {
Config gConfig;
}

Look parseLook(const std::string& s)
{
    std::string v;
    for (char c : s) v += char(std::tolower(uint8_t(c)));
    return v == "mixed" ? Look::Mixed : v == "hotd1" ? Look::Hotd1 : Look::Hotd2;
}

void configure(Config c) { gConfig = std::move(c); }
const Config& config()
{
    static const Config none;
    return BaseGameScope::on() ? none : gConfig;
}
bool active() { return !BaseGameScope::on() && activeLook(gConfig); }

bool mixedIsHotd1(uint32_t serial)
{
    uint32_t x = serial + 0x9E3779B9u;
    x = (x ^ (x >> 16)) * 0x85EBCA6Bu;
    x = (x ^ (x >> 13)) * 0xC2B2AE35u;
    x ^= x >> 16;
    static const bool mutant = std::getenv("HOTD_ZOMBIE_MIX_MUTANT") != nullptr;   // testing (the check's mutant)
    if (mutant) x = 0;
    return (x & 1) != 0;
}

bool isHotd1(Look look, uint32_t serial)
{
    return look == Look::Hotd1 || (look == Look::Mixed && mixedIsHotd1(serial));
}

bool hidesBelly(const Config& c, int type, uint32_t serial) { return c.wholeTypes.count(type) != 0 && !isHotd1(c.look, serial); }

void addAliases(StageData& sd) { addAliases(sd, gConfig.models); }

void addAliases(StageData& sd, const std::set<uint32_t>& models)   // (whatever the pick: it can change while a stage stays loaded)
{
    for (uint32_t id : models)
        if (auto m = sd.models.find(id); m != sd.models.end()) {
            Model copy = m->second;
            copy.key = aliasKey(id);
            sd.models[aliasKey(id)] = std::move(copy);
        }
}

}   // namespace hotd::game::zombielooks
