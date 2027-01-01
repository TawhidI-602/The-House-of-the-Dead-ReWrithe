// HOTD2 add-on: the motions only the PC version has (the arcade cartridge has no block for those places: boss5 5-7 and
// 16-18, boss6 14 / 15 and the Emperor's still among them, szom 32-34, zngold's gold 0 / 1). With a PC version the
// cartridge's rigs of those bodies get them too. Our own code.
#pragma once

#include "addon/hotd2/character.h"
#include "addon/hotd2/character_model.h"
#include "addon/hotd2/pc_game.h"

#include <string>

namespace hotd::hotd2 {

bool hasPcClips(const std::string& body);
// `from`'s clips at places (family, place) `model` has none of, added; false: the two are not the same skeleton
bool addMissingClips(CharacterModel& model, const CharacterModel& from);
// the PC body's own such clips added to the cartridge's `model` (before its clips are labeled); false and `err` when the
// PC body cannot be built or does not fit
bool addPcClips(PcGame& pc, CharacterModel& model, std::string& err);

} // namespace hotd::hotd2
