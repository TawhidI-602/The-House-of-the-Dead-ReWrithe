// survival2 (2026-12-24): game/survival_dogs.h: a running-in dog made while others are alive must run (state-2 motion
// index 0), not look around for good; other dogs and other routines are left alone
#include "check.h"

#include "game/survival_dogs.h"
#include "port/globals.h"

using namespace hotd;

TEST(survival, dog_run_in_gets_the_running_motion)
{
    constexpr uint32_t task = 0x560000;
    port::Mem mem;
    mem.map(task, 0x400);
    mem.map(port::a::G::spawn_slots, 0x1000);
    const uint32_t index = port::a::G::spawn_slots + 3 * 0x2C + 0x14;
    mem.at<int8_t>(task + 0x2E6) = 3;
    mem.set32(index, 5);
    mem.set32(task, port::a::F::dog_frame);   // (any other routine: left alone)
    CHECK(!game::survivalDogRunIn(mem, task));
    CHECK_EQ(mem.u32(index), 5u);
    mem.set32(task, port::a::F::dog_set1_frame);
    CHECK(game::survivalDogRunIn(mem, task));
    CHECK_EQ(mem.u32(index), 0u);
}
