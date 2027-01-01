// The color a blood mark (game/blood_marks.h) has this frame: the renderer's Rainbow Blood colors (its vertex shader's
// hue: the game's 90-color table blended, or a plain hue), computed once per draw item on the CPU
#pragma once
#include <algorithm>
#include <cmath>

namespace hotd {

// markHue: DrawItem::markHue (0..1 one hue, 2 + offset cycling); mode: RenderOptions::rainbow (1 Each Splash, 2 Together);
// table: RenderOptions::rainbowTable, or null (plain hue). false: no color (no mark, or not a rainbow mode)
inline bool bloodMarkColor(float markHue, int mode, float phase, const float (*table)[3], float out[3])
{
    if (markHue < 0.0f || (mode != 1 && mode != 2)) return false;
    float h = markHue < 1.0f ? markHue : phase + (mode == 1 ? markHue - std::floor(markHue) : 0.0f);
    h -= std::floor(h);
    if (table) {
        const float s = h * 90.0f;
        const int i = int(s) % 90;
        const float f = s - std::floor(s);
        for (int c = 0; c < 3; ++c) out[c] = table[i][c] + (table[(i + 1) % 90][c] - table[i][c]) * f;
    } else {
        const float at[3] = {0.0f, 2.0f, 1.0f};
        for (int c = 0; c < 3; ++c) {
            float t = h + at[c] / 3.0f;
            t -= std::floor(t);
            out[c] = std::clamp(std::fabs(t * 6.0f - 3.0f) - 1.0f, 0.0f, 1.0f);
        }
    }
    return true;
}

}   // namespace hotd
