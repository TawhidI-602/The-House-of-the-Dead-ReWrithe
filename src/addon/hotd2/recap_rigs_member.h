// HOTD2 add-on: the bosses of the HOTD1 recap as whole rigs, from the player's PC version: magician-rig, hangedman-rig
// (with its wings, one static frame of the flap), hermit-rig and curien-recap. The prototype's bosspack.py and
// rigpack.py's Curien. Our own code.
#pragma once

#include "addon/hotd2/import.h"
#include "addon/hotd2/pc_game.h"

#include <filesystem>
#include <string>

namespace hotd::hotd2 {

bool isRecapRig(const std::string& member);
BuildResult recapRigMember(const std::string& member, PcGame& game, const std::filesystem::path& root, const Progress& progress,
                           std::string& err);

} // namespace hotd::hotd2
