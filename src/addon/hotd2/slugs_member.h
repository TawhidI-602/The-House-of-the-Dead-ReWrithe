// HOTD2 add-on: the slugs-hotd2 member: HOTD2's Buyo (buyo.bin) on HOTD1's slugs (kinds 141 / 142), one mesh for every
// HOTD1 slug model. The spit blob (nam_ieki, nblc_ct) stays HOTD1's: HOTD2's Buyo does not spit. Needs HOTD1's data.
#pragma once

#include "addon/hotd2/hotd1_data.h"
#include "addon/hotd2/import.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace hotd::hotd2 {

// HOTD1's slug models: crawl 971..99d, burst 99f, spit 9a0..9bd
std::vector<uint32_t> slugModelIds();

// HOTD2's crawl (its program's table of 60 steps of x, y, z size in 1/10000), found in `n` bytes at `p` by its shape;
// empty: not there
std::vector<std::array<int16_t, 3>> findBuyoCrawl(const uint8_t* p, size_t n);

// `root`: the member's folder
BuildResult slugsMember(const Cart& cart, Hotd1Data& h1, const std::filesystem::path& root, const Progress& progress,
                        std::vector<std::string>& notes, std::string& err);

} // namespace hotd::hotd2
