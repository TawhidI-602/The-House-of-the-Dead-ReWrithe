// perf (2026-12-17): Arcade2D::compose (the HUD's 2D layer) was rewritten to look each cell row up once and visit only the
// cells that draw. This keeps the earlier version (every cell of every line, verbatim) as the reference and checks that
// the two give the same pictures byte for byte over random tile / character / palette RAM: layers off, scrolled,
// masked windows, priorities, the sides' cells (want 0 / 1 / 2 and all three at once), sparse and dense maps.
#include "check.h"

#include "assets/sprites_arcade.h"
#include "render/gamma.h"
#include "game/prefetch_gate.h"

#include <string>

#include <array>
#include <cstdint>
#include <vector>

using namespace hotd;

namespace {

inline uint16_t rd16(const uint8_t* p, uint32_t off) { return uint16_t(p[off] | p[off + 1] << 8); }

namespace ref {
using assets::Arcade2D;
void composeInto(const uint8_t* tileRam, const uint8_t* charRam, const uint8_t* palette, bool high, const uint8_t* side,
                 int want, std::vector<uint8_t>* const* out, bool* any, int count)
{
    constexpr int kWidth = Arcade2D::kWidth, kHeight = Arcade2D::kHeight;
    uint8_t* px[3] = {};
    for (int n = 0; n < count; ++n) {
        out[n]->assign(size_t(kWidth) * kHeight * 4, 0);
        px[n] = out[n]->data();
        any[n] = false;
    }
    // MAME's output: the colour table (taken as linear here), then its gamma max(v - 64, 0) x 255 / 191;
    // checked against MAME snapshots (bullet 189,121,36; life bar 20,0,255). Dark colours become black,
    // and stay opaque (only pen 0 is transparent: title-2, the title logo's dark shading and the
    // figure showed the 3D through, MAME attract_us snap 0058 has them black)
    // bugs4 (#23): the 64 is Video > Black Level (render/gamma.h m2Curve; 64: the table as before), a table per level
    static const auto gms = [] {
        std::array<std::array<uint8_t, 32>, kBlackMax + 1> all{};
        for (int b = 0; b <= kBlackMax; ++b)
            for (uint32_t c5 = 0; c5 < 32; ++c5)
                all[size_t(b)][c5] = uint8_t(m2Curve(int(c5 * 255 / 31), b));
        return all;
    }();
    const std::array<uint8_t, 32>& gm = gms[size_t(blackLevel())];
    for (int layer = 3; layer >= 0; --layer) {
        const uint16_t pri = high ? 0x8000 : 0;
        const uint16_t hs = rd16(tileRam, 0xA000 + 2 * layer), vs = rd16(tileRam, 0xA008 + 2 * layer);
        if (vs & 0x8000)
            continue;   // the layer is off
        const uint32_t map = uint32_t(layer) * 0x2000, mask = layer < 2 ? 0xC000u : 0xD000u;
        const bool window = layer & 1;
        const uint8_t* const sideLayer = side ? side + uint32_t(layer) * 4096 : nullptr;
        for (int sy = 0; sy < kHeight; ++sy) {
            const int ty = (sy + (vs & 0x1FF)) & 511;
            const uint32_t maskLine = mask + uint32_t(sy) * 8;
            const uint32_t cellRow = uint32_t(ty >> 3) * 64, charRow = uint32_t(ty & 7) * 4;
            const size_t lineAt = size_t(sy) * kWidth * 4;
            // the line's 64 cells once: their output (-1: not drawn), palette and the tile's line (pixels 0-3, 4-7)
            struct CellLine { int to; uint32_t colour; uint16_t words[2]; };
            CellLine cl[64];
            bool lineAny = false;
            for (uint32_t c = 0; c < 64; ++c) {
                const uint32_t ci = cellRow + c;
                const uint16_t cell = rd16(tileRam, map + ci * 2);
                CellLine& e = cl[c];
                e.to = -1;
                if ((cell & 0x8000) == pri) {
                    if (!sideLayer)
                        e.to = 0;
                    else if (want >= 0)
                        e.to = sideLayer[ci] == want ? 0 : -1;
                    else
                        e.to = sideLayer[ci] < count ? int(sideLayer[ci]) : -1;
                }
                if (e.to >= 0) {
                    const uint32_t tile = cell & 0x3FFF;
                    e.colour = (cell >> 7) & 0xFF;
                    e.words[0] = rd16(charRam, tile * 32 + charRow);
                    e.words[1] = rd16(charRam, tile * 32 + charRow + 2);
                    if ((e.words[0] | e.words[1]) == 0)
                        e.to = -1;   // (all pen 0: nothing)
                }
                lineAny |= e.to >= 0;
            }
            if (!lineAny)
                continue;
            for (int cx = 0; cx < 64; ++cx) {
                // the mask is per screen cell column (64 bits a line)
                const int scx = cx;
                if (scx * 8 >= kWidth)
                    break;
                const bool bit = (rd16(tileRam, maskLine + uint32_t(scx >> 4) * 2) >> (15 - (scx & 15))) & 1;
                if (bit != window)
                    continue;
                const int tx0 = (scx * 8 + (hs & 0x1FF)) & 511;
                if (cl[tx0 >> 3].to < 0 && cl[((tx0 + 7) & 511) >> 3].to < 0)
                    continue;   // (the one or two cells under these 8 pixels draw nothing)
                for (int k = 0; k < 8; ++k) {
                    const int sx = scx * 8 + k;
                    const int tx = (sx + (hs & 0x1FF)) & 511;
                    const CellLine& e = cl[tx >> 3];
                    if (e.to < 0)
                        continue;
                    const uint16_t w = e.words[(tx & 7) >> 2];
                    const uint32_t c = (w >> (12 - 4 * (tx & 3))) & 15;
                    if (c == 0)
                        continue;   // pen 0: transparent
                    const uint16_t col = rd16(palette, (e.colour * 16 + c) * 2);
                    uint8_t* const p = px[e.to] + lineAt + size_t(sx) * 4;
                    p[0] = gm[col & 31];
                    p[1] = gm[col >> 5 & 31];
                    p[2] = gm[col >> 10 & 31];
                    p[3] = 255;
                    any[e.to] = true;
                }
            }
        }
    }
}
} // namespace ref

struct Rng {
    uint64_t s;
    uint32_t next() { s = s * 6364136223846793005ull + 1442695040888963407ull; return uint32_t(s >> 33); }
    uint32_t below(uint32_t n) { return next() % n; }
};

struct Ram {
    std::vector<uint8_t> tile = std::vector<uint8_t>(0x10000), chr = std::vector<uint8_t>(0x80000), pal = std::vector<uint8_t>(0x2000);
    std::vector<uint8_t> side = std::vector<uint8_t>(4 * 4096);
};

// density: how many of a map's cells hold a tile (per mille); some tiles all pen 0
void fill(Ram& r, Rng& g, uint32_t density, bool dense)
{
    for (auto& b : r.chr) b = dense ? uint8_t(g.next()) : (g.below(3) == 0 ? uint8_t(g.next()) : 0);
    for (auto& b : r.pal) b = uint8_t(g.next());
    for (auto& b : r.tile) b = 0;
    for (int layer = 0; layer < 4; ++layer)
        for (uint32_t ci = 0; ci < 4096; ++ci) {
            uint16_t cell = 0;
            if (g.below(1000) < density)
                cell = uint16_t(g.below(0x4000) | (g.below(2) << 15));   // tile / palette bits 0-14 and the priority
            r.tile[layer * 0x2000 + ci * 2] = uint8_t(cell);
            r.tile[layer * 0x2000 + ci * 2 + 1] = uint8_t(cell >> 8);
        }
    for (int i = 0; i < 4; ++i) {   // scrolls: some zero, some any value; a layer off now and then
        const uint16_t hs = g.below(3) == 0 ? 0 : uint16_t(g.below(0x200));
        uint16_t vs = g.below(3) == 0 ? 0 : uint16_t(g.below(0x200));
        if (g.below(8) == 0) vs |= 0x8000;
        r.tile[0xA000 + 2 * i] = uint8_t(hs), r.tile[0xA001 + 2 * i] = uint8_t(hs >> 8);
        r.tile[0xA008 + 2 * i] = uint8_t(vs), r.tile[0xA009 + 2 * i] = uint8_t(vs >> 8);
    }
    for (uint32_t i = 0xC000; i < 0xE000; ++i)   // the windows' masks
        r.tile[i] = g.below(4) == 0 ? uint8_t(g.next()) : (g.below(2) ? 0xFF : 0x00);
    for (auto& b : r.side) b = uint8_t(g.below(4));   // sides 0..2 (3: none)
}

void same(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b, const char* what, int iter)
{
    CHECK(a.size() == b.size());
    bool eq = a == b;
    if (!eq) std::printf("compose differs: %s, iteration %d\n", what, iter);
    CHECK(eq);
}

} // namespace

