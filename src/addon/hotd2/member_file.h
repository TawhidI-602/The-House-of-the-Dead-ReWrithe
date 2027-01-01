// HOTD2 add-on: writing a member's files: texts (mod.ini and the like, CRLF) and PNG pictures; folders are made as needed.
#pragma once

#include "addon/hotd2/formats.h"

#include <filesystem>
#include <string>
#include <vector>

namespace hotd::hotd2 {

// `text` with "\n" line ends, written with CRLF
bool writeText(const std::filesystem::path& path, const std::string& text, std::string& err);
bool writeBytes(const std::filesystem::path& path, const void* data, size_t n, std::string& err);
bool writePng(const std::filesystem::path& path, const Image& img, std::string& err);
// mono 16-bit PCM
bool writeWave(const std::filesystem::path& path, const std::vector<int16_t>& pcm, int rate, std::string& err);
std::string utf8Path(const std::filesystem::path& p);

} // namespace hotd::hotd2
