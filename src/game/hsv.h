// hue / saturation / brightness (each 0..1) and 0xRRGGBB: the Character Creator's color picker (its bars and their pictures)
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace hotd::game {

inline uint32_t hsvToRgb(float h, float s, float v)
{
    const float x = (h - std::floor(h)) * 6.0f;
    auto channel = [&](float k) {
        k = std::clamp(k, 0.0f, 1.0f);
        return uint32_t(std::lround(255.0f * std::clamp(v, 0.0f, 1.0f) * (1.0f - s + s * k)));
    };
    return channel(std::fabs(x - 3.0f) - 1.0f) << 16 | channel(2.0f - std::fabs(x - 2.0f)) << 8 | channel(2.0f - std::fabs(x - 4.0f));
}

// a grey keeps the hue given in `hsv`, black its saturation too (the bars stay where the player left them)
inline void rgbToHsv(uint32_t rgb, float hsv[3])
{
    const float r = float(rgb >> 16 & 255) / 255.0f, g = float(rgb >> 8 & 255) / 255.0f, b = float(rgb & 255) / 255.0f;
    const float mx = std::max({r, g, b}), mn = std::min({r, g, b}), d = mx - mn;
    hsv[2] = mx;
    if (mx > 0) hsv[1] = d / mx;
    if (d <= 0) return;
    const float h = mx == r ? (g - b) / d : mx == g ? (b - r) / d + 2.0f : (r - g) / d + 4.0f;
    hsv[0] = h / 6.0f - std::floor(h / 6.0f);
}

}   // namespace hotd::game
