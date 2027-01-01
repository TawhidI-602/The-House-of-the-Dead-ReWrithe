// Made-up data for the prototype add-on's unit tests.
#pragma once

#include "addon/hotdp/sprites.h"

#include <algorithm>

namespace hotdp_test {

using namespace hotd::hotdp;
using Bytes = std::vector<uint8_t>;

inline void put16(Bytes& m, size_t at, uint32_t v) { m[at] = uint8_t(v), m[at + 1] = uint8_t(v >> 8); }
inline void put32(Bytes& m, size_t at, uint32_t v) { put16(m, at, v & 0xFFFF), put16(m, at + 2, v >> 16); }

// a made-up program: `count` entries of one 2 x 1 cell sprite: its first cell every pen 1, its second a cell that does
// not exist. Pen 1 is white. The tiles are in the data region
inline Regions fakeProgram(uint32_t count)
{
    Regions r;
    r.maincpu.assign(0x4000, 0);
    r.main_data.assign(0x100, 0);
    for (uint32_t i = 0; i < count; ++i) {
        put32(r.maincpu, 0x100 + i * 12, 0x2000010);
        put32(r.maincpu, 0x100 + i * 12 + 4, 0x3000);
        put32(r.maincpu, 0x100 + i * 12 + 8, 0x3100);
    }
    put32(r.main_data, 0x10, 1);
    std::fill_n(r.main_data.begin() + 0x14, 32, uint8_t(0x11));
    put16(r.maincpu, 0x3000 + 2, 0x7FFF);
    put16(r.maincpu, 0x3100, 2), put16(r.maincpu, 0x3102, 1);
    put16(r.maincpu, 0x3104, 0), put16(r.maincpu, 0x3106, 5);
    return r;
}

} // namespace hotdp_test
