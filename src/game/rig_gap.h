// Testing (HOTD_RIG_GAP=<file>): the pieces of a wounded rig that hang in the air (user 2026-12-29: "floating textures and gore ...
// some of the hotd2 creatures in the add on are like this too"). Each frame, each body with a wound: every part's triangles
// shown now, how far they are from the rest of what is shown of the body; a line where that is more than kGap. Thrown
// pieces (a head in the air) are left out: they are meant to fly
#pragma once

#include "assets/rig.h"

#include <cstdint>
#include <string>
#include <vector>

namespace hotd::game {

constexpr float kRigGap = 0.6f;   // (a person is about 18 units tall)
// the parts further than `limit` from all else that is shown: role, how far
struct RigGap { int role; float gap; int triangles; };
std::vector<RigGap> rigGaps(const rig::RigModel& model, const rig::GamePose& pose, const std::vector<float>& pos, const std::vector<char>& shown, float limit);
void rigGapTrace(const std::string& name, uint64_t frame, uint32_t body, int type, int motion, const rig::RigModel& model, const rig::GamePose& pose,
                 const std::vector<float>& pos, const std::vector<char>& shown);

} // namespace hotd::game
