// A weapon the game models into its creature's hand (the Burner's blowtorch), without the hand: for a rig mod's body that
// keeps that part (mod.ini keep = hand_r, docs/rigged_characters.md) and has a hand of its own.
#pragma once

#include <cstdint>

namespace hotd {
struct StageData;
}

namespace hotd::game {

// the weapon alone of model `id` is kHeldWeapon + id
constexpr uint32_t kHeldWeapon = 0xF2B20000;
// the stage's hand-and-weapon models once more, the hand's triangles left out
void heldWeaponAddModels(StageData& stage);
// `id`, or its weapon alone when the game models a hand on it
uint32_t heldWeaponOf(uint32_t id);

} // namespace hotd::game
