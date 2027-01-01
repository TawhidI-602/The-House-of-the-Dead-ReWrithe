// HOTD2 add-on: the still figure in Chapter 2's water tank (HOTD1's elien01a, model 0x1478: Hanzou, who then breaks out)
// as HOTD2's Lance, who breaks out with the pack On. Our own code.
#pragma once

#include "addon/hotd2/character.h"
#include "addon/hotd2/hotd1_data.h"

#include <filesystem>
#include <string>

namespace hotd::hotd2 {

// Lance (his finished rig) in the figure's pose, at its place and height: models/tank_1478_lance.glb and its [model]
bool tankFigure(const CharacterModel& lance, Hotd1Data& h1, const std::filesystem::path& root, std::string& ini, std::string& err);

} // namespace hotd::hotd2
