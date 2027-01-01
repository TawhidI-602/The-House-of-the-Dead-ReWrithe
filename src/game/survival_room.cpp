#include "game/survival_room.h"

#include "port/globals.h"

#include <bit>

namespace hotd::game {

void survivalOpenRoom(port::Mem& mem)
{
    using G = port::a::G;
    constexpr float kFar = 1.0e6f;
    mem.set32(G::room_x0, std::bit_cast<uint32_t>(-kFar));
    mem.set32(G::room_x1, std::bit_cast<uint32_t>(kFar));
    mem.set32(G::room_z0, std::bit_cast<uint32_t>(-kFar));
    mem.set32(G::room_z1, std::bit_cast<uint32_t>(kFar));
}

}  // namespace hotd::game
