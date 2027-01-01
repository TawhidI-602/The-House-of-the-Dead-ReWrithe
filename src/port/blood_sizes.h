// sprays (ours; drawing only, never read by the logic; game/hotd2blood.h): how big HOTD2 would draw each blood effect in flight: the spray by
// what the hit did to the part, the bleeding's chunks by the part's radius. By the effect's task and its serial (the slots are used again)
#pragma once

#include <cstdint>

namespace hotd::port {

class BloodSizes {
public:
    static constexpr float kHit = 0.5f, kWound = 0.75f, kDestroyed = 1.0f;   // HOTD2's spray (NAOMI program 0x0C0527FC, 0x0C052A40)
    static float ofHit(bool newWound, bool destroyed) { return destroyed ? kDestroyed : newWound ? kWound : kHit; }

    void note(uint32_t task, uint32_t serial, float size) { ring_[next_++ % kKept] = {task, serial, size}; }
    float of(uint32_t task, uint32_t serial, float unknown) const   // (the newest first)
    {
        for (uint32_t k = 1; k <= kKept && k <= next_; ++k)
            if (const Size& s = ring_[(next_ - k) % kKept]; s.task == task && s.serial == serial) return s.size;
        return unknown;
    }
    float next = 0;   // the size of the effect about to be made (0: unknown); taken by the routine that makes it
    float take(float unknown) { const float s = next > 0 ? next : unknown; next = 0; return s; }

private:
    static constexpr uint32_t kKept = 256;   // (four players' shotguns into a crowd: under 200 in flight)
    struct Size { uint32_t task = 0, serial = 0; float size = 0; };
    Size ring_[kKept];
    uint32_t next_ = 0;
};

} // namespace hotd::port
