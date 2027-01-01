// HOTD2 add-on: the corpses-hotd2 member: HOTD1's lying dead researchers (one-piece props 0x5E4..0x5E9, not bodies, so
// the rig swaps never reach them) as HOTD2 civilians in HOTD2's own death poses. Port of the prototype's corpsepack.py.
// Needs HOTD1's data.
#pragma once

#include "addon/hotd2/hotd1_data.h"
#include "addon/hotd2/import.h"

#include <filesystem>
#include <string>
#include <vector>

namespace hotd::hotd2 {

// `root`: the member's folder. `notes`: what cannot be given, in plain words (one line each).
BuildResult corpsesMember(const Cart& cart, Hotd1Data& h1, const std::filesystem::path& root, const Progress& progress,
                          std::vector<std::string>& notes, std::string& err);

} // namespace hotd::hotd2
