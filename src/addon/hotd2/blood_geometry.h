// HOTD2 add-on: what the three effect members (gun flash, blood spray, blood pool) share: a cartridge model's corners as
// the prototype's poolpack.corners() gives them, and their one-picture-a-material GLB.
#pragma once

#include "addon/hotd2/mesh.h"

#include <filesystem>
#include <string>
#include <vector>

namespace hotd::hotd2 {

struct Surface {
    std::string material;              // the material's and picture's name
    std::vector<float> pos, nrm, uv;   // 3, 3, 2 per corner
    Image img;
    bool blend = true;
    std::string extras;                // the material's extras (JSON members), none when empty
};
// every triangle's corners, z mirrored (the winding turned), UVs as stored less a turn (v = -v)
void corners(const Model& m, double scale, Surface& out);
// clamp: the pictures do not repeat
bool writeSurfaces(const std::filesystem::path& path, const std::string& node, const std::vector<Surface>& surfaces, bool clamp,
                   std::string& err);

} // namespace hotd::hotd2
