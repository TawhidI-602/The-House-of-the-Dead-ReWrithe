// The stage the Magician's Hand's aim ray meets (hordedet, 2026-12-20; Weapons::worldRay, port/shooting.cpp
// weapon_aim_target): the arcade world's walls and ground of the chapter, built by the game itself from the arcade
// files (assets/arcade_loader.h arcadeWorldGeometry), never from the view. It was the view's (GameView::ragdollWalls):
// with --render the bolts burst on the drawn walls, headless on a guessed floor, and with Models: PC on the PC's
// walls, so drawing changed the game (Horde Chapter 1 ended at 22575 headless, 22746 drawn: a replay, a test or an
// online peer that draws differently went another way). Now one shape for every run: the arcade world (never the PC
// models, no Ragdoll mod doors), the objects of the draw zone the game RAM names (as world_draw_task draws them).
// Game logic: the same headless, drawn, windowed and in any Models setting
#pragma once

#include "game/ragdoll.h"

#include <cstdint>
#include <string>
#include <vector>

namespace hotd::game {

class Runtime;

class StageWalls {
public:
    // the chapter's walls with this frame's draw zone active; null: none (no arcade files, a chapter past 4)
    const RagdollWalls* get(const Runtime& rt);
    double buildMs() const { return buildMs_; }   // (the last build's time, the log)

private:
    int stage_ = -2;                 // the stage built (-1: none could be)
    RagdollWalls walls_;
    std::vector<int> objOfIndex_;    // placement table index -> walls_.objs index (-1: no triangles)
    double buildMs_ = 0.0;
    void build(const Runtime& rt, int stage);
};

} // namespace hotd::game
