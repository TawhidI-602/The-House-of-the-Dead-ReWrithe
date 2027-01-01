// HOTD2 add-on: a HOTD2 effect model as an added-light GLB: one material per picture and alpha, the light baked into
// the pictures (added light = picture x its alpha x the material's). Port of the prototype's magfx.py.
#pragma once

#include "addon/hotd2/formats.h"
#include "addon/hotd2/mesh.h"

#include <array>
#include <filesystem>

namespace hotd::hotd2 {

// `model` of pol file `pol`, z negated (HOTD2's space mirrors HOTD1's) then turned `turn` degrees about y
bool writeFxGlb(const std::filesystem::path& path, CartFiles& files, const std::string& pol, const Model& model,
                int turn, const std::array<float, 3>& light, double alpha, const std::string& name, std::string& err);

} // namespace hotd::hotd2
