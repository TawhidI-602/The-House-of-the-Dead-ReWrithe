// Mod rules (2026-12-20): what the mods' own manifests ask of the others, on top of the player's switches (the Mods page's
// order and On / Off, game/menu_pages.h modOrder):
// - packuses (docs/modding/packs.md "Using the game's own mods"): an On pack's pack.ini [uses] switches the game's own mods
//   (HOTD2 Effects, Big Head ...) and sets their settings while the pack is on; the player's own switches and settings come
//   back when the pack is off. Each such mod is a part of the pack (its page): switched off there ("<pack>/<mod>" in
//   modsoff=), the pack leaves that mod alone.
// - compat (docs/modding/mod-ini.md "Compatibility"): game = (an older game: the mod stays off), requires = (said, offered),
//   conflicts = (both On: the lower one is held off until the player allows both), load_after = (placed above those when
//   turned on: it wins where both change the same thing). A pack's own members never count against each other.
// Nothing here changes the online must-match check: it sees the mods that end up on, as before.
#pragma once

#include "assets/mods.h"
#include "game/launcher.h"

#include <string>
#include <utility>
#include <vector>

namespace hotd::game {

// the settings the game plays with: c, then each On pack's [uses] (the lowest pack first: the higher one wins)
LaunchConfig modsWithPackUses(const LaunchConfig& c, const std::vector<ModPack>& mods);
// --mod <pack>: as modsWithPackUses with that pack forced on (so its [uses] apply, over the player's own settings)
LaunchConfig modsWithForcedPack(const LaunchConfig& c, const std::vector<ModPack>& mods, const std::string& packId);
// the mods a pack's [uses] names (its parts), each once, in pack.ini's order
std::vector<std::string> packUsesMods(const ModPack& pack, const std::vector<ModPack>& mods);
// a [uses] part on inside its pack (default on; "<pack>/<mod>" in modsoff=: off), and switching it
bool packUsePartOn(const LaunchConfig& c, const ModPack& pack, const std::string& modId);
void packUsePartToggle(LaunchConfig& c, const ModPack& pack, const std::string& modId);

// a mod held off by the rules, and why (kept for the log and the Mods page)
struct ModHold {
    const ModPack* mod = nullptr;
    bool incompatible = false;   // game = newer than this game (ModPack::incompatible says why)
    std::string by;              // else: the higher On mod it conflicts with
};
// the mods in the Mods page's order with whether each is on as the game uses it: modOrder of modsWithPackUses, then the
// incompatible mods off and the lower of two conflicting On mods held off (unless allowed); a held pack's members off too
std::vector<std::pair<const ModPack*, bool>> modsInEffect(const LaunchConfig& c, const std::vector<ModPack>& mods,
                                                          std::vector<ModHold>* held = nullptr);
// both of a conflicting pair on (the player confirmed: launcher.ini modset.allow/<lower>/<higher>=on), or held again
bool modConflictAllowed(const LaunchConfig& c, const std::string& lower, const std::string& higher);
void modAllowConflict(LaunchConfig& c, const std::string& lower, const std::string& higher, bool allow);
// whether two mods conflict (either names the other, a pack or a member by id; never two of one pack)
bool modsConflict(const ModPack& a, const ModPack& b);

// what the Mods page says about one mod's rules
struct ModIssue {
    enum Kind { kIncompatible, kNeedsMissing, kNeedsOff, kHeld, kHolds, kAllowed };
    Kind kind;
    std::string other;   // the other mod's id (kNeeds*: the id as requires = names it)
};
std::vector<ModIssue> modIssues(const LaunchConfig& c, const std::vector<ModPack>& mods, const ModPack& p);
// the mods log's lines for one mod ("held off: conflicts with X", "needs X (off)")
std::vector<std::string> modRuleLines(const LaunchConfig& c, const std::vector<ModPack>& mods, const ModPack& p);

// load_after: the top-level list (modOrderTop) after the mod at k was turned on: moved above the highest On mod its
// load_after = names (a member counts as its pack), so it wins where both change the same thing; k: its new place
size_t modPlaceAfter(std::vector<std::pair<const ModPack*, bool>>& top, size_t k);
// requires: the needed mod (id as requires = names it) turned on (a pack's member: its pack and the member); false: not found
bool modTurnOn(LaunchConfig& c, const std::vector<ModPack>& mods, const std::string& id);

} // namespace hotd::game
