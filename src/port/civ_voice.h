// civvoices: what a civilian's sound is for, told by the call that plays it (the hostages' and researchers' routines).
// The game's cue stays the game's; only Runtime::civ_cue may play a mod's own file for it (game/civ_voice.cpp).
#pragma once

namespace hotd::civ {

enum Role { kHelp = 0, kDeath = 1, kThanks = 2, kGift = 3 };   // kGift: thanks while handing over an item

} // namespace hotd::civ
