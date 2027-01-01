// Syndy's falls fitted to her (user 2026-12-28: "i would like them all to be added but they need polishing since shes a unique
// model"). She falls by the zombies' five motions, made for bodies of another build and empty hands: her long legs left her
// over the floor or in it, and her hammer stood up in the air or went through her. As she falls her lowest point is kept on the
// floor, and the hand with the hammer turns until it lies on the ground, away from her. Drawing only, after the game's own.
#pragma once

namespace hotd::game {

class Runtime;
void syndyFallFrame(Runtime& rt);   // a frame's end, once the camera is set (beside heelLiftFrame)
// the check's measure (survival_check.cpp), since the start, as she is drawn: how far off its place on the floor her trunk was
// while she lay, how deep any part of her was under that, how often at most a foot went up in one fall on her back,
// how far at most a foot went up or down from one frame to the next
struct SyndyFallSeen { float over = 0, in = 0; int frames = 0, kicks = 0; float jump = 0; };
const SyndyFallSeen& syndyFallSeen();

} // namespace hotd::game
