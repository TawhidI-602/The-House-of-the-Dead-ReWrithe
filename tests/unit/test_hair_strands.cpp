// hairstrands (render/hair_strands.h): the tile of combed hair cut from the game's own sheet: upright strands only, no clear texel
#include "check.h"

#include "render/hair_strands.h"

#include <cstdint>
#include <vector>

using namespace hotd;

TEST(cutwounds, hair_strands_tile)
{
    constexpr int kW = 32, kH = 16;
    std::vector<uint8_t> up(kW * kH), flat(kW * kH), clear;
    for (int j = 0; j < kH; ++j)
        for (int i = 0; i < kW; ++i) up[size_t(j * kW + i)] = uint8_t(i % 2 ? 10 : 2), flat[size_t(j * kW + i)] = uint8_t(j % 2 ? 10 : 2);
    clear = up, clear[5 * kW + 9] = 15;   // (15: a clear texel)
    const std::vector<uint8_t> t = hairStrands(up, kW, 4, 2, 16, 8);
    CHECK(t.size() == 16 * 8);
    if (t.size() == 16 * 8) {
        CHECK(t[0] < 100 && t[1] > 156 && t[0] == t[16]);   // dark and light about the middle, the same down a strand
        CHECK((int(t[0]) + int(t[1]) + 1) / 2 >= 126 && (int(t[0]) + int(t[1])) / 2 <= 130);
    }
    CHECK(hairStrands(flat, kW, 4, 2, 16, 8).empty());    // lying lines: no hair
    CHECK(hairStrands(clear, kW, 4, 2, 16, 8).empty());
    CHECK(hairStrands(up, kW, 20, 2, 16, 8).empty() && hairStrands(up, kW, 0, 10, 16, 8).empty());   // past the sheet
}
