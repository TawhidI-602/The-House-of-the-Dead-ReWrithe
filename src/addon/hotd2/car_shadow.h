// HOTD2 add-on: the car's shadow as HOTD1 makes its own (kkruma_kage): one flat black outline under it, here of HOTD2's car
#pragma once

#include "addon/hotd2/part_fit.h"
#include "addon/hotd2/part_tris.h"

#include <filesystem>
#include <string>
#include <vector>

namespace hotd::hotd2 {

// `car`: its triangles, moved by (m, t) into HOTD1's car's space; `height`: of HOTD1's own shadow there
bool writeCarShadow(const std::filesystem::path& path, const std::vector<PartTri>& car, const M3& m, const V3& t, double height, std::string& err);

} // namespace hotd::hotd2
