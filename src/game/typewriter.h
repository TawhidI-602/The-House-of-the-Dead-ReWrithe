// The Typing of the Dead 0's typewriter (user 2026-12-17: "strap it to the back of the character's back during
// cut-scenes only for typing of the dead 0"; a nod to The Typing of the Dead, where the players carry keyboards).
// An old-fashioned low-poly typewriter (data/totd/typewriter, CC0 by Jerd, recolored: see its README) drawn on the
// back of each player's body in the cut-scenes, only while The Typing of the Dead 0 runs. DRAW ONLY: one more model
// in the frame's draw list after the frame's logic (like game/cosmods.h's Big Head); nothing is written to the game's
// memory, so the hit tests, scores and netplay are those of the game without it.
#pragma once

#include "assets/assets.h"
#include "assets/mods.h"

#include <cstdint>

namespace hotd::game {

class Runtime;

struct TypewriterSettings {
    bool on = false;          // The Typing of the Dead 0 is the running mode (main.cpp sets it with the mode)
    bool cutscenes = true;    // Options > Typing of the Dead 0 > Typewriter in Cut-scenes (default On)
};
TypewriterSettings& typewriterSettings();

// the synthetic model the typewriter is drawn as (the same way as the gun-only hand's 0xF1000719)
constexpr uint32_t kTypewriterModel = hotd::kBackPropModelId;   // (assets/mods.h: a model pack replaces it by id = totd-typewriter)

// adds the typewriter's mesh to a stage's models (arcade or PC vertices), read from data/totd/typewriter/typewriter.obj
// in the data folders (nothing is added when the file is missing or the mode is off); call before the stage's upload
void typewriterAddModel(hotd::StageData& stage);

// each player body's chest in a cut-scene gets the typewriter on its back (draw list only; call once per game frame
// after the draw list is complete, Runtime::frame; off: nothing)
void typewriterFrame(Runtime& rt);

} // namespace hotd::game
