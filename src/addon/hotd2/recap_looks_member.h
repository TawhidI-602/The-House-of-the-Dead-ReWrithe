// HOTD2 add-on: the recap's bosses that are HOTD1's own geometry (magician-recap, hangedman-recap, hermit-recap,
// samson-recap): each HOTD1 part gets the recap body's part of the same shape, from the player's PC version. The
// prototype's buildpack.py (build_same). Needs HOTD1's own files. Our own code.
#pragma once

#include "addon/hotd2/hotd1_data.h"
#include "addon/hotd2/import.h"
#include "addon/hotd2/pc_game.h"

#include <filesystem>
#include <string>

namespace hotd::hotd2 {

bool isRecapLook(const std::string& member);
BuildResult recapLookMember(const std::string& member, PcGame& game, Hotd1Data& h1, const std::filesystem::path& root,
                            const Progress& progress, std::string& err);

} // namespace hotd::hotd2
