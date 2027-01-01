// Survival Mode: every creature that walks at the player as a humanoid (docs/survival.md "Walkers"): the normal rounds'
// types, how often each is drawn and which come as a group
#pragma once
#include <vector>

namespace hotd::game {

// weakest first: the early rounds draw from the front
const std::vector<int>& survivalWalkers();
// how often a type is drawn among the walkers. heavy: an arena's tilt to the tougher ones (0: all alike; 1, 2 ..: by
// their hit points to that power; -1, -2: to the lighter ones the same way); one: the weight of each one-hit type, of
// 100 for a type at tilt 0 (SurvivalArena::heavy / oneHitWeight, set by the balance runs)
int survivalWalkerWeight(int type, int heavy, int one);
// a type that dies of one hit (kind000_enemy_spawn: 41-43 and 46) comes as a group of this many; others 1
int survivalGroup(int type);
// Harris (47 / 71 / 77, his own special round): the story's iron-ball swinger (kind 32 kit 4), never a plain walker
bool survivalSwinger(int type);

} // namespace hotd::game
