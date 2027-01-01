// The room box in a Survival arena. The story's events set the box (room_x0 .. room_z1) for a room's walls; an arena's
// frozen event has none of its own, so what is left there is zero or another room's. A monkey shot in the air bounces off
// it (kind70_fall_wall -> room_bounds_bounce) and was thrown hundreds of units away, to walk back for up to a minute. The
// port's routines stay as the original's: Survival opens the box, in every round (the cut Lubin falls by the same code).
#pragma once

#include "port/mem.h"

namespace hotd::game {

// no walls: the room box far outside every arena
void survivalOpenRoom(port::Mem& mem);

}  // namespace hotd::game
