// HOTD2 add-on: HOTD2's name entry screen behind its letters (the desk and the open notebook), drawn from the cartridge's
// models into one picture of HOTD1's 4 : 3.
#pragma once

#include "addon/hotd2/mesh.h"

#include <string>

namespace hotd::hotd2 {

bool nameEntryPage(CartFiles& files, int w, int h, Image& out, std::string& err);

} // namespace hotd::hotd2
