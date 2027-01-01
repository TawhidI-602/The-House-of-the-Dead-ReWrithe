// Disiprin's falls on the floor (user 2026-12-29: "its the shadow in motion when dispirn falls"). It dies by the zombies' five
// motions, made for shorter legs: as it sank to its knees the whole body hung in the air, its shadow on the floor away
// from it. While it falls its lowest part is let down to the floor (its arms aside); never up. Drawing only, after the
// game's own. (Debu, Neozom and Baba are as tall as the zombies: theirs fit. Syndy's: game/syndy_fall.h)
#pragma once

namespace hotd::game {

class Runtime;
void cutFallFrame(Runtime& rt);   // a frame's end, once the camera is set
// how far at most its lowest part was over the floor in its falls, as drawn (the check's), and in how many frames
struct CutFallSeen { float over = 0; int frames = 0; };
const CutFallSeen& cutFallSeen();

} // namespace hotd::game
