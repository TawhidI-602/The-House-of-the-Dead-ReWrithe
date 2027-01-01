// HOTD2 add-on: the creatures-hotd2 member: HOTD2's frogs (green and gold) on HOTD1's frogs, part by part. HOTD2's
// bat on HOTD1's bats (bats_part.h), its Murrer on HOTD1's (murrer_part.h). Port of the prototype's buildpack.py build_frog. Needs HOTD1's data.
#pragma once

#include "addon/hotd2/hotd1_data.h"
#include "addon/hotd2/import.h"

#include <filesystem>
#include <string>
#include <vector>

namespace hotd::hotd2 {

// `root`: the member's folder
BuildResult frogsMember(const Cart& cart, Hotd1Data& h1, const std::filesystem::path& root, const Progress& progress,
                        std::vector<std::string>& notes, std::string& err);

} // namespace hotd::hotd2
