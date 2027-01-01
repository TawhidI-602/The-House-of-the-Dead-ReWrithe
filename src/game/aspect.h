// The launcher's Aspect (Video > Aspect) as plain numbers, so a unit test can hold them (proof 2026-12-17, #122).
// aspect: 0 Fill (the whole window), 1 4:3 (the arcade's 496 x 384), 2 16:10, 3 16:9 (#122: a real 16:9 picture, bars on
// an ultrawide). The screen is +-192 arcade units high; the game area's half width is 192 x (width / height).
#pragma once

#include <algorithm>

namespace hotd::game {

// the widest width / height the picture takes (0: no limit, Fill)
inline double aspectCap(int aspect)
{
    return aspect == 1 ? 496.0 / 384.0 : aspect == 2 ? 1.6 : aspect == 3 ? 16.0 / 9.0 : 0.0;
}

// the game area's half width in arcade units in a window of lw x lh
inline float gameHalfW(int aspect, int lw, int lh)
{
    const float win = float(lw) * 192.0f / float(std::max(lh, 1));
    const double cap = aspectCap(aspect);
    return aspect == 1 ? std::min(248.0f, win) : cap > 0.0 ? std::min(float(192.0 * cap), win) : win;
}

} // namespace hotd::game
