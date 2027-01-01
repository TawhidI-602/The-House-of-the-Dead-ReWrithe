// HOTD2 add-on: MD5 (md5.h), as RFC 1321 writes it. Our own code.
#include "addon/hotd2/md5.h"

#include <cmath>

namespace hotd::hotd2 {

std::string md5Hex(const std::vector<uint8_t>& data)
{
    static constexpr int kShift[4][4] = {{7, 12, 17, 22}, {5, 9, 14, 20}, {4, 11, 16, 23}, {6, 10, 15, 21}};
    uint32_t k[64];
    for (int i = 0; i < 64; ++i) k[i] = uint32_t(std::floor(std::abs(std::sin(double(i + 1))) * 4294967296.0));
    std::vector<uint8_t> m = data;
    m.push_back(0x80);
    while (m.size() % 64 != 56) m.push_back(0);
    const uint64_t bits = uint64_t(data.size()) * 8;
    for (int i = 0; i < 8; ++i) m.push_back(uint8_t(bits >> (8 * i)));
    uint32_t h[4] = {0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u};
    for (size_t at = 0; at < m.size(); at += 64) {
        uint32_t w[16];
        for (size_t i = 0; i < 16; ++i)
            w[i] = uint32_t(m[at + 4 * i]) | uint32_t(m[at + 4 * i + 1]) << 8 | uint32_t(m[at + 4 * i + 2]) << 16 |
                   uint32_t(m[at + 4 * i + 3]) << 24;
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
        for (int i = 0; i < 64; ++i) {
            const int round = i / 16;
            const uint32_t f = round == 0 ? (b & c) | (~b & d) : round == 1 ? (d & b) | (~d & c) : round == 2 ? b ^ c ^ d : c ^ (b | ~d);
            const int g = round == 0 ? i : round == 1 ? (5 * i + 1) % 16 : round == 2 ? (3 * i + 5) % 16 : (7 * i) % 16;
            const uint32_t x = a + f + k[i] + w[g];
            const int s = kShift[round][i % 4];
            a = d, d = c, c = b;
            b += (x << s) | (x >> (32 - s));
        }
        h[0] += a, h[1] += b, h[2] += c, h[3] += d;
    }
    static const char* kHex = "0123456789abcdef";
    std::string out;
    for (uint32_t v : h)
        for (int i = 0; i < 4; ++i) out += kHex[(v >> (8 * i + 4)) & 15], out += kHex[(v >> (8 * i)) & 15];
    return out;
}

} // namespace hotd::hotd2
