// The menus' clock (inputtest, 2026-12-23): the time every menu timer reads (the splash's logos, the idle fade, the key
// binding countdown, notices). It IS SDL_GetTicks, always, except in --input-test: there one menu frame moves it by the
// real time it took but never more than 50 ms, so a PC that stalls (another program, the disk) cannot use up a five
// second splash or fade between two frames of the test. Main thread only.
#pragma once

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <random>

namespace hotd::util {

class MenuClock {
public:
    static constexpr uint64_t kMostMs = 50;   // the test's longest frame

    uint64_t now() const
    {
        const uint64_t real = SDL_GetTicks();
        return test_ ? at(real) : real;
    }
    // --input-test only. HOTD_TEST_CLOCK=real: the plain clock (the proof that a stall breaks it);
    // HOTD_TEST_STALL=N: about every N-th menu frame waits 0.1 .. 2 s (the same frames each run)
    void beginTest()
    {
        const char* c = std::getenv("HOTD_TEST_CLOCK");
        test_ = !(c && c[0] == 'r');
        base_ = start_ = SDL_GetTicks();
        const char* s = std::getenv("HOTD_TEST_STALL");
        stall_ = s ? std::max(0, std::atoi(s)) : 0;
    }
    void frame()   // a menu frame begins
    {
        if (stall_ > 0 && rng_() % unsigned(stall_) == 0) {
            const uint32_t ms = 100 + rng_() % 1900;
            ++stalls_, stalledMs_ += ms;
            SDL_Delay(ms);
        }
        if (!test_) return;
        const uint64_t real = SDL_GetTicks();
        base_ = at(real), start_ = real;
    }
    int stalls() const { return stalls_; }
    uint64_t stalledMs() const { return stalledMs_; }
    // (pure, for the unit test: the clock `real` ms after a frame that began at `start` with the clock at `base`)
    static uint64_t capped(uint64_t base, uint64_t start, uint64_t real) { return base + std::min(real - start, kMostMs); }

private:
    uint64_t at(uint64_t real) const { return capped(base_, start_, real); }
    bool test_ = false;
    int stall_ = 0, stalls_ = 0;
    uint64_t base_ = 0, start_ = 0, stalledMs_ = 0;
    std::mt19937 rng_{20261223};
};

inline MenuClock& menuClock()
{
    static MenuClock c;
    return c;
}
inline uint64_t menuTicks() { return menuClock().now(); }

} // namespace hotd::util