TEST(perf, compose_matches_the_reference)
{
    Rng g{12345};
    for (int iter = 0; iter < 60; ++iter) {
        Ram r;
        fill(r, g, iter % 3 == 0 ? 900 : iter % 3 == 1 ? 120 : 15, iter % 2 == 0);
        for (int high = 0; high < 2; ++high) {
            std::vector<uint8_t> a, b;
            std::vector<uint8_t>* oa[1] = {&a};
            std::vector<uint8_t>* ob[1] = {&b};
            bool anyA[1] = {false}, anyB[1] = {false};
            ref::composeInto(r.tile.data(), r.chr.data(), r.pal.data(), high != 0, nullptr, 0, oa, anyA, 1);
            const bool anyNew = assets::Arcade2D::compose(r.tile.data(), r.chr.data(), r.pal.data(), high != 0, b);
            same(a, b, "plain", iter);
            CHECK(anyA[0] == anyNew);
            (void)ob; (void)anyB;
            for (int want = 0; want < 3; ++want) {   // one side's cells
                std::vector<uint8_t> c, d;
                std::vector<uint8_t>* oc[1] = {&c};
                bool anyC[1] = {false};
                ref::composeInto(r.tile.data(), r.chr.data(), r.pal.data(), high != 0, r.side.data(), want, oc, anyC, 1);
                const bool anyD = assets::Arcade2D::compose(r.tile.data(), r.chr.data(), r.pal.data(), high != 0, d, r.side.data(), want);
                same(c, d, "side", iter);
                CHECK(anyC[0] == anyD);
            }
            std::vector<uint8_t> e[3], f[3];   // the three sides in one pass
            std::vector<uint8_t>* oe[3] = {&e[0], &e[1], &e[2]};
            bool anyE[3] = {}, anyF[3] = {};
            ref::composeInto(r.tile.data(), r.chr.data(), r.pal.data(), high != 0, r.side.data(), -1, oe, anyE, 3);
            assets::Arcade2D::composeSides(r.tile.data(), r.chr.data(), r.pal.data(), high != 0, r.side.data(), f, anyF);
            for (int s = 0; s < 3; ++s) {
                same(e[s], f[s], "sides", iter);
                CHECK(anyE[s] == anyF[s]);
            }
        }
    }
}

