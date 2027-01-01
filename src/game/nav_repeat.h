// navfix (2026-12-22): the Remake menus' held-arrow repeat, pure (no SDL). A held arrow steps once when pressed, again
// after 380 ms held, then every 110 ms. The held time is counted per frame and each frame adds at most kMaxStepMs, so one
// slow frame (a view built, a window resized: 400+ ms) never turns a short press into two steps. Before, the repeat read
// the wall clock: a press held over a 450 ms frame stepped twice (the input test's "Down: Options" landed on Quit, 3 of
// ~10 runs on 12-22).
#pragma once

#include <algorithm>
#include <cstdint>

namespace hotd::game {

struct NavRepeat {
    static constexpr uint32_t kFirstMs = 380, kNextMs = 110, kMaxStepMs = 50;
    bool held = false;
    uint32_t heldMs = 0, nextMs = kFirstMs;

    // this frame's state (dtMs: the time since the last frame); true: a step this frame
    bool update(bool down, uint32_t dtMs)
    {
        bool step = false;
        if (down && !held) {
            step = true;
            heldMs = 0, nextMs = kFirstMs;
        } else if (down) {
            heldMs += std::min(dtMs, kMaxStepMs);
            if (heldMs >= nextMs) {
                step = true;
                nextMs = heldMs + kNextMs;
            }
        }
        held = down;
        return step;
    }
    // the arrow counts as held already (the menu woke with it down): no step until it repeats
    void holdQuietly(bool down)
    {
        held = down;
        heldMs = 0, nextMs = kFirstMs;
    }
};

} // namespace hotd::game
