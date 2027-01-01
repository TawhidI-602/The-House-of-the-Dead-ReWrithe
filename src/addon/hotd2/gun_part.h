// HOTD2 add-on: HOTD2's pistol (James's) as a model of its own, in the hand bone's space, for the people whose hand holds
// none. The prototype's gunpart.py.
#pragma once

#include "addon/hotd2/character_model.h"

#include <filesystem>
#include <string>

namespace hotd::hotd2 {

// `james`: player1 as built (no passes)
// the same with James's own right hand round it, mesh `grip`: for the people whose hand is open (the civilians): shown in place of their
// own hand while they hold the pistol (assets/rig.h triBare)
bool writeGripPart(const CharacterModel& james, const std::filesystem::path& path, std::string& err);
bool writeGunPart(const CharacterModel& james, const std::filesystem::path& path, std::string& err);

} // namespace hotd::hotd2
