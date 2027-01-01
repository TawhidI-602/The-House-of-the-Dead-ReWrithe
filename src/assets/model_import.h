// Model packs (docs/modding.md "Model packs", 2026-11-09): the meshes a mod puts in for a game model. Our own minimal
// readers (no third-party library): Wavefront OBJ (+ MTL) and glTF 2.0 (.gltf with its .bin / data: URIs, or .glb).
// Both give the same triangle soup: positions as they are in the file (the model's own space, as hotd --export-models
// writes it: x right, y up, z forward), texture v running up (OBJ's way; glTF's v is turned over on reading), one
// material per triangle. Visual only: nothing here touches game state.
#pragma once

#include "assets/mods.h"

#include <memory>
#include <string>
#include <vector>

namespace hotd {

enum ImportAlpha { kAlphaOpaque = 0, kAlphaMask = 1, kAlphaBlend = 2 };
struct ImportMaterial {
    std::string name;      // OBJ newmtl / glTF material name (the export's tex_<texture ID>-c<entry> / page_p<page>: the original texture)
    std::string picture;   // a PNG file inside the mod's folder (OBJ map_Kd, glTF image uri), absolute
    std::shared_ptr<const ReplImage> image;   // glTF: a picture embedded in the file (bufferView / data: URI), decoded
    float kd[3] = {1, 1, 1};                  // OBJ Kd / glTF baseColorFactor
    // srclook (2026-12-20): glTF alphaMode (kAlphaOpaque / kAlphaMask / kAlphaBlend; -1 none given: an OBJ) and alphaCutoff.
    // A picture's texels under the cutoff are left out (MASK; OPAQUE and none as before: 0.5); BLEND also draws its soft
    // texels blended (assets/mods.h kSoftAlpha)
    int alphaMode = -1;
    float alphaCutoff = 0.5f;
    bool additive = false;   // rigfix: drawn added onto what is behind (material extras "blend" / "hotd2_blend" = "add")
    // fxanim (BLOOD_POOL spec): material extras "blood" = "shape": its picture is a blood shape, drawn as the blood colour the
    // player chose (Blood Color, Custom, Rainbow Blood) times the picture's brightness, alpha from the picture
    bool bloodShape = false;
    // h2look (user 12-22: the damaged models' blood in the Blood Color): extras "blood" = "wound": a picture with painted
    // blood (HOTD2's wound and stump pieces): its blood-red texels drawn in the blood colour the player chose, the rest as painted
    bool bloodWound = false;
    // creator (game/packparts.h; docs/charmaker.md): extras "creator" = "cloth" / "skin" / "keep" / "texels": what the Character Creator's
    // colors do to it: its part's color (the head's: hair), the skin's, none, or by texel: alpha 255 its part's, 254 the skin's, 253 painted
    // blood (the character's Blood), 252 none, 251 the Top color whatever part it is on (a jacket's
    // lower half on the hips' picture)
    enum Creator : int8_t { kCloth, kSkin, kKeep, kTexels };
    int8_t creator = kKeep;
    bool bloodMark = false;   // glTF extras blood = "mark": its blood-red texels are a blood mark (game/blood_marks.h)
};
// rigswap (2026-12-19, docs/rigged_characters.md): a glTF skin, read only when asked (readGltf's `skin`). Joints are
// the nodes of the file's skins (all of them, merged by node); positions in the file's own space (no conversion)
struct ImportSkin {
    struct Joint {
        std::string name;
        int node = -1;            // the glTF node
        int parent = -1;          // the nearest ancestor node that is a joint (index in joints), -1 none
        float rest[16];           // its rest (bind) world matrix, column-major: inverse(inverseBindMatrix), else the node's
        float local[16];          // its node's own rest transform (matrix or TRS), column-major
    };
    std::vector<Joint> joints;
    // per triangle corner (ImportModel::tris order, 3 a triangle): 4 joints and their weights (summing to 1). An
    // unskinned mesh under a joint node follows that joint (weight 1)
    struct Corner { uint16_t j[4]; float w[4]; };
    std::vector<Corner> corners;
    // rigfix (wounds): per triangle, the name of the glTF node whose mesh it came from (a rig's damage / stump variants
    // are named mesh nodes: docs/rigged_characters.md)
    std::vector<std::string> triNode;
    // fxanim: per triangle 0 (always drawn), or a loop attachment's (attach_frames.<bone>): count << 16 | its frame
    std::vector<uint32_t> triLoop;
    // the file's animations (step 2, custom animations): per clip, per joint channel, keyed rotation / translation
    struct Channel {
        int joint = -1;
        int path = 0;             // 0 rotation (x, y, z, w), 1 translation, 2 scale
        bool step = false;        // interpolation STEP (else LINEAR; CUBICSPLINE read as LINEAR on its values)
        std::vector<float> times, values;
    };
    struct Clip { std::string name; float length = 0; std::vector<Channel> channels; };
    std::vector<Clip> clips;
};

struct ImportModel {
    // n: the corners' normals as the file has them (glTF NORMAL, transformed with the node; modelfit: smooth shading),
    // valid when hasN (else the loader makes the face's own)
    struct Tri { float p[3][3]; float t[3][2]; int mat; float n[3][3]; bool hasN; };
    std::vector<Tri> tris;
    std::vector<ImportMaterial> mats;
    std::shared_ptr<ImportSkin> skin;   // rigswap: readGltf with skin = true and the file has a skin (else null)
};

// limits a mod's file must stay within (a broken or hostile file fails cleanly instead of eating memory)
constexpr size_t kImportMaxFileBytes = 64u << 20;
constexpr size_t kImportMaxTriangles = 1u << 20;

// a file a mod names stays inside the mod's folder: a relative path without "..", no drive or root ("" = refused)
std::string importInsideDir(const std::string& dir, const std::string& name);
// a file name as a mod writes it, for this system: "models\\q.obj" (how Windows writes it) is found on Linux / macOS too
std::string importName(std::string name);

// glTF 2.0: the default scene's (else every root node's) meshes, each node's transform applied (matrix or TRS), as
// triangles (modes 4 / 5 / 6), with the corners' NORMAL when a primitive has it (Tri::hasN; turned with the node's
// matrix by its inverse transpose). Skins and morph targets are ignored: a skinned mesh comes in its bind pose. Pictures:
// PNG only (a JPEG one: the material's colour). False with err set for anything malformed
// rigswap: skin = true: a skinned file's skin too (ImportModel::skin, its joints, the corners' weights and the
// animations), and no "drawn in its bind pose" message
bool readGltf(const std::string& path, ImportModel& out, std::string& err, bool skin = false);

// the 3 x 3 rotation of mod.ini rotation = <x>, <y>, <z> (degrees: about x, then y, then z; row-major, applied as m * v)
void importRotation(const float deg[3], float m[9]);

} // namespace hotd
