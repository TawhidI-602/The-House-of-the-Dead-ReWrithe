// HOTD2 add-on: the small things shot out of crates and barrels, one GLB each, for the Gallery's items. Our own code.
#pragma once

#include "addon/hotd2/mesh.h"

#include <filesystem>
#include <string>

namespace hotd::hotd2 {

// writes <dir>\<name>.glb for every item; `ini` gets their [item] sections for the member's mod.ini
bool writeItems(CartFiles& files, const std::filesystem::path& dir, std::string& ini, std::string& err);

} // namespace hotd::hotd2
