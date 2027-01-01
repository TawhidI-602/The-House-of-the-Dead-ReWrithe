// HOTD2 add-on: the pack's pack.ini: its parts and choices, in the order the prototype's pack has them, with only the
// members that were built (a part or a choice whose members are missing is left out, never empty).
#pragma once

#include <set>
#include <string>

namespace hotd::hotd2 {

// with "\n" line ends
std::string packIni(const std::set<std::string>& built);

} // namespace hotd::hotd2
