// HOTD2 add-on: a cloth and its lining on the very same place, back to back (HOTD2 culls each from behind; the game
// draws a pack's triangles from both sides, so they fight). Each goes a little out along its own front. Port of
// convert.py lining_shifts. Our own code.
#pragma once

#include "addon/hotd2/formats.h"

#include <array>
#include <map>

namespace hotd::hotd2 {

// {triangle number (all strips of all chunks in order): 3 corner offsets}
std::map<int, std::array<std::array<double, 3>, 3>> liningShifts(const Model& m);

} // namespace hotd::hotd2
