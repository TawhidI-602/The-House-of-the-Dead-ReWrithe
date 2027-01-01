// Syndy's legs in the two falls on her back (user 2026-12-29: "1 and 2 has her legs spasm"). The zombies' motions kick both
// legs up as the back hits the ground, half down, up again and down: on her long legs a spasm. Here they lift once, softly,
// and come down to where the motion leaves them. Angles only, before the pose is drawn
#pragma once

namespace hotd::game {

struct PagePose;
struct LegCalm { int motion, from, top, to; };   // the frames: her back about to land, the legs at their highest, at rest
const LegCalm* legCalm(int motion);              // null: the motion's legs as they are
// p's legs, t 0..1 of the way from `from` by a part of `top` to `rest`
void calmLegs(PagePose& p, const PagePose& from, const PagePose& top, const PagePose& rest, float t);
float legCalmAt(const LegCalm& c, int frame);    // t at a frame: off at the legs' own speed, to a soft stop

} // namespace hotd::game
