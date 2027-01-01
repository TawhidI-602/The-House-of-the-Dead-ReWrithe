// Syndy's high heels on the ground (syndyfeet, user 2026-12-27: "you notice how syndy's feet are broken in our game?"). In Survival and
// Horde Syndy (creature type 10, cut from the game) walks with Cyril's motions, made for a flat foot 0.63 long under the ankle; the
// high heel reaches 1.66 (x the type's scale 1.2), so a planted boot's toes went through the floor and the ground cut them off. The
// drawn body is lifted by what its lowest sole point is under the floor. Drawing only: the game's poses and hit spheres stay.
#pragma once

#include <cstdint>

namespace hotd::game {

// how far a foot (or toe) part's sole reaches under the floor, in world units; <= 0: it doesn't. m: the part's drawn matrix (columns,
// then the place; camera space); camera: the frame's view matrix, the same layout. Another model than Syndy's boots: a large negative
float heelUnder(uint32_t model, const float m[12], const float camera[12], float floor);
// the lift for that depth: all of it, up to kHeelLiftMax (a falling or lying body's feet are not a stance)
constexpr float kHeelLiftMax = 1.0f;
float heelLift(float under);
// .. and Gilmore's motions, made for his longer legs, leave her soles 0.8 to 1.4 over the floor: down by so much, at most (what is
// left is the step's own rise)
constexpr float kHeelDropMax = 1.1f;
float heelDrop(float over);

class Runtime;
void heelLiftFrame(Runtime& rt);   // a frame's end, once the camera is set

} // namespace hotd::game
