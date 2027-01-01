// HOTD2 add-on: the hotd1-recap member: HOTD2's real-time recap of the first game as a ReWrithe scene
// (docs/modding/scenes.md), from the player's PC version: scenery, skies, cameras, actors, captions and music. The
// prototype's recappack.py. Our own code.
#pragma once

#include "addon/hotd2/import.h"
#include "addon/hotd2/pc_game.h"

#include <filesystem>

namespace hotd::hotd2 {

// `font`: a Japanese Windows font file for the captions ("" none: the game's)
BuildResult recapSceneMember(PcGame& game, const PcSource& pc, const std::filesystem::path& root,
                             const std::string& font, const Progress& progress, std::string& err);

} // namespace hotd::hotd2
