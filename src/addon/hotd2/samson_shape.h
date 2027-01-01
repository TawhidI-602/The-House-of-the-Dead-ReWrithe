// HOTD2 add-on: what samson-strength does to Strength's rig (samson_member.cpp). Our own code.
#pragma once

#include "addon/hotd2/character_model.h"

#include <string>

namespace hotd::hotd2 {

// the saw turned 30 degrees about the right wrist and 0.64 as large, the chest and what hangs on it 1.25 as large, the
// chest raised 2.6 and the head 1.5 more, and the eleven empty stump_<role> meshes. False: not Strength's skeleton (err).
bool shapeSamson(CharacterModel& model, std::string& err);

} // namespace hotd::hotd2
