// HOTD2 add-on: the importer's one call for the game. It builds one pack member (a folder) from the player's own
// verified cartridge. No game code is used; nothing of HOTD2 is in the library. A member appears whole or not at all:
// it is built in "<member>.new" and renamed when done.
#pragma once

#include "addon/hotd2/cart.h"
#include "addon/hotd2/hotd1_data.h"
#include "addon/hotd2/pc_source.h"

#include <functional>
#include <string>
#include <vector>

namespace hotd::hotd2 {

// called between files: done of total steps, what is being made; false cancels
using Progress = std::function<bool(int done, int total, const std::string& step)>;
enum class BuildResult { Ok, Cancelled, Failed };

std::vector<std::string> buildableMembers();
// `outDir`: the folder the member's folder is made in (UTF-8). An existing member of that name is replaced.
// `notes`, when given, gets what the cartridge could not give, one plain sentence each. `hotd1`: the player's HOTD1;
// without it the parts fitted to HOTD1's models are left out (and a note says so). `pc`: the player's HOTD2 PC version
// (checked: checkPc), null without one; it only adds what the cartridge has not.
BuildResult buildMember(const Cart& cart, const std::string& member, const std::string& outDir, const Progress& progress,
                        std::string& err, std::vector<std::string>* notes = nullptr, Hotd1Data* hotd1 = nullptr,
                        const PcSource* pc = nullptr);

} // namespace hotd::hotd2
