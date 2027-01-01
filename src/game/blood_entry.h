// The custom Blood Color as the arcade's palette entry 1023 (RGB555, red in the low bits: the bursts, the drips, the gore, and
// the hue of the wounds). Each channel of an entry is also the number of a light row (0-31) it is drawn through; the odd ones
// are the textures' own color rows, swapped by area and creature (color_row_set) and recolored for the wounds (view.cpp
// tintBloodRows): a channel on one of those took that row's colors, and green blood came out orange. The even ones are plain
// light, as is 31, the arcade's red. A preset color (charmaker::bloodPreset) drawn this way is the arcade's own word (0xAB110)
#pragma once

#include <cstdint>

namespace hotd::game {

inline uint16_t customBloodEntry(int rgb)
{
    if (rgb == 0x1E8A12) return 0xB340;
    if (rgb == 0x1630B4) return 0xFC12;
    if (rgb == 0x7C129E) return 0xE01C;
    const auto row = [](int v) { return unsigned(v == 31 ? 31 : v & 0x1E); };
    return uint16_t(0x8000u | row((rgb & 0xFF) >> 3) << 10 | row((rgb >> 8 & 0xFF) >> 3) << 5 | row((rgb >> 16 & 0xFF) >> 3));
}

} // namespace hotd::game
