// charsel5 (user 2026-12-21: "two franchises and over 60 characters to painfully go through each"): Character Select's
// tabs. Every character the select offers belongs to one tab:
//   HOTD1   the game's own roster (the PC characters, the Extra Characters, the unlocked zombies) and the mod characters
//           whose mod.ini [character] says franchise = HOTD1
//   HOTD2   the mod characters whose [character] says franchise = HOTD2
//   Mods    the other mod characters (a rig mod's [character] without a franchise, a character mod's presets)
//   Custom  the player's own Character Maker characters
// The select (game/frontend_charsel.cpp) shows the tabs that have characters, each as a grid.
#pragma once

#include <functional>
#include <string>
#include <vector>

namespace hotd::game::charsel {

enum Tab : int { kTabHotd1 = 0, kTabHotd2 = 1, kTabMods = 2, kTabCustom = 3, kTabCount = 4 };

// the tab's name on the screen (English; the language files translate it)
const char* tabName(int tab);

// a list entry's tab: rigFranchise the rig character's franchise (assets/mods.h CharDef::franchise; -1: not a rig
// character), fromMod: the entry comes from a mod (a character mod's preset)
int tabOfEntry(int rigFranchise, bool fromMod);

// a Character Select number's tab (below port::Game::kPmCustomFirst: the roster, HOTD1; else the Character Maker list's
// entry: tabOfEntry of it)
int tabOf(int ch);

// order (the select's characters in their order) split by tab: out[tab] keeps the order
void split(const std::vector<int>& order, std::vector<int> out[kTabCount]);

// fe2 (user 2026-12-22: the HOTD2 characters by type, then chapter, in the HOTD1 tab's format): a mod character's type
// and chapter (game/charkind.h); false: ch is no mod [character] (the roster, a Character Maker character)
bool kindOf(int ch, int& kind, int& chapter);
int orderOf(int ch);   // h2front: its mod.ini order = (0: none)
// the HOTD2 tab's grid order: the characters with an order = first, by it (h2front); then by type (Players, Human NPCs, Creatures, Bosses), then chapter; ties keep the mods' order.
// (key: the order key of a character, charkind::orderKey; the HOTD1 tab is never reordered)
void orderByKind(std::vector<int>& l, const std::function<int(int)>& key);
void orderByKind(std::vector<int>& l);

} // namespace hotd::game::charsel

namespace hotd::game::charsel {
// a Character Maker list entry offered in Character Select: a mod's [character] (rigChar >= 0, creatures too) always
// (user 2026-12-20: a pack's characters are selectable as soon as it is On); a Character Maker character with a
// creature body only once unlocked (the game cleared, or HOTD_UNLOCK_ALL), as the built-in zombies
bool entryUsable(int rigChar, bool creature, bool unlocked);
} // namespace hotd::game::charsel

namespace hotd::game::charsel {
// launchqa (QA 12-22 #L2): the Classic select's seat boxes (each player's "P1 <name>"), in 640 x 480 units: as wide as
// the page lets them (at most 300, at least the 4-player 150), so a HOTD2 name ("P1 Thomas Rogan (HOTD2)") fits the
// menu font with 2 or 3 players instead of dropping to the small fitted font on the box's edge
int seatBoxWidth(int players);
} // namespace hotd::game::charsel
