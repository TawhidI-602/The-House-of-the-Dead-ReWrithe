// HOTD2 add-on: the characters-hotd2 pack member: every adult HOTD2 body on the cartridge as a playable character (its
// rigged GLB and [character] section), the pistol part, the players' hurt cries, the Gallery's items.
#pragma once

#include "addon/hotd2/import.h"
#include "addon/hotd2/pc_game.h"

#include <filesystem>

namespace hotd::hotd2 {

// `root`: the member's folder. `notes`: what the cartridge cannot give, in plain words (one line each). `pc`: with the
// player's PC version, the five cards of the HOTD1 recap (recap_cards.h); null: none.
BuildResult charactersMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress,
                             std::vector<std::string>& notes, std::string& err, PcGame* pc = nullptr);

} // namespace hotd::hotd2