// v150fix (B6): the user's log of 12-20 (23:02:04-23:02:29, the settings pages): 19 "preparing ahead" in 25 s, each a
// changed blood / models key. With the gate: the menu's first one, then none while a settings page is open, then one
// when the player leaves the pages with changed settings (and none when they leave with the same ones)
TEST(perf, menu_prefetch_starts_once_per_settings_visit)
{
    // the log's seconds after 23:02:04, each a key change (the custom blood's bars: another color each time)
    const int at[19] = {0, 1, 1, 1, 2, 2, 3, 4, 5, 8, 8, 9, 14, 16, 17, 18, 18, 18, 25};
    hotd::game::PrefetchGate gate;
    std::string started;   // ViewPrefetch::start's own rule: the key it has is no new start
    int starts = 0;
    auto frame = [&](const std::string& key, uint64_t now, bool editing) {
        if (gate.ready(key, now, editing) && key != started)
            started = key, ++starts;
    };
    frame("0||0", 0, false);   // (the menu's first frame: Arcade's prefetch at once)
    CHECK_EQ(starts, 1);
    std::string key = "0||0";
    size_t next = 0;
    const uint64_t t0 = 10000;   // (the settings pages opened at 10 s)
    for (uint64_t now = t0; now <= t0 + 30000; now += 16) {   // (60 fps menu frames, a settings page open)
        while (next < 19 && t0 + uint64_t(at[next]) * 1000 + 300 <= now)
            key = "0||" + std::to_string(0x1000000 | int(next * 77 + 5)), ++next;   // (blood 5: kBloodCustom | its color)
        frame(key, now, true);
    }
    CHECK_EQ(next, size_t(19));
    CHECK_EQ(starts, 1);   // (before: 19)
    for (uint64_t now = t0 + 30000; now <= t0 + 40000; now += 16)   // the pages left: the last color's prefetch, once
        frame(key, now, false);
    CHECK_EQ(starts, 2);
    CHECK_EQ(started, key);
    for (uint64_t now = t0 + 40000; now <= t0 + 50000; now += 16)   // in and out of the pages, nothing changed: none
        frame(key, now, now < t0 + 45000);
    CHECK_EQ(starts, 2);
}
