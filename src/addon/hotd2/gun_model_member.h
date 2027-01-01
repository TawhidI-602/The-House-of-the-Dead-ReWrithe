// HOTD2 add-on: the gun-model-hotd2 member: HOTD2's handgun without the hand on HOTD1's gun-only model (Survival / Horde
// shop and pickups). Needs HOTD1's data.
#pragma once

#include "addon/hotd2/hotd1_data.h"
#include "addon/hotd2/import.h"

#include <filesystem>
#include <string>
#include <vector>

namespace hotd::hotd2 {

// `root`: the member's folder
BuildResult gunModelMember(const Cart& cart, Hotd1Data& h1, const std::filesystem::path& root, const Progress& progress,
                           std::vector<std::string>& notes, std::string& err);

} // namespace hotd::hotd2
