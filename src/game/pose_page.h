// Poses made here for a cut creature in place of the game's record (Runtime::pose_own, once a body_draw): a page of the
// memory outside the original map, so a rollback keeps it, with one entry a body: its last pose and the one its present move
// began from. The game's own pose pointers come back after the draw (Runtime::pose_own_done), so its own blends go on in its
// own motions; the blend from one move to the next is made here.
#pragma once

#include <cstdint>

namespace hotd::game {

class Runtime;

constexpr int kPoseJoints = 19;   // (the most a cut creature has: MrG)
struct PagePose {
    float root[3] = {};
    uint16_t a[kPoseJoints * 3] = {};
};
PagePose readPose(const Runtime& rt, uint32_t at, int joints);
PagePose betweenPoses(const PagePose& p, const PagePose& q, float t);

void posePageClear(Runtime& rt);        // mapped and emptied: a game's start
bool posePageMapped(const Runtime& rt);
struct PoseEntry { uint32_t at = 0; int age = 0; uint32_t before = 0; };   // age: frames in this move (from 0; a body just made: past the blend); before: the move before it
PoseEntry poseEntry(Runtime& rt, uint32_t obj, uint32_t move);
PoseEntry poseSeen(const Runtime& rt, uint32_t obj);   // as it was last drawn (at 0: none)
// the pose blended from the move before over kPoseBlend frames (the place in x and z is p's), kept, and drawn this once
constexpr int kPoseBlend = 8;
void drawPose(Runtime& rt, uint32_t obj, const PoseEntry& e, PagePose p);

} // namespace hotd::game
