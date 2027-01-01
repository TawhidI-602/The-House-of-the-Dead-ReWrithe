// v150fix (B1, user 2026-12-21: "switching modes the gun icon still stays"): what one game must not leave to the next.
// The window keeps one Hud for the whole session while each game gets a new Runtime (Host::load), and a game that ends
// in the attract keeps its Runtime; so at every game start and exit Survival's / Horde's weapons end (Weapons::end had
// no caller) and the HUD's per-game state (the 3D weapon icons) is cleared.
#pragma once

#include "game/hud.h"
#include "game/runtime.h"

namespace hotd::game {

inline void gameBoundary(Runtime* rt, Hud& hud)
{
    if (rt)
        rt->weapons.end(*rt);
    hud.newGame();
}

} // namespace hotd::game
