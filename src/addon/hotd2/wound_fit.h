// HOTD2 add-on: one body's wounds on another body that has none of its own (Strength as Samson, samson_member.cpp: user
// 2026-12-30, "have the same damage model likeness to samson form the hotd1 but with htod2 blood textures and models"). Our own code.
#pragma once

#include "addon/hotd2/character_model.h"

#include <string>
#include <utility>
#include <vector>

namespace hotd::hotd2 {

// which of the donor's stages (1..3) becomes which of the body's, a part (its node 1..15): {node, donor stage, stage}
struct WoundPick {
    int node, from, to;
};

// Both models are HOTD2's 16-node humanoids; `donor` with its wound meshes (rig_damage.h addDamage). Each pick becomes the
// mesh damage_ / damage2_ / damage3_<role> of `model`: the body's own part, cut away where the donor has lost his skin, and the
// donor's torn flesh there in the body's size, on its skin, never off it. False: the bodies do not fit (err).
bool fitWounds(const CharacterModel& donor, CharacterModel& model, const std::vector<WoundPick>& picks, std::string& err);

// A part torn off at `share` of its length as HOTD1's Samson is: closed, a ring of torn flesh round it and flesh over all of it. The
// mesh damage<stage>_<role>; `flesh`, `spikes`: two of the donor's pictures (the ends of their materials' names, "_t16").
struct TornTop {
    int node, stage;
    double share;
    std::string flesh, spikes;
};
bool tearOff(const CharacterModel& donor, CharacterModel& model, const TornTop& top, std::string& err);

} // namespace hotd::hotd2
