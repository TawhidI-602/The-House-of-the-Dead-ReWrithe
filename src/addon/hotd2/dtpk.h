// HOTD2 add-on: the samples of the cartridge's DTPK sound packs (HOD2DAT_*.bin): signed 16-bit, signed 8-bit or AICA
// ADPCM. Sample table: at header + 0x3C, u32 last index, then 16 bytes a sample. Our own code.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace hotd::hotd2 {

// `n` samples of codec 0 (PCM16), 1 (PCM8) or 2 (ADPCM) from `data` (`bytes` long; past its end: silence)
std::vector<int16_t> decodeSamples(const uint8_t* data, size_t bytes, int codec, size_t n);
// sample `index` of a bank's table, all of it; empty: the bank has no such sample
std::vector<int16_t> bankSample(const std::vector<uint8_t>& bank, int index);

} // namespace hotd::hotd2
