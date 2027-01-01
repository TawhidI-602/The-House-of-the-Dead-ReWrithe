// A pack's shot hits on the world in HOTD2's way (worldhits, user 2026-12-23; [model] world_hits = hotd2, docs/modding/models.md).
// HOTD1 tells three materials apart on its walls (shot_flash_spawn 0x30EF0: metal, water, the rest); the pack's models replace
// its hit effects' frames and its sounds play under codes of their own. Drawing and sound only: the game's tasks run as ever.
#pragma once

#include <cstdint>

namespace hotd::game {

struct DrawModel;
class Runtime;

// the sound codes only a pack has files for (sounds\code_<hex>.wav): HOTD2's bullet sounds by material
constexpr uint32_t kHitCueOther = 0xA0F401, kHitCueMetal = 0xA0F402, kHitCueWater = 0xA0F405;
constexpr bool isHitCue(uint32_t code) { return code >= kHitCueOther && code <= kHitCueWater; }

// the active packs give the world hits so (looked up again when the packs change)
bool packWorldHits();
// ... and shots into water (its first splash frame, 0x414): a pack without them leaves the game's own picture, size and sound
// (user 2026-12-24: "the water stays hotd1")
bool packWaterHits();

// HOTD2's size factor for an effect `depth` units away: under 15, smaller with the distance, at least a quarter (Eff_Spawn)
float hitNearSize(float depth);

// the frame of HOTD2's bounce spark (0x75 on) for HOTD1's armor spark `model` (0x8A..0x9F), which its task moves on by `step` a draw;
// any other model: as it is
uint32_t bounceSpark(uint32_t model, int step);

// a hit effect's draw as such a pack wants it: HOTD2's size (HOTD1's own scale taken out); no such pack: as it is
void packWorldHitDraw(const Runtime& rt, DrawModel& d);

} // namespace hotd::game
