// HOTD2 add-on: HOTD2 mirrors a picture on every second repeat (the PowerVR TSP word's flip bits); the engine's rigs only
// repeat, so the writers bake it in: the picture beside its mirror image and the UVs halved along that axis. Our own code.
#pragma once

#include "addon/hotd2/character_model.h"

#include <array>

namespace hotd::hotd2 {

// the axes a chunk's picture is mirrored along: its flip bits, but not on an axis it clamps
std::array<bool, 2> mirrorAxes(const Chunk& c);
// the model as its writers put it out: every mirrored material whose UVs leave [0, 1] along a mirrored axis gets the
// doubled picture and halved UVs; everything else is untouched
CharacterModel bakeMirrors(const CharacterModel& model);

} // namespace hotd::hotd2
