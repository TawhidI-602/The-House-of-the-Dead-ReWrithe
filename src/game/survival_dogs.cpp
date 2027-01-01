#include "game/survival_dogs.h"

#include "port/globals.h"

namespace hotd::game {

bool survivalDogRunIn(port::Mem& mem, uint32_t task)
{
    using G = port::a::G;
    using F = port::a::F;
    if (mem.u32(task) != F::dog_set1_frame)
        return false;
    // (the dog's pack record: spawn_slots + its body slot (+0x2E6) x 0x2C; +0x14 its state-2 motion index)
    const uint32_t index = G::spawn_slots + uint32_t(int32_t(mem.at<int8_t>(task + 0x2E6))) * 0x2C + 0x14;
    if (mem.u32(index) == 0)
        return false;
    mem.set32(index, 0);
    return true;
}

}  // namespace hotd::game
