// The 2D layer a HUD piece is drawn in on its own (moved out of hud.cpp for the HUD mods, game/hud_mods_draw.cpp, and the
// export, game/hud_mods_export.cpp): sprites "loaded" into a character RAM / palette of its own straight from the sheets
// (as sprite_bank_tiles_load / _palette_load copy them), so any sprite can be drawn without touching the game's banks,
// slots or palettes (no game state changes: the 2D layer is the game's). `put` reads the sheets through any `mem` with
// mapped(), u32() and at<T>() (the game's port::Mem, or the export's reader of the ROM files).
#pragma once

#include <cstdint>
#include <vector>

namespace hotd::game {

// the 4P HUD's private 2D layer (drawSeatHud): sprites "loaded" into a character RAM / palette of its own straight
// from the sheets (as sprite_bank_tiles_load / _palette_load copy them), so any sprite can be drawn without touching
// the game's banks, slots or palettes (no game state changes: the 2D layer is the game's)
struct PrivLayer {
    std::vector<uint8_t> tiles, chars, pal;
    int slot = 1;
    void reset()
    {
        tiles.assign(0x10000, 0);
        chars.assign(0x80000, 0);
        pal.assign(0x2000, 0);
        slot = 1;
        for (int l = 1; l < 4; ++l)
            tiles[size_t(0xA008 + 2 * l + 1)] = 0x80;   // the y scroll's bit 15: layers 1-3 off
    }
    template <class M> bool put(M& mem, uint32_t sprite, int x, int y)
    {
        constexpr uint32_t kSheets = 0xA6590;
        const uint32_t sheet = kSheets + sprite * 12;
        uint32_t t = mem.u32(sheet), src = mem.u32(sheet + 4);
        if (t == 0 || !mem.mapped(t))
            return false;
        const int first = slot;
        do {
            const uint32_t c = mem.u32(t);
            const int n = int((c + 0x7F) / 0x80);
            if (slot + n > 0x80)
                return false;
            for (uint32_t i = 0; i < c * 32; ++i)
                chars[size_t(slot) * 0x1000 + i] = mem.template at<uint8_t>(t + 4 + i);
            for (int k = 0; k < n; ++k)
                for (uint32_t i = 0; i < 0x20; ++i)
                    pal[size_t(slot + k) * 0x20 + i] = mem.template at<uint8_t>(src + i);
            slot += n;
            t += 4 + c * 32;
            src += 0x20;
        } while (mem.u32(t) != 0);
        const uint32_t lay = mem.u32(sheet + 8);
        const int w = mem.template at<uint16_t>(lay), h = mem.template at<uint16_t>(lay + 2);
        const uint16_t base = uint16_t(int16_t(first) * 0x80 - 0x8000);
        uint32_t s = lay + 4;
        for (int r = 0; r < h; ++r)
            for (int k = 0; k < w; ++k, s += 2) {
                const int cx = x + k, cy = y + r;
                if (cx < 0 || cx >= 64 || cy < 0 || cy >= 64)
                    continue;
                const uint16_t v = uint16_t(base + mem.template at<uint16_t>(s));
                tiles[size_t(cy * 0x80 + cx * 2)] = uint8_t(v);
                tiles[size_t(cy * 0x80 + cx * 2 + 1)] = uint8_t(v >> 8);
            }
        return true;
    }

};

} // namespace hotd::game
