// Character Creator, a pack's bodies (user 12-23: "are hotd2 characters able to be customized the same way?"): one rig made
// from the head of one rigged file, the top (chest, arms) of a second and the bottom (hips, legs) of a third. The files must
// share a skeleton (sameSkeleton); nothing here knows any game's or pack's names. No mesh is made: the mixed rig is a list of
// the three files' own triangles, so the stage's meshes (assets/mods.cpp) draw it (Renderer::updateRigModel's `from`).
//
// The cut is by picture, not by part: a coat's lower half hangs on the hips and thighs over a whole pair of trousers. A
// triangle there with a picture the chest wears too goes with the top, the others with the bottom. The cloth between the
// chest and the hips (triangles with corners on both: a waist belt) is the top's; over another body's trousers its lower
// edge is laid into their waistband.
#pragma once

#include "assets/rig.h"

#include <cstdint>
#include <string>
#include <vector>

namespace hotd::rig {

enum MixSlot : int { kMixHead, kMixTop, kMixBottom, kMixSlots };

struct MixSource {
    const ImportModel* im = nullptr;   // the file (readRigFile)
    const RigModel* rig = nullptr;     // built from it (loadRig)
};
struct MixShape {
    float build = 1, head = 1;   // wider and deeper; the head about its joint
    bool neck = true;            // the head on another top: a sleeve of its own skin from its neck's edge down into the collar
    bool keepBelt = false;       // the top's waist belt is left as it is over another bottom
    bool magician = false;       // a Magician (HOTD2's, the recap's): his colors by area (Draw::part), not by head / top / bottom
    bool bareFeet = false;       // no shoes: the feet take the Bottom color with the legs
};
// a Magician's own areas: every color of his in the Creator. kAreaSkin: the face with the ears; kAreaFlesh: the bare muscle, and the
// pink between the scales of every other area
enum MagicianArea { kAreaNone, kAreaSkin, kAreaHorns, kAreaScales, kAreaFlesh, kAreaVeins, kAreaWorms, kAreas };
int magicianArea(const ImportMaterial& m, bool head);
// a HOTD2 woman's legs: pantyhose, not skin (they keep their own color)
bool pantyhose(const ImportMaterial& m);
struct MixedRig {
    RigModel model;                       // posed and skinned as any rig
    int meshes = 0;                       // the files used, each once
    int meshOf[kMixSlots] = {0, 0, 0};    // the slot's
    int slotOf[kMixSlots] = {0, 0, 0};    // a mesh's first slot
    std::vector<uint32_t> firstTri;       // per mesh: its first triangle in the model (one more: the end)
    std::vector<uint32_t> from;           // per corner of the model: that mesh's own corner (uv, picture, flags)
    struct Draw {                         // (triangles from the mesh's first: one slot's of one ImportMaterial::Creator)
        int mesh = 0, slot = 0, tag = 0;
        int part = 0;                     // MixShape::magician: which of his colors (MagicianArea)
        bool bare = false;                // its slot has no cloth at all (a bare chest): its own color goes on the skin there
        bool over = false;                // the top's cloth hanging over another body's trousers: drawn a little nearer (kOver)
        bool shoes = false;               // on the feet: never the Bottom color
        uint32_t first = 0, count = 0;
        // its pictures' own skin / other texels: the typical (median) brightness and that color (0xRRGGBB, -1 none)
        // ([2]: the texels of the top's on any part, alpha 251)
        float ref[3] = {0.5f, 0.5f, 0.5f};
        int own[3] = {-1, -1, -1};
        double area[3] = {0, 0, 0};       // how much of each there is
    };
    std::vector<Draw> draws;
    static constexpr float kOver = 1.5f;   // (units of the game's body, as HOTD1's jackets: DrawItem::push)
};

// the same bones (names, parents), the same way at rest, legs and torso of one length (5 %)
bool sameSkeleton(const RigModel& a, const RigModel& b);
// per triangle of a file: the slot it belongs to
std::vector<int8_t> mixSlots(const MixSource& s);
// false with err: not one skeleton, or too little left to draw
bool mixRigs(const MixSource src[kMixSlots], const MixShape& shape, const RigOptions& opt, MixedRig& out, std::string& err);
// a posed rig (poseRig's matrices) made taller about its feet, as they stand in this pose
void growPose(const RigModel& rig, float height, std::vector<float>& mats);

} // namespace hotd::rig
