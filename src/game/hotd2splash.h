// A pack's water splash of falling bodies and leapers in HOTD2's way (around, B8; [model] id = f2b10200..f2b1021c,
// docs/modding/models.md). HOTD1 draws it from models 416..432 (frog_splash, kind160_splash_anim), the same files as some
// of its shot's water splash (414..428): these draws get model ids of their own, copies of the game's, so a pack that
// replaces the shot hits leaves them alone and a pack can replace them alone. Drawing only: the game's tasks run as ever
// (their sound, 0xA0110C, a pack replaces as any other).
#pragma once

#include <cstdint>

namespace hotd {
struct StageData;
}

namespace hotd::game {

struct DrawModel;
class Runtime;

constexpr uint32_t kSplashFirst = 0x416, kSplashLast = 0x432;   // the frames either task draws
constexpr uint32_t kSplashModel = 0xF2B10200;                   // ... and their own ids, one a frame
constexpr int kSplashFrames = int(kSplashLast - kSplashFirst) + 1;

// HOTD2 spawns its splash at size 1 (effect 0x61) for a small landing and 1.5 (0x62) for a body; HOTD1 draws the body's
// splash at 2.5 and the leapers' at 1: what a pack's splash (made at size 1) is drawn times HOTD1's own scale
constexpr float splashSize(bool body) { return body ? 1.5f / 2.5f : 1.0f; }

// copies the game's splash frames under their own ids (nothing where a stage lacks them); before the stage's upload
void hotd2splashAddModels(StageData& stage);

// the active packs give the splash (looked up again when the packs change)
bool packWaterSplash();

// a splash task's draw: its own id when a pack gives the splash or the world hits, and HOTD2's size with its splash
void packSplashDraw(const Runtime& rt, DrawModel& d);

} // namespace hotd::game
