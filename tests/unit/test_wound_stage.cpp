// Which part swaps are wounds (game/wound_stage.h): a body nobody shot draws no wound mesh
#include "check.h"

#include "game/runtime.h"
#include "game/wound_stage.h"

using namespace hotd;

TEST(wound_stage, only_damage_models_are_wounds)
{
    port::Mem mem;
    mem.map(game::A::G::part_replacement, 0x10000);
    constexpr int kType = 29;
    constexpr uint32_t kOwn = 0x45D, kDam = 0x45E, kDam2 = 0x45F, kOtherPose = 0x464;
    const uint32_t chain = game::A::G::part_replacement + kType * 512;
    mem.at<uint32_t>(chain) = kDam, mem.at<uint32_t>(chain + 4) = kDam2;
    CHECK(!game::woundSwap(mem, kType, kOwn, kOwn, false));         // its own model
    CHECK(!game::woundSwap(mem, kType, kOtherPose, kOwn, false));   // another pose of a hand: not shot
    CHECK(game::woundSwap(mem, kType, kDam, kOwn, false));
    CHECK(game::woundSwap(mem, kType, kDam2, kOwn, false));
    CHECK(game::woundSwap(mem, kType, 1, kOwn, true));              // the destroyed head's placeholder
}
