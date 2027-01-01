// HOTD2 add-on: RGBA pictures as compressed PNGs (filter 0, one dynamic-Huffman deflate block with LZ77 matches). The
// pack's pictures are inside its GLBs, so size matters. RFC 1950 / 1951; our own code.
#pragma once

#include <cstdint>
#include <vector>

namespace hotd::hotd2 {

std::vector<uint8_t> deflate(const uint8_t* data, size_t n);                   // raw deflate
std::vector<uint8_t> encodePng(int w, int h, const std::vector<uint8_t>& rgba);   // rows top first

} // namespace hotd::hotd2
