// HOTD2 add-on: the cards-hotd2 member: HOTD2's moving chapter cards with HOTD1's chapter names. With HOTD1's data also
// the Japanese cards (HOTD1's own Japanese names beside the title).
#pragma once

#include "addon/hotd2/hotd1_data.h"
#include "addon/hotd2/import.h"

#include <filesystem>
#include <string>
#include <vector>

namespace hotd::hotd2 {

// `root`: the member's folder; `hotd1` may be null (no Japanese cards then)
BuildResult cardsMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress,
                        std::vector<std::string>& notes, std::string& err, Hotd1Data* hotd1);

} // namespace hotd::hotd2
