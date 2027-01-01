// Unlocks (user 2026-12-18): what the player has earned, kept in the settings folder's unlocks.ini ([unlocks]
// game_cleared = 1). game_cleared: any Chapter 4 finish (the ending over: Arcade or PC Mode, any difficulty, continues
// allowed); it unlocks the Character Maker's Creature group (and the zombieplay worker's characters: the same key).
// Test runs without their own settings folder never write it (LaunchConfig::readOnly)
#pragma once

#include <string>

namespace hotd::game::unlocks {

bool gameCleared(const std::string& prefDir);       // (read once, then kept)
void markGameCleared(const std::string& prefDir);   // writes it (once)
void setGameClearedForTest(bool on);                // (tests: HOTD_UNLOCK_ALL)

}   // namespace hotd::game::unlocks
