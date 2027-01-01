// A mod pack's two blood options (pack.ini [blood.creature] / [blood.player]; docs/modding/packs.md "Blood colors"):
// Creature Blood (sprays, wounds, pools) and Player Blood (the damage marks on the screen), independent, each the pack's
// default color, its optional color or the player's own (with Rainbow). This file says what is picked; view and HUD draw
// it. No pack with the section on: nothing is picked and the game's own Blood Color rules apply.
#pragma once

#include "assets/mods.h"
#include "game/launcher.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace hotd::game::packblood {

enum Part { kCreature = 0, kPlayer = 1 };
enum Choice { kDefault = 0, kOptional = 1, kCustom = 2 };

struct Pick {
    bool on = false;       // a pack decides this blood
    int choice = kOptional;
    uint32_t rgb = 0xFF0000;
    bool rainbow = false;  // (Custom only)
    bool kept = false;     // no pick yet and a Blood Color of the player's own: it stays (on = false; choice / rgb for the page)
};

// the setting's key in launcher.ini (modset.<key>=): "<pack>.blood.creature"; ".color" RRGGBB and ".rainbow" On beside it
std::string key(const std::string& packId, int part);
// what the pack says with the player's saved settings (on = false: the pack has no such section)
Pick pickOf(const LaunchConfig& c, const ModPack& pack, int part);
// the first pack with the section among the On mods (in priority order)
Pick pickAmong(const LaunchConfig& c, const std::vector<ModPack>& on, int part);
// saves a choice; `rgb` and `rainbow` are kept beside Custom
void store(LaunchConfig& c, const std::string& packId, int part, const Pick& p);

// the pack's own Rainbow (user 2026-12-28 "build in the rainbow mod into the hotd 2 pack", "we already did rainbow for the
// hotd1 stuff"): the Rainbow Blood mod itself, its settings kept with the pack (modset.<pack>.rainbow.<key>=): blood (the
// mod's "colours": Off / Each Splash / Together), creature, speed as the mod's; afterimages, hud, sights On / Off
std::string rainbowValue(const LaunchConfig& c, const std::string& packId, const std::string& key);   // (saved, else its default)
struct Rainbow {
    bool on = false, blood = false, images = false;    // any of it; the blood; the Magician's afterimages
    std::map<std::string, std::string> values;         // the mod's own settings (game/cosmods.h rainbowBloodConfigure)
};
Rainbow rainbowOf(const LaunchConfig& c, const std::string& packId);

// what the game draws with now (set when the mods are applied)
Pick& creature();
Pick& player();

} // namespace hotd::game::packblood
