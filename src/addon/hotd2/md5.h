// HOTD2 add-on: MD5 (RFC 1321), only to name a picture by what it holds (creator_classes.cpp). Our own code.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace hotd::hotd2 {

// the digest as 32 lowercase hex digits
std::string md5Hex(const std::vector<uint8_t>& data);

} // namespace hotd::hotd2
