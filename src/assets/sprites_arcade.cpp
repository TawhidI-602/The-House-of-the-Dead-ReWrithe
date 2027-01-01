// The arcade's 2D layer compositor (sprites_arcade.h). UNVERIFIED (teaser): the cell / tile / palette layout is checked
// against the ROM's sprites (tools/sprites_arcade.py draws them: the Chariot's card, the HUD), the window masks and
// the scroll registers follow MAME's System 24 tile chip as far as the game uses them; no MAME frame compared yet.
#include "assets/sprites_arcade.h"

#include "render/gamma.h"

#include <array>
#include <cstring>

namespace hotd::assets {

namespace {
inline uint16_t rd16(const uint8_t* p, uint32_t off) { return uint16_t(p[off] | p[off + 1] << 8); }

// perf (2026-10-21): the same pictures as before, faster (the HUD composed the screen up to seven times a frame, ~1 ms):
// straight into the output (a later layer's pixel replaces an earlier one's; was a second buffer copied at the end),
// each cell's lookups once per run of its pixels instead of per pixel, the gamma from a table, and the widescreen
// side pictures in one pass (each cell's pixels go to the picture of its side, as three separate passes did).
// out[n]: the pictures (kWidth x kHeight x 4, cleared here); side null: everything into out[0]; want >= 0: only the
// cells of that side, into out[0]; want -1: every cell into out[its side] (sides 0..count-1). any[n]: drawn into out[n]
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
        const int hs9 = hs & 0x1FF;
        // perf (2026-12-17, the cell row's cells once for its 8 lines, and only the drawn cells visited): the layer's
        // cells of a row of 8 lines are the same for all of them (only the tile's line differs), so they are looked up
        // when the row changes, and a line visits just the cells that draw (its output (-1: not drawn), the tile's
        // first word and the palette's first word); the pixel loop runs over a cell's own 8 pixels (a screen pixel is
        // one tile pixel, so the order between cells does not matter, only the layers' order does). The same pixels
        // as the loop over every cell of every line (tests/unit/test_perf_compose.cpp keeps that one and compares)
        struct ActiveCell { int cell, to; uint32_t tile32, pal16; };
        ActiveCell act[64];
        int nAct = 0, curRow = -1;
        for (int sy = 0; sy < kHeight; ++sy) {
            const int ty = (sy + (vs & 0x1FF)) & 511;
            if ((ty >> 3) != curRow) {
                curRow = ty >> 3;
                nAct = 0;
                const uint32_t cellRow = uint32_t(curRow) * 64;
                for (uint32_t c = 0; c < 64; ++c) {
                    const uint32_t ci = cellRow + c;
                    const uint16_t cell = rd16(tileRam, map + ci * 2);
                    if ((cell & 0x8000) != pri)
                        continue;
                    int to;
                    if (!sideLayer)
                        to = 0;
                    else if (want >= 0)
                        to = sideLayer[ci] == want ? 0 : -1;
                    else
                        to = sideLayer[ci] < count ? int(sideLayer[ci]) : -1;
                    if (to < 0)
                        continue;
                    // (a tile of all pen 0 draws nothing on any line: left out of the row's list)
                    const uint8_t* const tp = charRam + uint32_t(cell & 0x3FFF) * 32;
                    uint64_t t4[4];
                    std::memcpy(t4, tp, 32);
                    if ((t4[0] | t4[1] | t4[2] | t4[3]) == 0)
                        continue;
                    act[nAct++] = {int(c), to, uint32_t(cell & 0x3FFF) * 32, uint32_t((cell >> 7) & 0xFF) * 16};
                }
            }
            if (!nAct)
                continue;
            const uint32_t charRow = uint32_t(ty & 7) * 4;
            const size_t lineAt = size_t(sy) * kWidth * 4;
            // the mask is per screen cell column (64 bits a line)
            const uint32_t maskLine = mask + uint32_t(sy) * 8;
            const uint16_t mw[4] = {rd16(tileRam, maskLine), rd16(tileRam, maskLine + 2), rd16(tileRam, maskLine + 4),
                                    rd16(tileRam, maskLine + 6)};
            for (int a = 0; a < nAct; ++a) {
                const ActiveCell& e = act[a];
                // (the window's mask first: a cell's 8 pixels fall in one or two screen cells, and when neither shows this
                // layer the tile's words need not be read)
                const int sx0 = (e.cell * 8 - hs9) & 511, scx0 = sx0 >> 3;
                const auto shows = [&](int scx) { return scx < kWidth / 8 && bool((mw[scx >> 4] >> (15 - (scx & 15))) & 1) == window; };
                if (!shows(scx0) && ((sx0 & 7) == 0 || !shows((scx0 + 1) & 63)))
                    continue;
                const uint16_t words[2] = {rd16(charRam, e.tile32 + charRow), rd16(charRam, e.tile32 + charRow + 2)};
                if ((words[0] | words[1]) == 0)
                    continue;   // (all pen 0: nothing)
                // the 8 pens of the line (pixel k in bits 31 - 4k .. 28 - 4k): shifted out, the loop ends at the last pen drawn
                uint32_t pens = uint32_t(words[0]) << 16 | words[1];
                for (int k = 0; pens; ++k, pens <<= 4) {
                    const uint32_t c = pens >> 28;
                    if (c == 0)
                        continue;   // pen 0: transparent
                    const int sx = (e.cell * 8 + k - hs9) & 511;
                    if (sx >= kWidth)
                        continue;
                    const int scx = sx >> 3;
                    if (bool((mw[scx >> 4] >> (15 - (scx & 15))) & 1) != window)
                        continue;
                    const uint16_t col = rd16(palette, (e.pal16 + c) * 2);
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
} // namespace

bool Arcade2D::compose(const uint8_t* tileRam, const uint8_t* charRam, const uint8_t* palette, bool high,
                       std::vector<uint8_t>& rgba, const uint8_t* side, int want)
{
    std::vector<uint8_t>* out[1] = {&rgba};
    bool any[1] = {false};
    composeInto(tileRam, charRam, palette, high, side, side ? want : 0, out, any, 1);
    return any[0];
}

void Arcade2D::composeSides(const uint8_t* tileRam, const uint8_t* charRam, const uint8_t* palette, bool high,
                            const uint8_t* side, std::vector<uint8_t> (&rgba)[3], bool (&any)[3])
{
    std::vector<uint8_t>* out[3] = {&rgba[0], &rgba[1], &rgba[2]};
    composeInto(tileRam, charRam, palette, high, side, -1, out, any, 3);
}

} // namespace hotd::assets
