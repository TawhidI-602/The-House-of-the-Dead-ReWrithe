// HOTD2 add-on: a HOTD2 model as picture parts in HOTD1's model space, written as a plain (unskinned) GLB: what the small
// members around the fight are made of. The prototype's aroundlib.py (parts, atlas, write).
#pragma once

#include "addon/hotd2/mesh.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace hotd::hotd2 {

struct Part {
    std::vector<float> pos, nrm, uv;   // 3, 3, 2 per corner
    std::optional<Image> img;          // none: `tint` is the colour
    BlendMode mode;
    std::array<double, 3> tint{1, 1, 1};
    size_t corners() const { return pos.size() / 3; }
};
// HOTD2's space to HOTD1's, for points and (direction only) normals; a mirroring one turns the winding
using Xform = std::function<std::array<double, 3>(const std::array<double, 3>&, bool normal)>;

// model `index` of the cartridge's pol file `file`; nullopt: it cannot be read
std::optional<Model> cartModel(CartFiles& files, const std::string& file, int index);
// one part per chunk; a mirrored-repeat picture is baked mirrored. false (err): a model or a picture cannot be read
bool cartParts(CartFiles& files, const std::string& file, int index, const Xform& xform, std::vector<Part>& out, std::string& err);
void bounds(const std::vector<Part>& parts, double lo[3], double hi[3]);
// one GLB; several parts are put on one picture (the game keeps one picture a material). blend: alpha-blended materials
bool writeParts(const std::filesystem::path& path, const std::vector<Part>& parts, bool blend, std::string& err);

} // namespace hotd::hotd2
