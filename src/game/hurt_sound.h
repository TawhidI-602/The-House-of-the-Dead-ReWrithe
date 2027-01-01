// creator: what a preset's Hurt Sound is, for the page's preview and for play alike
#pragma once

#include "game/charmaker.h"

#include <cstdint>

namespace hotd::game::hurtsound {

// Game::seat_hurt for the preset (port/hurt_set.h); zombieA / zombieB: the game's table 0xC6880 +0x10 / +0x14
uint32_t seatHurt(const charmaker::Preset& p, uint32_t zombieA, uint32_t zombieB);
// the code the preview's n-th press plays
uint32_t preview(const charmaker::Preset& p, int n, uint32_t zombieA, uint32_t zombieB);

} // namespace hotd::game::hurtsound
