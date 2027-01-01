// HOTD2 add-on: what the zombies throw and hold (Cyril's axe, held and flying; Drake's knife and knife hands) with
// HOTD2's models on HOTD1's model ids, placed in HOTD1's own model space (size as HOTD2 made them). Part of the zombies
// member. The drums are part of the map: HOTD1's. Port of the prototype's proppack.py. Needs HOTD1's data.
#pragma once

#include "addon/hotd2/hotd1_data.h"

#include <filesystem>
#include <string>

namespace hotd::hotd2 {

class CharacterBuilder;

// writes the props into <member>\models and puts their [model] sections into `ini` (CRLF), replacing the sections
// zombiePartSections wrote for the same ids
bool propSections(const CharacterBuilder& builder, Hotd1Data& h1, const std::filesystem::path& member, std::string& ini,
                  std::string& err);

} // namespace hotd::hotd2
