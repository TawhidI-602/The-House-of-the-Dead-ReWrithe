// HOTD2 add-on: Hotd1Data from the player's arcade HOTD1, through the engine's arcade loaders. Not part of hotd2_import:
// compiled with the programs that link the engine (hotd2_check).
#pragma once

#include "addon/hotd2/hotd1_data.h"

#include <memory>

namespace hotd::hotd2 {

// `regionsDir`: the extracted arcade regions (game::checkArcade). Null and `err` when they cannot be read.
std::unique_ptr<Hotd1Data> openArcadeHotd1(const std::string& regionsDir, std::string& err);

} // namespace hotd::hotd2
