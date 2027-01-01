// HOTD2 add-on: one cloud of points laid onto another by a free fit: HOTD2's space mirrors HOTD1's, so each of the 24
// quarter turns of the mirror, scaled to the other's box; the closest wins. Port of the prototype's fitpart.fit. Our own
// code.
#pragma once

#include "addon/hotd2/part_fit.h"

#include <limits>
#include <vector>

namespace hotd::hotd2 {

// at most n of the points, evenly spread over the list
std::vector<V3> spread(const std::vector<V3>& v, size_t n);
// mean distance from each point to the other cloud's closest, both ways added. `bound`: once one way alone reaches it,
// stop and give a number >= bound (a fit that cannot win is left early)
double chamfer(const std::vector<V3>& a, const std::vector<V3>& b, double bound = std::numeric_limits<double>::max());
struct ShapeFit {
    M3 m;
    V3 t{0, 0, 0};
    double err = 0;
};
// dst ~ m src + t, the box's scales blended with one scale for all axes by `uniform` (1: one scale)
ShapeFit shapeFit(const std::vector<V3>& src, const std::vector<V3>& dst, double uniform);

} // namespace hotd::hotd2
