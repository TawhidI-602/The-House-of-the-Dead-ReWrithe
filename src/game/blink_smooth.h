// Video > Blink Smoothing (flicker2, 2026-12-17; ReWrithe's own option, default Off = the original): the arcade blinks
// a thing out by drawing it every second frame (kind180_room_object_frame 0x2FC0 state 3: Chapter 1's fallen chandelier
// with the door frames of room1c, 120 frames; dying creatures and their pieces). On the Model 2's 57.52 Hz CRT that is a
// steady 28.8 Hz flicker the eye takes for "half there". On a 60 Hz display the 57.52 Hz game shows a frame twice about
// 2.5 times a second (every refresh shows the newest game frame), so the blink breaks its rhythm (on, off, off, on); at
// 120 / 144 Hz each state lasts 2 or 3 refreshes: a harsh, uneven flicker. No pacing can make it even (the game frames
// do not divide the refreshes) except a display at the game's own rate (VRR) or Game Speed 60 Hz on a 60 / 120 Hz one.
// On: a task (object slot) seen drawing every second frame is drawn every frame at half (a fixed screen-door of half its
// pixels): on its own frames as the game drew it, on the others as it drew the frame before. What a CRT viewer saw.
// This file: which tasks blink (no drawing here; GameView uses it, tests/unit/test_blink_smooth.cpp proves it)
#pragma once

#include <cstdint>
#include <map>
#include <set>

namespace hotd::game {

class BlinkTracker {
public:
    // one game frame: the tasks that drew this frame, and each known task's routine now (0: ended). Call once per game
    // frame (the view draws a frame more than once with Smooth Motion: same frame number, no new step)
    template <class RoutineOf>
    void step(uint64_t frame, const std::set<uint32_t>& drawn, RoutineOf routineOf)
    {
        if (frame == frame_)
            return;
        const bool next = frame == frame_ + 1;
        frame_ = frame;
        if (!next)
            tasks_.clear();   // (a jump: a new chapter, a load: the history no longer follows)
        for (auto it = tasks_.begin(); it != tasks_.end();) {
            const uint32_t r = routineOf(it->first);
            if (r == 0 || r != it->second.routine || (it->second.bits & 0xF) == 0) {
                it = tasks_.erase(it);   // (ended, the slot reused, or not drawn for 4 frames)
                continue;
            }
            it->second.bits = uint8_t(it->second.bits << 1 | (drawn.count(it->first) ? 1 : 0));
            ++it;
        }
        for (uint32_t t : drawn)
            if (!tasks_.count(t))
                tasks_[t] = Task{routineOf(t), 1};
    }
    // the task draws every second frame (its last 4 frames on, off, on, off either way round); `drawnNow`: this frame
    // is one of its own
    bool blinking(uint32_t task, bool* drawnNow = nullptr) const
    {
        const auto it = tasks_.find(task);
        if (it == tasks_.end())
            return false;
        const uint8_t b = it->second.bits & 0xF;
        if (drawnNow)
            *drawnNow = (b & 1) != 0;
        return b == 0x5 || b == 0xA;
    }
    // the tasks blinking this frame that did not draw (the view draws what they drew the frame before)
    template <class F>
    void forEachOff(F f) const
    {
        for (const auto& [t, s] : tasks_)
            if ((s.bits & 0xF) == 0xA)
                f(t);
    }
    void reset() { tasks_.clear(), frame_ = ~uint64_t(0) - 1; }

private:
    struct Task {
        uint32_t routine = 0;
        uint8_t bits = 0;   // drawn in the frames before, newest in bit 0
    };
    std::map<uint32_t, Task> tasks_;
    uint64_t frame_ = ~uint64_t(0) - 1;
};

}  // namespace hotd::game
