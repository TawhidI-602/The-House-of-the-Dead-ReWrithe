// Testing only (HOTD_SURVIVAL_CHECK=1; tests module.special_*): watches one special round of Survival and prints its
// verdict when it is cleared, "SURVIVAL CHECK: ok|FAIL ..". It reads the game, never writes it (docs/survival.md
// "Checking the special rounds")
#pragma once

#include <cstdint>

namespace hotd::game {

class Runtime;
class SurvivalMode;

// how much of a creature is drawn on the picture (the arcade's screen, +-248 x +-192 at its focal length)
struct SurvivalPicture {
    int in = 0, all = 0;           // its drawn parts on the picture / in all (shadows left out)
    float lo = 1e9f, hi = -1e9f;   // the parts' screen y
    float wide = 0;                // .. and the farthest |x|
    float left = 1e9f, right = -1e9f;   // .. and the parts' screen x
    float mid[3] = {0, 0, 0};           // the parts' middle in the world (with all != 0)
};
SurvivalPicture survivalPicture(const Runtime& rt, uint32_t task);

void survivalCheckFrame(const SurvivalMode& s, const Runtime& rt);     // after each frame
void survivalCheckCleared(const SurvivalMode& s, const Runtime& rt);   // at a round's clear, after its Max Ammo
// the test shooter holds its fire: a creature still has to show how it attacks (Harris his throw, a falling one its
// drop). A perfect aim kills them first, and then nothing about their attacks is checked
bool survivalCheckHold(const SurvivalMode& s, const Runtime& rt);

} // namespace hotd::game
