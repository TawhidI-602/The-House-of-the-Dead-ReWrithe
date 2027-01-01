// Syndy's own walk and stance among Gilmore's motions (syndy_arms.cpp; Runtime::pose_own puts them on her)
#pragma once

#include <cstdint>

namespace hotd::game {

class Runtime;
bool syndyBorrows(int motion);        // one of his
void syndyGripFrame(Runtime& rt);   // her mallet in the hand as he holds his, in his (draws only)
float syndyArmsClear(const Runtime& rt, uint32_t obj, float& toes);   // the check's measure (survival_check.cpp)

// waiting in front of the player: how straight her legs are, the more bent one (hip to ankle over thigh and shin; 1 straight); < 0: no
float syndyStands(const Runtime& rt, uint32_t obj);
// .. and how far she slides in a frame as she strikes her pose; < 0: not then
float syndySlides(const Runtime& rt, uint32_t obj);
// .. and how near an elbow or hand comes to her head as she stops and waits; < 0: not waiting
float syndyFaceClear(const Runtime& rt, uint32_t obj);
// .. and, ready to swing, how near a forearm or hand comes to a thigh; < 0: not then
float syndyThighClear(const Runtime& rt, uint32_t obj);

} // namespace hotd::game
