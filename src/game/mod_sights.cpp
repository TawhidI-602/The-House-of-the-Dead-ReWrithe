// h2front: a mod's own crosshairs (mod_sights.h)
#include "game/mod_sights.h"

#include "assets/mods.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>

namespace hotd::game {

SeatSight modSightDefault(const std::string& set)
{
    SeatSight s;
    s.style = kSightCustom;
    s.custom = set;
    return s;
}

std::vector<std::string> modSightDirs(const std::vector<ModPack>& active)
{
    std::vector<std::string> out;
    std::error_code ec;
    for (const ModPack& p : active)
        if (const std::filesystem::path d = std::filesystem::path(p.dir) / "crosshairs"; std::filesystem::is_directory(d, ec))
            out.push_back(d.string());
    return out;
}

bool modSightOf(const std::vector<ModPack>& active, std::string& mod, std::string& set)
{
    for (const ModPack& p : active) {
        if (p.crosshair.empty())
            continue;
        const std::vector<CustomSight> sets = findCustomSights({(std::filesystem::path(p.dir) / "crosshairs").string()});
        if (const CustomSight* s = findSight(sets, p.crosshair)) {
            mod = p.id, set = s->name;
            return true;
        }
    }
    mod.clear(), set.clear();
    return false;
}

void modSightsStore(ModSights& m, const SeatSight sights[4])
{
    for (int s = 0; s < 4; ++s) {
        if (m.mod.empty()) {
            m.base[s] = sights[s];
        } else if (sights[s] == modSightDefault(m.set)) {
            if (m.ownFor[s] == m.mod)
                m.ownFor[s].clear();   // (back on the mod's: no pick of their own)
        } else {
            m.ownFor[s] = m.mod, m.own[s] = sights[s];
        }
    }
}

void modSightsApply(ModSights& m, SeatSight sights[4], const std::string& mod, const std::string& set)
{
    modSightsStore(m, sights);
    m.mod = mod, m.set = set;
    for (int s = 0; s < 4; ++s)
        sights[s] = mod.empty() ? m.base[s] : m.ownFor[s] == mod ? m.own[s] : modSightDefault(set);
}

std::string modSightLine(const ModSights& m, int seat)
{
    const SeatSight& s = m.own[seat & 3];
    if (m.ownFor[seat & 3].empty())
        return {};
    return m.ownFor[seat & 3] + "|" + std::to_string(s.style) + "|" + s.custom + "|" + std::to_string(s.size) + "|" +
           std::to_string(s.thick) + "|" + std::to_string(s.colour);
}

bool parseModSight(ModSights& m, int seat, const std::string& value)
{
    std::vector<std::string> f(1);
    for (char ch : value)
        if (ch == '|') f.emplace_back();
        else f.back() += ch;
    if (f.size() != 6 || f[0].empty() || seat < 0 || seat > 3)
        return false;
    SeatSight s;
    s.style = sightStyleKept(std::clamp(std::atoi(f[1].c_str()), 0, kSightStyles - 1));
    s.custom = f[2];
    s.size = std::clamp(std::atoi(f[3].c_str()), 0, kSizeSteps - 1);
    s.thick = std::clamp(std::atoi(f[4].c_str()), 0, kThickSteps - 1);
    s.colour = std::clamp(std::atoi(f[5].c_str()), 0, kSightColours - 1);
    m.ownFor[seat] = f[0], m.own[seat] = s;
    return true;
}

} // namespace hotd::game
