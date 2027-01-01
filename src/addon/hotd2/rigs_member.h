// HOTD2 add-on: the members that put whole HOTD2 bodies on HOTD1's creature types (moved by HOTD1's motions):
// zombies-hotd2 (with HOTD2's wound looks) and hostages-hotd2. The prototype's rigpack.py.
#pragma once

#include "addon/hotd2/hotd1_data.h"
#include "addon/hotd2/import.h"

#include <filesystem>
#include <string>
#include <vector>

namespace hotd::hotd2 {

// Goldman, GoldmanZombie, Amy: one body in place of a person, a choice of the pack page (user 2026-12-28: "allow Dr curien to be
// able to swapped to both goldman's and allow sophie to be changed to that female agent"), never the default
enum class RigSet { Zombies, Hostages, Goldman, GoldmanZombie, Amy };

BuildResult rigsMember(RigSet set, const Cart& cart, const std::filesystem::path& root, const Progress& progress,
                       std::vector<std::string>& notes, std::string& err, Hotd1Data* hotd1);

} // namespace hotd::hotd2
