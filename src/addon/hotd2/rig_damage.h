// HOTD2 add-on: HOTD2's wound and shot-off looks on a whole-body rig (docs/rigged_characters.md "Wounds and shot-off
// parts"): damage_ / damage2_ / damage3_ / damageshort_ / empty_<role> from HOTD2's damage stage table, and
// stump_<role>, the part's end at its joint, which stays on the body. The prototype's h2damage.py and rigdamage.py.
#pragma once

#include "addon/hotd2/character.h"

#include <string>

namespace hotd::hotd2 {

// adds the meshes to `model` (built from `body`, a 16-node humanoid; before redBlood). `wounds`: meshes added
bool addDamage(const CharacterBuilder& builder, const Body& body, CharacterModel& model, int& wounds, std::string& err);

} // namespace hotd::hotd2
