// Survival's fix-ups for the story's dogs (kind 97, port/enemy_dogs.cpp) in an arena. The port's routines stay as the
// original's: only Survival calls these, on its own dogs.
#pragma once

#include "port/mem.h"

#include <cstdint>

namespace hotd::game {

// A running-in dog (the story's set-up 1) made while other dogs are alive: kind97 puts it in state 3, and set-up 1's frame
// (dog_set1_frame) then forces state 2 with the set-up's motion index 5, which in state 2 is MO_ddoggkyoro (looking
// around). No code moves it on: it stands for good, and as long as one dog is in state 2 no waiting dog attacks (the pack
// is never ready). The index is made 0 (running) before dog_set1_frame runs. True when it changed something
bool survivalDogRunIn(port::Mem& mem, uint32_t task);

}  // namespace hotd::game
