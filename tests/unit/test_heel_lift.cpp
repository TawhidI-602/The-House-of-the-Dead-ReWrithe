// syndyfeet (user 2026-12-27): Syndy's high heels stand on the floor (game/heel_lift.h)
#include "check.h"

#include "game/heel_lift.h"

#include <cmath>

using namespace hotd::game;

namespace {
// a foot part upright at height `ankle`: its x axis down, its y axis along -z (the toes), under a camera at `cam` that looks along z
void foot(float ankle, const float cam[12], float m[12])
{
    const float w[12] = {0, -1, 0, 0, 0, -1, 1, 0, 0, 5, ankle, 40};
    for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 3; ++i)
            m[3 * j + i] = cam[i] * w[3 * j] + cam[3 + i] * w[3 * j + 1] + cam[6 + i] * w[3 * j + 2] + (j == 3 ? cam[9 + i] : 0.0f);
}
const float kPlain[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
const float kTilted[12] = {1, 0, 0, 0, 0.8f, 0.6f, 0, -0.6f, 0.8f, 3, -7, 12};   // looking down, moved
}

TEST(heel_lift, the_sole_is_measured_from_the_ankle)
{
    for (const float* cam : {kPlain, kTilted}) {
        float m[12];
        foot(1.66f, cam, m);
        CHECK(std::fabs(heelUnder(0x14C8, m, cam, 0.0f)) < 1e-3f);
        foot(1.26f, cam, m);
        CHECK(std::fabs(heelUnder(0x14C9, m, cam, 0.0f) - 0.4f) < 1e-3f);
        CHECK(std::fabs(heelUnder(0x14C9, m, cam, -2.0f) + 1.6f) < 1e-3f);   // (a lower floor: clear of it)
    }
}

TEST(heel_lift, other_parts_are_left_alone)
{
    float m[12];
    foot(-3.0f, kPlain, m);
    CHECK(heelUnder(0x5A8, m, kPlain, 0.0f) < 0.0f);
    CHECK(heelUnder(0x14D2, m, kPlain, 0.0f) < 0.0f);
}

TEST(heel_lift, never_down_and_never_far_up)
{
    CHECK(heelLift(-0.5f) == 0.0f);
    CHECK(heelLift(0.3f) == 0.3f);
    CHECK(heelLift(4.0f) == kHeelLiftMax);
}

// Gilmore's motions leave her 0.8 to 1.4 over the floor (user 2026-12-30: his moves for her)
TEST(heel_lift, down_to_the_floor_and_no_farther)
{
    CHECK(heelDrop(0.9f) == 0.9f);
    CHECK(heelDrop(3.0f) == kHeelDropMax);
    CHECK(heelDrop(-0.5f) == 0.0f);
}
