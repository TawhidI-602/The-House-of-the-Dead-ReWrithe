// HOTD2 add-on: the HOTD1 zombies a whole HOTD2 rig cannot replace (Drake, Rubin, Moody x 3, the small zombies, the
// far-off background zombies): HOTD2's zombies part by part on HOTD1's parts, with HOTD2's damaged versions of each
// part. Port of the prototype's buildpack.py (zombies) and petitpack.py. Needs HOTD1's data.
#pragma once

#include "addon/hotd2/hotd1_data.h"
#include "addon/hotd2/import.h"

#include <filesystem>
#include <string>
#include <vector>

namespace hotd::hotd2 {

class CharacterBuilder;

// writes the parts into <member>\models and appends their [model] sections to `ini` (CRLF)
bool zombiePartSections(const CharacterBuilder& builder, Hotd1Data& h1, const std::filesystem::path& member,
                        std::string& ini, std::vector<std::string>& notes, std::string& err);

} // namespace hotd::hotd2
