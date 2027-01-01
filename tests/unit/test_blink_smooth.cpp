// flicker2 (2026-12-17): game/blink_smooth.h, Video > Blink Smoothing's tracker: a task drawing every second frame (the
// arcade's blink-out: Chapter 1's fallen chandelier with its door frames, kind180 state 3) is found on both its frames;
// steady draws, one-off draws, ended tasks and reused slots are not
#include "check.h"

#include "game/blink_smooth.h"

using namespace hotd::game;

namespace {

constexpr uint32_t kTask = 0x5A0000, kRoutine = 0x2FC0;

}  // namespace

TEST(flicker, blink_tracker_finds_every_second_frame)
{
    BlinkTracker b;
    auto routine = [](uint32_t) { return kRoutine; };
    bool now = false;
    for (uint64_t f = 100; f < 104; ++f) b.step(f, {kTask}, routine);   // steady: drawn every frame
    CHECK(!b.blinking(kTask));
    int off = 0, on = 0;
    for (uint64_t f = 104; f < 124; ++f) {   // the blink: drawn on odd frames only
        b.step(f, f % 2 ? std::set<uint32_t>{kTask} : std::set<uint32_t>{}, routine);
        if (f >= 107) {   // (known after on, off, on, off: 4 frames)
            CHECK(b.blinking(kTask, &now));
            CHECK_EQ(now, f % 2 == 1);
            int offNow = 0;
            b.forEachOff([&](uint32_t t) { offNow += t == kTask; });
            CHECK_EQ(offNow, f % 2 == 1 ? 0 : 1);
            (f % 2 ? on : off)++;
        }
    }
    CHECK_EQ(on, 9);
    CHECK_EQ(off, 8);
    b.step(124, {kTask}, routine);   // drawn twice in a row again: steady
    b.step(125, {kTask}, routine);
    CHECK(!b.blinking(kTask));
}

TEST(flicker, blink_tracker_ignores_one_offs_ends_and_reuse)
{
    BlinkTracker b;
    uint32_t r = kRoutine;
    auto routine = [&r](uint32_t) { return r; };
    b.step(1, {kTask}, routine);   // a one-frame spark
    for (uint64_t f = 2; f < 8; ++f) {
        b.step(f, {}, routine);
        CHECK(!b.blinking(kTask));
    }
    for (uint64_t f = 10; f < 16; ++f) b.step(f, f % 2 ? std::set<uint32_t>{kTask} : std::set<uint32_t>{}, routine);
    CHECK(b.blinking(kTask));
    r = 0;   // the task ended
    b.step(16, {}, routine);
    CHECK(!b.blinking(kTask));
    r = kRoutine;
    for (uint64_t f = 20; f < 26; ++f) b.step(f, f % 2 ? std::set<uint32_t>{kTask} : std::set<uint32_t>{}, routine);
    CHECK(b.blinking(kTask));
    r = 0x1234;   // the slot reused by another routine
    b.step(26, {kTask}, routine);
    CHECK(!b.blinking(kTask));
    b.step(40, {kTask}, routine);   // a jump in the frames: the history starts again
    CHECK(!b.blinking(kTask));
    b.step(40, {}, routine);        // the same frame drawn again (Smooth Motion): no step
    b.step(41, {}, routine);
    b.step(42, {kTask}, routine);
    b.step(43, {}, routine);
    CHECK(b.blinking(kTask));       // on (40), off, on, off
}
