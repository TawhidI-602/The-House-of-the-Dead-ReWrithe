// HOTD2 add-on: cloth and lining are parted, a hand's two sides are not (lining.h)
#include "check.h"

#include "addon/hotd2/lining.h"

using namespace hotd::hotd2;

namespace {
// a square of `size`, its front up or down, `height` high, culled from behind (ctrl & 3 >= 2)
Chunk side(float size, float height, bool up)
{
    Strip s;
    s.ctrl = 2;
    const float n = up ? 1.0f : -1.0f;
    for (const auto& [x, y] : {std::pair<float, float>{0, 0}, {size, 0}, {0, size}, {size, size}})
        s.verts.push_back({{x, height, y, 0, n, 0, 0, 0}});
    Chunk c;
    c.strips.push_back(s);
    return c;
}
} // namespace

TEST(hotd2, a_coats_lining_is_parted_from_its_cloth)
{
    Model coat;
    coat.chunks = {side(6, 0, true), side(6, 0, false)};
    CHECK(liningShifts(coat).size() == 4);
}

TEST(hotd2, a_hand_that_holds_a_cane_stays_whole)
{
    Model hand;   // (the cane alone makes the model long: the hand's two sides are as small as an empty hand's)
    hand.chunks = {side(1.6f, 0, true), side(1.6f, 0, false), side(9, 3, true)};
    CHECK(liningShifts(hand).empty());
}
