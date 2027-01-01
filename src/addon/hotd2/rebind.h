// HOTD2 add-on: the recap's bodies keep HOTD1's node layout, whose rest with no turns lays every part along its own
// axis. This re-binds one to the most upright frame of its own clips (the mesh posed to it, the nodes' rest turns and
// the bind matrices with it; the clips set absolute turns and stay). Port of the prototype's rebind.py / neckpivot.py.
#pragma once

#include "addon/hotd2/character_model.h"

#include <array>
#include <string>
#include <vector>

namespace hotd::hotd2 {

// the nodes the standing pose is judged by
struct Standing {
    int hips, chest, head;
    std::array<std::array<int, 3>, 2> legs;            // thigh, shin, foot
    std::vector<std::array<int, 2>> arms;              // upper arm, hand
};
bool rebindStanding(CharacterModel& model, const Standing& nodes, std::string& err);
// the joint of node `node` moved by `dy` (world units), mesh and other joints where they were
void moveJoint(CharacterModel& model, int node, double dy);
// the recap bodies that lie in their rest (logan_hod1, hou_hod1, curien, samson) stood up, with the prototype's nodes for
// each; the two players' head joint moved down to the neck (their head has a neck stub). Others are left.
bool standRecapBody(CharacterModel& model, std::string& err);

} // namespace hotd::hotd2
