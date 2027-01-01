// HOTD2 add-on: a small TrueType writer for bitmap letters: each glyph a list of rectangles (font units). Our own code,
// after the OpenType specification.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace hotd::hotd2 {

struct TtfRect { int x0, y0, x1, y1; };

struct TtfGlyph {
    char32_t code = 0;            // 0: no character (the .notdef glyph, first)
    int advance = 0, bearing = 0;
    std::vector<TtfRect> rects;
};

struct TtfFont {
    std::string family, postScript, unique;   // ASCII; style "Regular"
    int unitsPerEm = 1024, ascent = 0, descent = 0;   // descent: below the baseline, positive
    std::vector<TtfGlyph> glyphs;
};

std::vector<uint8_t> writeTtf(const TtfFont& font);   // codes below 0x10000 only

} // namespace hotd::hotd2
