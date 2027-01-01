// HOTD2 add-on: the three crosshair shapes only HOTD2's PC version has (Bullseye, Scope, Cross), added to the
// crosshairs-hotd2 member: the player's own pictures pixel for pixel. The prototype's crosspack.py. Our own code.
#pragma once

#include "addon/hotd2/pc_source.h"

#include <array>
#include <filesystem>

namespace hotd::hotd2 {

// The pictures: the last eight 32 x 32 of tex\scr_common.bin. The Japanese release stores them in 16-bit color; the
// English / European one as 4-bit indices with the two palettes (red, blue) in Hod2.exe, found there by their content.
const PcNeed& pcCrosshairNeed();
// main sight red / blue, then bullseye, scope, cross in red (player 1) and in blue (player 2)
std::optional<std::array<Image, 8>> readPcCrosshairs(const PcSource& pc);

bool addPcCrosshairs(const PcSource& pc, const std::filesystem::path& member, std::string& err);

} // namespace hotd::hotd2
