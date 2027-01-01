// HOTD2 add-on: one HOTD2 model as a still GLB part (a piece hung on a rig's bone): in its own space, one material a
// picture and color, pictures inside. Port of the prototype's statics.py for one model. Our own code.
#pragma once

#include "addon/hotd2/formats.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>

namespace hotd::hotd2 {

// what a caller changes on one material's picture and corners (the recap's skies); true: blended, not cut out
using StaticPatch = std::function<bool(int texture, Image* picture, std::vector<float>& uv)>;
// `texture`: the picture a chunk names; `stem`: the pictures' and materials' name; `name`: the mesh's and node's
bool writeStaticGlb(const std::filesystem::path& path, const Model& model, const std::function<std::optional<Image>(int)>& texture,
                    const std::string& stem, const std::string& name, std::string& err, const StaticPatch& patch = {});

} // namespace hotd::hotd2
