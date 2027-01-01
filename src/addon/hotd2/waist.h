// HOTD2 add-on: a plain band between a humanoid's chest and hips, for a body HOTD2 has no waist belt for: each ring an
// ellipse fitted to the chest's lowest / the hips' highest corners. Port of the prototype's waist.py. Our own code.
#pragma once

#include <array>
#include <vector>

namespace hotd::hotd2 {

using Point = std::array<double, 3>;
struct Band {
    std::vector<Point> pos, nrm;   // triangle corners
    std::vector<int> ring;         // 0 = top (the chest's), 1 = bottom (the hips')
};
// empty when the parts already touch
Band waistBand(const std::vector<Point>& chest, const std::vector<Point>& hips);

} // namespace hotd::hotd2
