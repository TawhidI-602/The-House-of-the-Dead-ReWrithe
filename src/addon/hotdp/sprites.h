// HOTD1 prototype add-on: the prototype's 2D sprites from its program and data regions, in the colors the game draws the
// arcade's 2D layer in at the default Black Level (render/gamma.h); pen 0 is transparent. Our own code.
#pragma once

#include "addon/hotdp/source.h"

#include <cstdint>
#include <vector>

namespace hotd::hotdp {

// the program's sprite table: 12 bytes a sprite {tiles, palettes, layout}
inline constexpr uint32_t kSpriteTable = 0x7EFC0;
inline constexpr uint32_t kSpriteCount = 341;

struct Picture {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;   // top row first
};

// false: no such sprite, or a broken entry
bool decodeSprite(const Regions& r, uint32_t id, Picture& out, uint32_t table = kSpriteTable, uint32_t count = kSpriteCount);

} // namespace hotd::hotdp
