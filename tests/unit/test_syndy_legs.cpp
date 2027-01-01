// Syndy's legs in the falls on her back (game/syndy_legs.h): from the motion's pose to its last one, in one lift
#include "check.h"

#include "game/pose_math.h"
#include "game/pose_page.h"
#include "game/syndy_legs.h"

#include <cmath>

using namespace hotd::game;

namespace {
PagePose legs(uint16_t hip, uint16_t knee)
{
    PagePose p;
    for (int j = 0; j < kPoseJoints; ++j) p.a[j * 3] = 77;
    for (int side : {10, 14}) p.a[side * 3] = 0, p.a[side * 3 + 2] = hip, p.a[(side + 1) * 3] = 0, p.a[(side + 1) * 3 + 2] = knee;
    return p;
}
float degrees(uint16_t a) { return float(int16_t(a)) * 360.0f / 65536.0f; }
}

TEST(syndy_legs, only_the_falls_on_her_back)
{
    CHECK(legCalm(560) && legCalm(561));
    for (int m : {562, 563, 564, 565, 614}) CHECK(legCalm(m) == nullptr);
}

TEST(syndy_legs, one_lift_and_down)
{
    const PagePose from = legs(0, 0), top = legs(0x3000, 0x1000), rest = legs(0x0800, 0x0400);
    const LegCalm& c = *legCalm(560);
    CHECK(std::fabs(legCalmAt(c, c.from)) < 1e-6f && std::fabs(legCalmAt(c, c.to) - 1) < 1e-6f && std::fabs(legCalmAt(c, 200) - 1) < 1e-6f);
    float last = 0;
    int turns = 0;
    bool up = true;
    for (int f = c.from; f <= c.to; ++f) {
        PagePose p = legs(0x7000, 0x7000);
        calmLegs(p, from, top, rest, legCalmAt(c, f));
        const float h = degrees(p.a[10 * 3 + 2]);
        if (up && h < last - 0.05f) up = false, ++turns;
        else if (!up && h > last + 0.05f) up = true, ++turns;
        CHECK(std::fabs(h - last) < 5.0f);
        last = h;
        CHECK_EQ(p.a[1 * 3], uint16_t(77));   // (her body and arms are the motion's)
        CHECK_EQ(p.a[14 * 3 + 2], p.a[10 * 3 + 2]);
    }
    CHECK_EQ(turns, 1);
    CHECK(std::fabs(last - degrees(0x0800)) < 0.1f);
}
