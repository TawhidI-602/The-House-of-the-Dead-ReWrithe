// HOTD2 add-on: PRS (prs.h).
#include "addon/hotd2/prs.h"

#include <cstring>

namespace hotd::hotd2 {

bool prsDecompress(const uint8_t* data, size_t n, size_t start, std::vector<uint8_t>& out)
{
    out.clear();
    size_t pos = start;
    unsigned ctrl = 0;
    int left = 0;
    bool bad = false;
    auto bit = [&]() -> unsigned {
        if (left == 0) {
            if (pos >= n) { bad = true; return 0; }
            ctrl = data[pos++];
            left = 8;
        }
        const unsigned b = ctrl & 1;
        ctrl >>= 1;
        --left;
        return b;
    };
    while (pos < n) {
        if (bit()) {
            if (bad || pos >= n) return false;
            out.push_back(data[pos++]);
            continue;
        }
        size_t len, dist;
        if (bit()) {
            if (bad || pos + 2 > n) return false;
            const unsigned packed = data[pos] | data[pos + 1] << 8;
            pos += 2;
            if (packed == 0) break;
            len = packed & 7;
            if (len == 0) {
                if (pos >= n) return false;
                len = size_t(data[pos++]) + 1;
            } else {
                len += 2;
            }
            dist = 0x2000 - (packed >> 3);
        } else {
            const unsigned hi = bit(), lo = bit();
            if (bad || pos >= n) return false;
            len = ((hi << 1) | lo) + 2;
            dist = 0x100 - data[pos++];
        }
        if (bad) return false;
        if (dist > out.size()) return false;
        if (out.size() + len > (size_t(64) << 20)) return false;   // (no file is larger: a broken stream)
        const size_t src = out.size() - dist;
        for (size_t k = 0; k < len; ++k) out.push_back(out[src + k]);
    }
    return !bad;
}

std::vector<uint8_t> prsLoad(const uint8_t* data, size_t size)
{
    if (size >= 4) {
        const uint32_t want = uint32_t(data[0]) | uint32_t(data[1]) << 8 | uint32_t(data[2]) << 16 | uint32_t(data[3]) << 24;
        std::vector<uint8_t> out;
        if (prsDecompress(data, size, 4, out) && out.size() == want) return out;
    }
    return std::vector<uint8_t>(data, data + size);
}

std::vector<uint8_t> prsCompressSimple(const uint8_t* d, size_t n)
{
    // control bits are written LSB first into a byte placed before the data they describe
    std::vector<uint8_t> out = {uint8_t(n), uint8_t(n >> 8), uint8_t(n >> 16), uint8_t(n >> 24)};
    size_t ctrlAt = 0;
    int bits = 8;
    auto putBit = [&](unsigned b) {
        if (bits == 8) {
            ctrlAt = out.size();
            out.push_back(0);
            bits = 0;
        }
        out[ctrlAt] |= uint8_t(b << bits);
        ++bits;
    };
    // each operation's bits go out before its payload bytes, as the decoder reads them
    size_t i = 0;
    while (i < n) {
        // the longest earlier match (short: dist <= 0x100, len 2..5; long: dist < 0x2000, len 3..256)
        size_t bestLen = 0, bestDist = 0;
        for (size_t dist = 1; dist <= i && dist < 0x2000; ++dist) {
            size_t l = 0;
            while (i + l < n && l < 256 && d[i + l - dist] == d[i + l]) ++l;
            if (l > bestLen) bestLen = l, bestDist = dist;
        }
        if (bestLen >= 2 && bestDist <= 0x100 && bestLen <= 5) {
            putBit(0), putBit(0);
            const unsigned c = unsigned(bestLen - 2);
            putBit((c >> 1) & 1), putBit(c & 1);
            out.push_back(uint8_t(0x100 - bestDist));
            i += bestLen;
        } else if (bestLen >= 3) {
            putBit(0), putBit(1);
            const unsigned packed0 = unsigned(0x2000 - bestDist) << 3;
            if (bestLen <= 9) {
                const unsigned packed = packed0 | unsigned(bestLen - 2);
                out.push_back(uint8_t(packed)), out.push_back(uint8_t(packed >> 8));
            } else {
                out.push_back(uint8_t(packed0)), out.push_back(uint8_t(packed0 >> 8));
                out.push_back(uint8_t(bestLen - 1));
            }
            i += bestLen;
        } else {
            putBit(1);
            out.push_back(d[i++]);
        }
    }
    putBit(0), putBit(1);
    out.push_back(0), out.push_back(0);
    return out;
}

} // namespace hotd::hotd2
