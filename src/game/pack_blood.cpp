#include "game/pack_blood.h"

#include <cstdio>
#include <cstdlib>

namespace hotd::game::packblood {

std::string key(const std::string& packId, int part)
{
    return packId + (part == kCreature ? ".blood.creature" : ".blood.player");
}

Pick pickOf(const LaunchConfig& c, const ModPack& pack, int part)
{
    Pick p;
    const ModPack::BloodSet& s = pack.blood[part];
    if (!s.have) return p;
    p.on = true;
    const std::string k = key(pack.id, part);
    auto saved = [&](const char* tail) {
        const auto it = c.modSettings.find(k + tail);
        return it == c.modSettings.end() ? std::string() : it->second;
    };
    const std::string v = saved("");
    if (v.empty() && c.blood > 0 && c.blood <= 5) {   // the player had chosen a Blood Color before the pack had a say
        static const uint32_t kOwn[4] = {0x1E8A12, 0x1630B4, 0x7C129E, 0xB09A10};
        p.on = false, p.kept = true, p.choice = kCustom;
        p.rgb = c.blood == 5 ? uint32_t(c.bloodRgb) & 0xFFFFFFu : kOwn[c.blood - 1];
        return p;
    }
    p.choice = v == "default" ? kDefault : v == "optional" ? kOptional : v == "custom" ? kCustom : s.start;
    p.rgb = s.rgb[p.choice == kDefault ? 0 : 1];
    if (p.choice == kCustom) {
        const std::string col = saved(".color");
        if (!col.empty()) p.rgb = uint32_t(std::strtoul(col.c_str(), nullptr, 16)) & 0xFFFFFFu;
        p.rainbow = saved(".rainbow") == "On";
    }
    return p;
}

Pick pickAmong(const LaunchConfig& c, const std::vector<ModPack>& on, int part)
{
    for (const ModPack& m : on)
        if (m.type == "pack" && m.blood[part].have) return pickOf(c, m, part);
    return {};
}

std::string rainbowValue(const LaunchConfig& c, const std::string& packId, const std::string& key)
{
    const auto it = c.modSettings.find(packId + ".rainbow." + key);
    if (it != c.modSettings.end() && !it->second.empty()) return it->second;
    return key == "speed" ? "Normal" : key == "creature" ? "Rainbow Cycle" : "Off";   // (the mod's defaults; the rest starts Off)
}

Rainbow rainbowOf(const LaunchConfig& c, const std::string& packId)
{
    auto v = [&](const char* k) { return rainbowValue(c, packId, k); };
    const bool hud = v("hud") == "On", sights = v("sights") == "On";
    Rainbow r;
    r.blood = v("blood") != "Off";
    r.images = v("afterimages") == "On";
    r.on = r.blood || hud || sights;
    // (without the blood the creatures' wounds stay as they are too)
    r.values = {{"colours", v("blood")}, {"speed", v("speed")}, {"creature", r.blood ? v("creature") : "Off"},
                {"hud", hud && sights ? "Both" : hud ? "HUD" : sights ? "Crosshair" : "Off"}};
    return r;
}

void store(LaunchConfig& c, const std::string& packId, int part, const Pick& p)
{
    const std::string k = key(packId, part);
    c.modSettings[k] = p.choice == kDefault ? "default" : p.choice == kCustom ? "custom" : "optional";
    if (p.choice != kCustom) return;
    char col[8];
    std::snprintf(col, sizeof col, "%06X", unsigned(p.rgb & 0xFFFFFFu));
    c.modSettings[k + ".color"] = col;
    c.modSettings[k + ".rainbow"] = p.rainbow ? "On" : "Off";
}

Pick& creature()
{
    static Pick p;
    static thread_local Pick none;
    return BaseGameScope::on() ? none = {} : p;
}

Pick& player()
{
    static Pick p;
    static thread_local Pick none;
    return BaseGameScope::on() ? none = {} : p;
}

} // namespace hotd::game::packblood
