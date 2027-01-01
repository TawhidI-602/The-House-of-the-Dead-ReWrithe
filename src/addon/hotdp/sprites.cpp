// HOTD1 prototype add-on: the sprite decoder (sprites.h). The same formats as the final game's (the arcade 2D layer:
// 8 x 8 cells of 4-bit pens, one 16-color BGR555 palette a bank of 128 cells).
#include "addon/hotdp/sprites.h"

#include "render/gamma.h"

#include <array>

namespace hotd::hotdp {

namespace {

// the program's address space: the program at 0, the data at 0x2000000 (and again, 0x1000000 on, at 0x6000000)
struct Mem {
    const Regions& r;
    const uint8_t* at(uint32_t a, size_t n) const
    {
        const std::vector<uint8_t>* v = nullptr;
        size_t o = 0;
        if (a < 0x200000) v = &r.maincpu, o = a;
        else if (a >= 0x2000000 && a < 0x4000000) v = &r.main_data, o = a - 0x2000000;
        else if (a >= 0x6000000 && a < 0x7000000) v = &r.main_data, o = a - 0x5000000;
        return v && o <= v->size() && n <= v->size() - o ? v->data() + o : nullptr;
    }
    bool u16(uint32_t a, uint32_t& out) const
    {
        const uint8_t* p = at(a, 2);
        if (p) out = uint32_t(p[0] | p[1] << 8);
        return p != nullptr;
    }
    bool u32(uint32_t a, uint32_t& out) const
    {
        uint32_t lo = 0, hi = 0;
        if (!u16(a, lo) || !u16(a + 2, hi)) return false;
        out = lo | hi << 16;
        return true;
    }
};

} // namespace

bool decodeSprite(const Regions& r, uint32_t id, Picture& out, uint32_t table, uint32_t count)
{
    out = {};
    const Mem mem{r};
    uint32_t tiles = 0, pals = 0, lay = 0, w = 0, h = 0;
    if (id >= count || !mem.u32(table + id * 12, tiles) || !mem.u32(table + id * 12 + 4, pals) ||
        !mem.u32(table + id * 12 + 8, lay) || !tiles || !mem.u16(lay, w) || !mem.u16(lay + 2, h) || !w || !h || w > 64 || h > 64)
        return false;
    // the pieces: {u32 cells, cells x 32 bytes}..., 0; a piece of over 128 cells takes several banks, all of its palette
    std::vector<const uint8_t*> cells;   // by cell number (null: none)
    std::vector<const uint8_t*> banks;   // by bank of 128 cells: its 32 palette bytes
    for (uint32_t c = 0; mem.u32(tiles, c) && c != 0;) {
        const uint32_t n = (c + 127) / 128;
        if (c > 0x4000 || banks.size() + n > 128) return false;
        const uint8_t* data = mem.at(tiles + 4, size_t(c) * 32);
        const uint8_t* pal = mem.at(pals, 32);
        if (!data || !pal) return false;
        cells.resize(banks.size() * 128, nullptr);
        for (uint32_t i = 0; i < c; ++i) cells.push_back(data + i * 32);
        banks.insert(banks.end(), n, pal);
        tiles += 4 + c * 32, pals += 32;
    }
    if (banks.empty()) return false;
    std::array<uint8_t, 32> ramp{};
    for (int c = 0; c < 32; ++c) ramp[size_t(c)] = uint8_t(m2Curve(c * 255 / 31, 64));
    out.w = int(w * 8), out.h = int(h * 8);
    out.rgba.assign(size_t(out.w) * size_t(out.h) * 4, 0);
    for (uint32_t cy = 0; cy < h; ++cy)
        for (uint32_t cx = 0; cx < w; ++cx) {
            uint32_t cell = 0;
            if (!mem.u16(lay + 4 + (cy * w + cx) * 2, cell)) return false;
            cell &= 0x3FFF;
            if (cell >= cells.size() || !cells[cell]) continue;
            const uint8_t* t = cells[cell];
            const uint8_t* pal = banks[cell >> 7];
            for (int y = 0; y < 8; ++y) {
                const uint32_t pens = uint32_t(t[y * 4] | t[y * 4 + 1] << 8) << 16 | uint32_t(t[y * 4 + 2] | t[y * 4 + 3] << 8);
                for (int x = 0; x < 8; ++x) {
                    const uint32_t pen = pens >> (28 - 4 * x) & 15;
                    if (!pen) continue;
                    const uint32_t col = uint32_t(pal[pen * 2] | pal[pen * 2 + 1] << 8);
                    uint8_t* p = &out.rgba[4 * ((size_t(cy) * 8 + size_t(y)) * size_t(out.w) + size_t(cx) * 8 + size_t(x))];
                    p[0] = ramp[col & 31], p[1] = ramp[col >> 5 & 31], p[2] = ramp[col >> 10 & 31], p[3] = 255;
                }
            }
        }
    return true;
}

} // namespace hotd::hotdp
