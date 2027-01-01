// navfix (2026-12-22): the Remake menus' held-arrow repeat (game/nav_repeat.h): a press steps once; held, it steps again
// after 380 ms and then every 110 ms; one slow frame never makes a short press step twice
#include "check.h"

#include "game/nav_repeat.h"

using hotd::game::NavRepeat;

namespace {
// steps over a held run: the arrow down for the given frame times (ms since the last frame), then let go
int stepsOver(std::initializer_list<uint32_t> frames)
{
    NavRepeat r;
    int n = 0;
    for (uint32_t dt : frames)
        n += r.update(true, dt) ? 1 : 0;
    r.update(false, 16);
    return n;
}
} // namespace

TEST(fixes, navrepeat_a_short_press_steps_once)
{
    CHECK(stepsOver({16, 16, 16, 16}) == 1);   // 4 frames at 60 fps
    CHECK(stepsOver({33, 33, 33, 33}) == 1);   // 30 fps
}

TEST(fixes, navrepeat_a_slow_frame_never_steps_twice)
{
    // the input test's failure (12-22): Down held 4 frames, one of them 450 ms (a view built): Extras -> Quit, not Options
    CHECK(stepsOver({16, 450, 16, 16}) == 1);
    CHECK(stepsOver({16, 2000, 16, 16}) == 1);
    CHECK(stepsOver({5000, 5000, 5000, 5000}) == 1);
}

TEST(fixes, navrepeat_held_repeats_after_380_then_every_110_ms)
{
    NavRepeat r;
    CHECK(r.update(true, 0));   // the press
    int steps = 0, at380 = -1;
    uint32_t t = 0;
    for (int f = 0; f < 60; ++f) {   // one second at 60 fps (16 ms frames: 960 ms)
        t += 16;
        if (r.update(true, 16)) {
            ++steps;
            if (at380 < 0) at380 = int(t);
        }
    }
    CHECK(at380 >= 380 && at380 < 400);   // the first repeat once 380 ms are held
    // 960 ms held: repeats at ~384, ~496, ~608, ~720, ~832, ~944 ms: 6
    CHECK(steps == 6);
}

TEST(fixes, navrepeat_released_and_pressed_again_steps_again)
{
    NavRepeat r;
    CHECK(r.update(true, 16));
    CHECK(!r.update(true, 16));
    CHECK(!r.update(false, 16));
    CHECK(r.update(true, 16));
}

TEST(fixes, navrepeat_woken_with_the_arrow_down_waits_for_the_repeat)
{
    NavRepeat r;
    r.holdQuietly(true);   // (the menu woke with the arrow held: no step for it)
    CHECK(!r.update(true, 16));
    int steps = 0;
    for (int f = 0; f < 25; ++f)   // 400 ms more (416 held)
        steps += r.update(true, 16) ? 1 : 0;
    CHECK(steps == 1);   // the repeat at 380 ms held
}
