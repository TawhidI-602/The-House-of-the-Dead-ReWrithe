// HOTD2 add-on: a rig's rest pose taken from its motion. HOTD2's wing trees stand with both wings to one side until a
// motion turns them; a rig's bones that no HOTD1 motion moves are drawn at rest, so their rest has to be a real pose.
// Our own code.
#pragma once

#include "addon/hotd2/character_model.h"

namespace hotd::hotd2 {

// the nodes from `first` on (each after its parent; the nodes before have no turn at rest) stand at rest as in the
// first clip's first frame; every clip looks as it did
void restFromClip(CharacterModel& model, size_t first);

} // namespace hotd::hotd2
