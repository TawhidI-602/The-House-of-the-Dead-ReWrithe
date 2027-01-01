// gunflash (ours; drawing only, never read by the logic; game/gunflash.h): which of the balls flying from the players' shots
// (shot_effect_debris) belong to a shot that hit something
#pragma once

#include <cstdint>

namespace hotd::port {

class ShotBalls {
public:
    void shot(int seat, uint32_t task, uint32_t serial) { last_[seat & 3] = {task, serial}; }   // the seat's shot made this ball
    void hit(int seat)                                                                          // that shot hit something
    {
        Ball& b = last_[seat & 3];
        if (b.task) hits_[next_++ & 15] = b;
        b = {};
    }
    bool ofAHit(uint32_t task, uint32_t serial) const   // (the serial: another ball in the same task slot is another shot's)
    {
        for (const Ball& b : hits_)
            if (task != 0 && b.task == task && b.serial == serial) return true;
        return false;
    }

private:
    struct Ball { uint32_t task = 0, serial = 0; };
    Ball last_[4], hits_[16];
    uint32_t next_ = 0;
};

} // namespace hotd::port
