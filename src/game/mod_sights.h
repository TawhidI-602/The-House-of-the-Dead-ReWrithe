// h2front (user 2026-12-22: "i need all crosshairs from hotd2 to work in hotd1 and be on by default when the mod pack is
// on"): a mod's own crosshairs. A mod's crosshairs\ folder (docs/modding/crosshairs.md) adds its sets to the Crosshair
// list while the mod is On; mod.ini [mod] crosshair = <set> makes one of them every player's crosshair for as long as the
// mod is On. The player's own crosshairs (launcher.ini crosshair= ...) stay as they are underneath and come back when the
// mod goes Off; a crosshair the player picks while the mod is On wins over the mod's from then on (modsight<n>=, kept per
// mod). LaunchConfig::sights is always what is drawn and shown in the menus.
#pragma once

#include "game/sights.h"

#include <string>
#include <vector>

namespace hotd { struct ModPack; }

namespace hotd::game {

struct ModSights {
    std::string mod, set;       // the On mod whose crosshair is the default now, and its set ("" none)
    SeatSight base[4];          // the player's own crosshairs (what crosshair= ... in launcher.ini hold), while mod is set
    std::string ownFor[4];      // the mod this player picked another crosshair under ("" none), and that pick
    SeatSight own[4];
};

// the mod's default crosshair for a player
SeatSight modSightDefault(const std::string& set);
// the On mods' (highest priority first) default: the first with a crosshair = line whose set exists; false: none
bool modSightOf(const std::vector<ModPack>& active, std::string& mod, std::string& set);
// the On mods' crosshairs folders (after the player's own ones: those win on equal names)
std::vector<std::string> modSightDirs(const std::vector<ModPack>& active);
// the players' crosshairs with that mod's default (mod "": none): the ones shown until now go back to where they belong
void modSightsApply(ModSights& m, SeatSight sights[4], const std::string& mod, const std::string& set);
// what launcher.ini keeps: the players' own crosshairs, and their picks under the mod (ownFor / own brought up to date)
void modSightsStore(ModSights& m, const SeatSight sights[4]);
// launcher.ini modsight<1-4>=<mod>|<style>|<set>|<size>|<thickness>|<colour>
std::string modSightLine(const ModSights& m, int seat);
bool parseModSight(ModSights& m, int seat, const std::string& value);

} // namespace hotd::game
