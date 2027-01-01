// HOTD2 add-on: PNG with our own deflate (png_pack.h).
#include "addon/hotd2/png_pack.h"
#include "addon/hotd2/cancel.h"

#include "assets/archive.h"

#include <algorithm>
#include <functional>
#include <queue>

namespace hotd::hotd2 {

namespace {
struct Bits {
    std::vector<uint8_t> out;
    uint32_t acc = 0;
    int n = 0;
    void put(uint32_t v, int bits)   // LSB first
    {
        acc |= v << n;
        for (n += bits; n >= 8; n -= 8, acc >>= 8) out.push_back(uint8_t(acc));
    }
    void code(uint32_t v, int bits)   // a Huffman code: most significant bit first
    {
        uint32_t r = 0;
        for (int i = 0; i < bits; ++i) r |= ((v >> i) & 1) << (bits - 1 - i);
        put(r, bits);
    }
};
constexpr int kLenBase[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
constexpr int kLenExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
constexpr int kDistBase[30] = {1,   2,   3,   4,    5,    7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                               193, 257, 385, 513,  769,  1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
constexpr int kDistExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
} // namespace

namespace {
// code lengths (<= limit) for the symbols' counts: Huffman's tree; when it is too deep the counts are halved and it is
// built again (a little worse than the best length-limited code, always valid)
std::vector<uint8_t> codeLengths(std::vector<uint32_t> freq, int limit)
{
    std::vector<uint8_t> len(freq.size(), 0);
    for (;;) {
        std::priority_queue<std::pair<uint64_t, int>, std::vector<std::pair<uint64_t, int>>, std::greater<>> q;
        std::vector<int> parent(freq.size(), -1);
        for (size_t i = 0; i < freq.size(); ++i)
            if (freq[i]) q.push({freq[i], int(i)});
        if (q.size() < 2) {   // (a code of one symbol still needs one bit; give it a partner so the code is complete)
            const int only = q.empty() ? 0 : q.top().second;
            len[size_t(only)] = len[only ? 0u : 1u] = 1;
            return len;
        }
        while (q.size() > 1) {
            const auto x = q.top();
            q.pop();
            const auto y = q.top();
            q.pop();
            const int node = int(parent.size());
            parent.push_back(-1);
            parent[size_t(x.second)] = parent[size_t(y.second)] = node;
            q.push({x.first + y.first, node});
        }
        int deepest = 0;
        for (size_t i = 0; i < freq.size(); ++i) {
            int d = 0;
            if (freq[i])
                for (int n = int(i); parent[size_t(n)] >= 0; n = parent[size_t(n)]) ++d;
            len[i] = uint8_t(d);
            deepest = std::max(deepest, d);
        }
        if (deepest <= limit) return len;
        for (uint32_t& f : freq)
            if (f) f = (f + 1) / 2;
    }
}
// the canonical codes of those lengths (RFC 1951 3.2.2)
std::vector<uint16_t> canonical(const std::vector<uint8_t>& len)
{
    uint32_t count[16] = {}, next[16] = {};
    for (uint8_t l : len) ++count[l];
    count[0] = 0;
    uint32_t code = 0;
    for (int b = 1; b < 16; ++b) next[b] = code = (code + count[b - 1]) << 1;
    std::vector<uint16_t> out(len.size(), 0);
    for (size_t i = 0; i < len.size(); ++i)
        if (len[i]) out[i] = uint16_t(next[len[i]]++);
    return out;
}
struct Token {
    uint16_t len, dist;   // dist 0: a literal byte in len
};
int lenCode(int len)
{
    int l = 28;
    while (kLenBase[l] > len) --l;
    return l;
}
int distCode(int dist)
{
    int k = 29;
    while (kDistBase[k] > dist) --k;
    return k;
}
} // namespace

std::vector<uint8_t> deflate(const uint8_t* d, size_t n)
{
    std::vector<Token> tokens;
    std::vector<int64_t> head(size_t(1) << 15, -1), prev(32768, -1);
    auto hash = [&](size_t i) { return ((uint32_t(d[i]) << 10) ^ (uint32_t(d[i + 1]) << 5) ^ d[i + 2]) & 0x7FFF; };
    auto insert = [&](size_t i) {
        if (i + 2 >= n) return;
        const uint32_t h = hash(i);
        prev[i & 32767] = head[h];
        head[h] = int64_t(i);
    };
    for (size_t i = 0; i < n;) {
        size_t best = 0, dist = 0;
        if (i + 2 < n) {
            int64_t j = head[hash(i)];
            for (int tries = 0; tries < 64 && j >= 0 && i - size_t(j) <= 32768; ++tries) {
                size_t l = 0;
                const size_t max = std::min<size_t>(258, n - i);
                while (l < max && d[size_t(j) + l] == d[i + l]) ++l;
                if (l > best) best = l, dist = i - size_t(j);
                const int64_t next = prev[size_t(j) & 32767];
                if (next >= j) break;
                j = next;
            }
        }
        if (best < 3) {
            tokens.push_back({d[i], 0});
            insert(i++);
            continue;
        }
        tokens.push_back({uint16_t(best), uint16_t(dist)});
        for (size_t e = i + best; i < e; ++i) insert(i);
    }
    std::vector<uint32_t> lf(286, 0), df(30, 0);
    for (const Token& t : tokens) {
        if (!t.dist) {
            ++lf[t.len];
            continue;
        }
        ++lf[size_t(257 + lenCode(t.len))];
        ++df[size_t(distCode(t.dist))];
    }
    lf[256] = 1;
    const std::vector<uint8_t> ll = codeLengths(lf, 15), dl = codeLengths(df, 15);
    const std::vector<uint16_t> lc = canonical(ll), dc = canonical(dl);
    // the two length tables, written plainly (every length 0..15 with the code length alphabet, no run codes)
    std::vector<uint32_t> cf(19, 0);
    for (uint8_t l : ll) ++cf[l];
    for (uint8_t l : dl) ++cf[l];
    const std::vector<uint8_t> cl = codeLengths(cf, 7);
    const std::vector<uint16_t> cc = canonical(cl);
    static constexpr int kOrder[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    Bits b;
    b.put(1, 1), b.put(2, 2);   // final block, dynamic Huffman
    b.put(286 - 257, 5), b.put(30 - 1, 5), b.put(19 - 4, 4);
    for (int i : kOrder) b.put(cl[size_t(i)], 3);
    for (const std::vector<uint8_t>* table : {&ll, &dl})
        for (uint8_t l : *table) b.code(cc[l], cl[l]);
    for (const Token& t : tokens) {
        if (!t.dist) {
            b.code(lc[t.len], ll[t.len]);
            continue;
        }
        const int l = lenCode(t.len), k = distCode(t.dist);
        b.code(lc[size_t(257 + l)], ll[size_t(257 + l)]);
        b.put(uint32_t(t.len - kLenBase[l]), kLenExtra[l]);
        b.code(dc[size_t(k)], dl[size_t(k)]);
        b.put(uint32_t(t.dist - kDistBase[k]), kDistExtra[k]);
    }
    b.code(lc[256], ll[256]);
    b.put(0, 7);
    return b.out;
}

std::vector<uint8_t> encodePng(int w, int h, const std::vector<uint8_t>& rgba)
{
    checkCancel();
    std::vector<uint8_t> raw;
    raw.reserve(size_t(h) * (size_t(w) * 4 + 1));
    for (int y = 0; y < h; ++y) {
        raw.push_back(0);
        const auto row = rgba.begin() + ptrdiff_t(size_t(y) * size_t(w) * 4);
        raw.insert(raw.end(), row, row + w * 4);
    }
    uint32_t a = 1, s = 0;
    for (uint8_t c : raw) a = (a + c) % 65521, s = (s + a) % 65521;
    std::vector<uint8_t> z = {0x78, 0x01};
    const std::vector<uint8_t> body = deflate(raw.data(), raw.size());
    z.insert(z.end(), body.begin(), body.end());
    auto be = [](std::vector<uint8_t>& o, uint32_t v) {
        for (int i = 3; i >= 0; --i) o.push_back(uint8_t(v >> (8 * i)));
    };
    be(z, s << 16 | a);
    std::vector<uint8_t> out = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    auto chunk = [&](const char* type, const std::vector<uint8_t>& data) {
        be(out, uint32_t(data.size()));
        const size_t at = out.size();
        out.insert(out.end(), type, type + 4);
        out.insert(out.end(), data.begin(), data.end());
        be(out, hotd::crc32(out.data() + at, out.size() - at));
    };
    std::vector<uint8_t> ihdr;
    be(ihdr, uint32_t(w)), be(ihdr, uint32_t(h));
    ihdr.insert(ihdr.end(), {8, 6, 0, 0, 0});
    chunk("IHDR", ihdr);
    chunk("IDAT", z);
    chunk("IEND", {});
    return out;
}

} // namespace hotd::hotd2
