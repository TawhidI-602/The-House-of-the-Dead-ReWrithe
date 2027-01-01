// HOTD2 add-on: one fitted part as a GLB with one material: its pictures and flat colors packed into one atlas (the
// engine gives every material of a custom model a picture key, and they are limited). Port of fitpart.write_glb.
#pragma once

#include "addon/hotd2/mesh.h"
#include "addon/hotd2/part_fit.h"

#include <filesystem>
#include <functional>
#include <vector>

namespace hotd::hotd2 {

// a second layer over the atlas: its picture and its own corners (xyz, xyz, uv), with a material of its own
struct PartOverlay {
    std::string name;      // the material's and picture's
    std::string extras;    // the material's "extras" object
    Image picture;
    std::vector<float> pos, nrm, uv;
};
struct PartExtra {
    bool additive = false;   // every material drawn added (HOTD2's glows)
    bool bakeAlpha = false;  // a blended picture that ignores its own alpha takes the material's (glass)
    bool cutOut = false;     // never BLEND: a picture with holes is cut out at half
    bool markBlood = false;  // the atlas is a blood mark (material extras; Rainbow Blood colors it)
    std::vector<int> bloodTextures;   // these pictures draw as blood shapes: greyed, in the creature's blood color
    // asked once with the atlas and its corners; false: no overlay
    std::function<bool(const Image& atlas, const std::vector<float>& pos, const std::vector<float>& nrm,
                       const std::vector<float>& uv, PartOverlay& out)> overlay;
};

// `tris` moved by (m, t); `files` / `pol`: where their pictures are; `name`: the mesh's and node's
bool writePartGlb(const std::filesystem::path& path, CartFiles& files, const std::string& pol,
                  const std::vector<PartTri>& tris, const M3& m, const V3& t, const std::string& name, std::string& err,
                  const PartExtra* extra = nullptr);
// the same with the pictures asked of the caller (the PC version's files)
bool writePartGlb(const std::filesystem::path& path, const std::function<std::optional<Image>(const std::string& pol, int)>& texture,
                  const std::string& pol, const std::vector<PartTri>& tris, const M3& m, const V3& t, const std::string& name,
                  std::string& err, const PartExtra* extra = nullptr);
// one zero-area triangle: hides a HOTD1 part HOTD2's body does not have
bool writeEmptyGlb(const std::filesystem::path& path, std::string& err);

} // namespace hotd::hotd2
