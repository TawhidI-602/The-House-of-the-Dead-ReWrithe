// hairstrands: the arcade's own picture of combed hair as a tile of brightness, for hair the game paints plain black
// (the Character Creator's hair color; the renderer lays it round the head).
#pragma once

#include <cstdint>
#include <vector>

namespace hotd {

// The rectangle x, y, w, h of a sheet of shades 0-15 (15: clear): each texel's brightness against the picture's middle,
// 128 = the middle. Empty when there is no combed hair: a clear texel, or stripes that do not run down the picture.
std::vector<uint8_t> hairStrands(const std::vector<uint8_t>& sheet, int width, int x, int y, int w, int h);

}   // namespace hotd
