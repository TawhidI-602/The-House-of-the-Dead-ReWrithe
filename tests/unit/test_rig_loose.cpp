// The pieces of a rig's wounds that would hang in the air (assets/rig_loose.h; user 2026-12-30, the HOTD2 add-on's creatures: "i dont
// want any of theri floating texures or gores"): made-up bodies of flat plates, one on the other
#include "check.h"

#include "assets/rig.h"
#include "assets/rig_loose.h"

using namespace hotd::rig;

namespace {
// a plate from (x0, y0) to (x1, y1), of the body (variant < 0) or a wound mesh
void plate(RigModel& m, float x0, float y0, float x1, float y1, int region, int variant = -1, int stage = 0)
{
    const V3 c[4] = {{x0, y0, 0}, {x1, y0, 0}, {x1, y1, 0}, {x0, y1, 0}};
    for (const int k : {0, 1, 2, 0, 2, 3}) m.bind.push_back(c[k]);
    for (int t = 0; t < 2; ++t) m.triRegion.push_back(region), m.triVariant.push_back(variant), m.triStage.push_back(uint8_t(stage));
    if (variant >= 0) {
        m.anyVariant = true;
        (variant & 1 ? m.hasStump : m.hasDamage)[size_t(variant / 2)] = true;
        if (!(variant & 1)) m.stages[size_t(variant / 2)] = uint8_t(m.stages[size_t(variant / 2)] | 1u << stage);
    }
}
constexpr int hurt(int role) { return 2 * role; }
constexpr int stump(int role) { return 2 * role + 1; }
// hips 0..4, a chest on them 4..8, a head on it 8..10, an arm beside the chest's top
RigModel body()
{
    RigModel m;
    m.boneOfRole.fill(-1);
    m.bones.resize(4);
    m.bones[1].parent = 0, m.bones[2].parent = 1, m.bones[3].parent = 1;
    m.boneRegion = {kHips, kChest, kHead, kUpperArmL};
    m.bones[3].rest = {1.2f, 7.8f, 0};   // the shoulder
    m.boneOfRole[kHips] = 0, m.boneOfRole[kChest] = 1, m.boneOfRole[kHead] = 2, m.boneOfRole[kUpperArmL] = 3;
    plate(m, -1, 0, 1, 4, kHips), plate(m, -1, 4, 1, 8, kChest), plate(m, -0.5f, 8, 0.5f, 10, kHead), plate(m, 1, 6, 2, 8, kUpperArmL);
    return m;
}
bool shown(const RigModel& m, const GamePose& p, size_t plateNumber) { return shownTriangles(m, p)[plateNumber * 2] != 0; }
}

// Bentley's body (HOTD2's Harold): its short chest is the upper half, with nothing under it
TEST(rigloose, a_wound_with_nothing_under_it_is_left_out)
{
    RigModel m = body();
    plate(m, -1, 4, 1, 7, kChest, hurt(kChest), 2);              // 4
    plate(m, -1, 6, 1, 8, kChest, hurt(kChest), kStageShort);    // 5
    markLoose(m);
    CHECK_EQ(int(m.stages[kChest]), 1 << 2);
    GamePose p;
    p.wounded[kChest] = true, p.woundStep[kChest] = 4, p.woundShort[kChest] = true;
    CHECK(shown(m, p, 4) && !shown(m, p, 5));
}

// Kageo's hair, Simon's open skull: over a neck whose head is off
TEST(rigloose, a_stump_keeps_only_what_reaches_its_part)
{
    RigModel m = body();
    plate(m, -0.5f, 8, 0.5f, 8.5f, kHead, stump(kHead));         // 4: the neck
    plate(m, 0.7f, 8.8f, 0.9f, 9, kHead, stump(kHead));          // 5: a strand beside it
    plate(m, -0.5f, 8.5f, 0.5f, 10, kHead, stump(kHead));        // 6: the skull, held to it
    markLoose(m);
    GamePose p;
    p.gone[kHead] = true;
    CHECK(shown(m, p, 4) && !shown(m, p, 5) && !shown(m, p, 6));
}

// the Ebitans' arm torn half way: the torn end of the forearm under it
TEST(rigloose, a_stump_needs_its_part_as_it_is_drawn)
{
    RigModel m = body();
    plate(m, -1, 4, 1, 6, kChest, hurt(kChest), 1);              // 4: the chest without its upper half
    plate(m, -1, 4, 1, 8, kChest, hurt(kChest), 2);              // 5
    plate(m, -0.5f, 8, 0.5f, 8.5f, kHead, stump(kHead));         // 6
    markLoose(m);
    GamePose p;
    p.gone[kHead] = true;
    CHECK(shown(m, p, 6));
    p.wounded[kChest] = true, p.woundStep[kChest] = 1;
    CHECK(shown(m, p, 4) && !shown(m, p, 6));
    p.woundStep[kChest] = 2;
    CHECK(shown(m, p, 5) && shown(m, p, 6));
}

// a chest blown apart waits for the arms it no longer holds
TEST(rigloose, no_arm_beside_a_chest_that_is_gone)
{
    RigModel m = body();
    plate(m, -1, 4, 1, 8, kChest, hurt(kChest), 2);              // 4
    plate(m, -1, 4, 1, 5, kChest, hurt(kChest), 3);              // 5
    markLoose(m);
    CHECK(m.armLoose[0] && !m.armLoose[1]);
    GamePose p;
    p.wounded[kChest] = true, p.woundStep[kChest] = 3, p.gone[kHead] = true;
    CHECK(shown(m, p, 4) && !shown(m, p, 5));
    p.gone[kUpperArmL] = true;
    CHECK(!shown(m, p, 4) && shown(m, p, 5));
}
