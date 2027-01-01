// HOTD2 add-on: one body as data between the builder (character.cpp), the pack's fix-up passes (rig_passes.cpp,
// look_passes.cpp, clip_passes.cpp) and the GLB writer (character_glb.cpp). Our own code.
#pragma once

#include "addon/hotd2/formats.h"

#include <array>
#include <string>
#include <vector>

namespace hotd::hotd2 {

using D3 = std::array<double, 3>;

struct Triangle {
    std::array<D3, 3> p, n;
    float uv[3][2];
    int joint[3];
    // a corner shared by two joints (rig_passes.cpp): the second one, and the first one's share (the second: 1 - it)
    int joint2[3] = {0, 0, 0};
    float weight[3] = {1.f, 1.f, 1.f};
};
using Groups = std::vector<std::vector<Triangle>>;   // by material number

struct CharNode {
    std::string name;
    D3 translation{0, 0, 0};
    std::array<double, 4> rotation{0, 0, 0, 1};   // the rest turn x y z w (rebind.cpp; else none)
    std::string extras;   // the JSON of its "extras", without braces
    int parent = -1;
    std::vector<int> children;
};

struct CharMaterial {
    std::string name;
    std::string factor;   // ,"baseColorFactor":[..] or empty
    std::string extras;   // the rest of the material's JSON, from ,"extras" on
    int image = -1;       // in CharacterModel::images
    std::array<bool, 2> mirror{false, false};   // the axes HOTD2 mirrors the picture on (uv_mirror.h)
};

struct CharImage {
    std::string name;
    Image picture;
};

struct ClipChannel {
    int node = 0;
    bool rotation = true;   // else a translation
    std::vector<float> values;
};

struct CharClip {
    std::string name, family;
    int place = 0, id = -1, ticks = 0, frames = 0;
    std::string label;   // "", "still", "death", "lying", "getup" (clip_passes.cpp)
    std::vector<ClipChannel> channels;
};

// a mesh of its own beside the body (rig_damage.cpp): node `node`, mesh name `mesh`, skinned as the body
struct ExtraMesh {
    std::string node, mesh;
    Groups groups;
};

struct CharacterModel {
    std::string body;
    std::vector<CharNode> nodes;   // the skeleton, node 0 the root
    std::vector<D3> world;         // the rest places (the inverse bind matrices')
    std::vector<std::array<float, 16>> bind;   // inverse bind matrices with turns (rebind.cpp); empty: from `world` alone
    std::vector<CharImage> images;
    std::vector<CharMaterial> materials;
    Groups parts, belt, gun;       // meshes: the body, HOTD2's belts, the held gun (look_passes.cpp)
    std::vector<Triangle> band;    // the plain waist band (rig_passes.cpp replaces it)
    int bandMaterial = -1;         // the last material, when there is a band
    std::vector<ExtraMesh> extra;  // HOTD2's wound, torn-off and stump meshes
    std::vector<CharClip> clips;
};

bool writeCharacterGlb(const CharacterModel& model, const std::string& path, std::string& err);

} // namespace hotd::hotd2
