// Character Select with a gamepad for every player (testing, hidden window): HOTD_CHARSEL_PADS_TEST=<players>. SDL's
// virtual pads pick a character each, in any order, and player 1's pad starts the game: no mouse, no keyboard.
#pragma once

#include "game/frontend.h"
#include "game/launcher.h"
#include "game/pads.h"

namespace hotd::game {

// one frame of the menu's loop with the main menu (or Character Select) up; false: the test is over
bool charselPadsTest(Frontend& fe, Pads& pads, LaunchConfig& cfg, int players);

} // namespace hotd::game
