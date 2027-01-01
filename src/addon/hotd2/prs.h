// HOTD2 add-on: Sega PRS decompression (HOTD2's pol\ and tex\ files, on the cartridge and on the PC: u32 decoded size +
// a PRS stream). Layout as documented by Tenome's Typing of the Dead EX (MIT, mod/tools/texture_formats.py); our own
// code (port of the prototype's prs.py).
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace hotd::hotd2 {

// the PRS stream at data[start..]: false on a broken stream (a back-reference before the start, a read past the end)
bool prsDecompress(const uint8_t* data, size_t size, size_t start, std::vector<uint8_t>& out);

// a pol / tex file's decoded bytes: the stream after the u32 size when it decodes to exactly that size, else the file
// as stored (some files are not compressed)
std::vector<uint8_t> prsLoad(const uint8_t* data, size_t size);

// (for tests) a valid PRS stream of `data` made only of literals and short / long copies of repeats
std::vector<uint8_t> prsCompressSimple(const uint8_t* data, size_t size);

} // namespace hotd::hotd2
