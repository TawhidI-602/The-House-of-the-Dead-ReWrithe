// HOTD2 add-on: the civilians' line only HOTD2's PC version has (the women's "thank you for saving my life"), added to
// the civ-voices-hotd2 member as a copy of the player's own file; the caption from the arcade's program. Our own code.
#pragma once

#include "addon/hotd2/cart.h"
#include "addon/hotd2/pc_source.h"

#include <filesystem>
#include <string>

namespace hotd::hotd2 {

const PcNeed& pcThanksNeed();
bool addPcThanks(const Cart& cart, const PcSource& pc, const std::filesystem::path& member, std::string& err);

} // namespace hotd::hotd2
