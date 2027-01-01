// HOTD2 add-on: DTPK samples (dtpk.h).
#include "addon/hotd2/dtpk.h"

#include <algorithm>

namespace hotd::hotd2 {

std::vector<int16_t> decodeSamples(const uint8_t* data, size_t bytes, int codec, size_t n)
{
    auto u8 = [&](size_t a) { return a < bytes ? data[a] : uint8_t(0); };
    std::vector<int16_t> out(n);
    if (codec == 0)
        for (size_t i = 0; i < n; ++i) out[i] = int16_t(u8(2 * i) | u8(2 * i + 1) << 8);
    else if (codec == 1)
        for (size_t i = 0; i < n; ++i) out[i] = int16_t(int8_t(u8(i)) * 256);
    else {
        static constexpr int kScale[8] = {230, 230, 230, 230, 307, 409, 512, 614};
        int x = 0, step = 127;
        for (size_t i = 0; i < n; ++i) {
            const int c = (u8(i / 2) >> (4 * (i & 1))) & 15;
            const int diff = step * (2 * (c & 7) + 1) >> 3;
            x = std::clamp(c & 8 ? x - diff : x + diff, -32768, 32767);
            step = std::clamp(step * kScale[c & 7] >> 8, 127, 24576);
            out[i] = int16_t(x);
        }
    }
    return out;
}

std::vector<int16_t> bankSample(const std::vector<uint8_t>& bank, int index)
{
    auto u32 = [&](size_t a) {
        return a + 4 <= bank.size() ? uint32_t(bank[a]) | uint32_t(bank[a + 1]) << 8 | uint32_t(bank[a + 2]) << 16 | uint32_t(bank[a + 3]) << 24 : 0u;
    };
    const size_t table = u32(0x3C);
    if (!table || index < 0 || uint32_t(index) > u32(table)) return {};
    const size_t e = table + 4 + 16 * size_t(index);
    const uint32_t word = u32(e);
    const size_t at = word & 0x7FFFFF, bytes = u32(e + 12);
    const int codec = int(word >> 23 & 3);
    if (!bytes || at >= bank.size() || bytes > bank.size() - at) return {};
    return decodeSamples(bank.data() + at, bytes, codec, codec == 0 ? bytes / 2 : codec == 1 ? bytes : 2 * bytes);
}

} // namespace hotd::hotd2
