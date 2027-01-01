// A pack's blood spray and bleeding in HOTD2's way (sprays, user 2026-12-23: "everything from HOTD2 but its maps"; [model] blood_effect =
// hotd2, docs/modding/models.md). HOTD2 kept HOTD1's routines (blood_burst, blood_drip) with other models and two sizes of its own
// (port/blood_sizes.h); its spray is blended by its picture's alpha throughout. Drawing only.
#pragma once

#include <cstdint>

namespace hotd::game {

struct DrawModel;
class Runtime;

// an active pack says so for this model: a frame of the spray (7..0x23) or of the bleeding (0x46B..0x4A3)
bool packBlood(uint32_t model);

// a blood effect's draw (blood_burst's or blood_drip's task) as such a pack wants it: its size, its blending; no such pack: as it is
void packBloodDraw(const Runtime& rt, DrawModel& d);

} // namespace hotd::game
