// hotd --export-all, the HUD part (docs/modding.md "Custom HUDs"): every 2D sprite of the player's own game files as a
// PNG named with the id a mod's hud\ folder needs (game/hud_mods.h). Never shipped: the pictures are the game's.
#include "game/hud_mods.h"

#include "assets/sprites_arcade.h"
#include "assets/sprites_pc.h"
#include "game/hud_priv_layer.h"
#include "util/png.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>

namespace hotd::game::hudmods {

namespace {

#include "assets/sprite_map_pc.inc"

// the arcade ROM's address space for PrivLayer::put: maincpu.bin at 0, main_data.bin at 0x2000000 (and again at 0x6000000
// minus 0x5000000), as tools/sprites_tool.py reads them
struct RomMem {
    std::vector<uint8_t> rom, data;
    const uint8_t* where(uint32_t a, size_t n) const
    {
        const std::vector<uint8_t>* v = nullptr;
        size_t o = 0;
        if (a < 0x200000) v = &rom, o = a;
        else if (a >= 0x2000000 && a < 0x4000000) v = &data, o = a - 0x2000000;
        else if (a >= 0x6000000 && a < 0x7000000) v = &data, o = a - 0x5000000;
        return v && o + n <= v->size() ? v->data() + o : nullptr;
    }
    bool mapped(uint32_t a) const { return where(a, 1) != nullptr; }
    uint32_t u32(uint32_t a) const { return at<uint32_t>(a); }
    template <class T> T at(uint32_t a) const
    {
        T v{};
        if (const uint8_t* p = where(a, sizeof(T))) std::memcpy(&v, p, sizeof(T));
        return v;
    }
};

bool readFile(const std::filesystem::path& p, std::vector<uint8_t>& out)
{
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return !out.empty();
}

// what a sprite is, for the file name (the rest: "sprite")
const char* labelOf(uint32_t s)
{
    if (s == 0xE) return "player1-frame";
    if (s == 0xF) return "player2-frame";
    if (s == 0x10) return "bullets";
    if (s == 0x14) return "torch-base";
    if (s == 0x36) return "reload";
    if (s == 0x40) return "press-start";
    if (s == 0x107) return "hold-your-fire";
    if (s == 0x113) return "continue";
    if (s == 0x114) return "game-over-label";
    if (s >= 0xA8 && s <= 0xC5) return "torch";
    if ((s >= 0x28 && s <= 0x2D) || (s >= 0x271 && s <= 0x275)) return "hit-mark";
    if (s >= 0x181 && s <= 0x18A) return "digit";
    return "sprite";
}

// sprite `s` of the game's arcade table as its own w x h picture; false: no such sprite, or an empty one
bool spritePixels(RomMem& mem, PrivLayer& l, uint32_t s, int& w, int& h, std::vector<uint8_t>& px)
{
    const uint32_t lay = mem.u32(0xA6590 + s * 12 + 8);
    if (lay == 0 || !mem.mapped(lay)) return false;
    w = mem.at<uint16_t>(lay) * 8, h = mem.at<uint16_t>(lay + 2) * 8;
    const int W = assets::Arcade2D::kWidth, H = assets::Arcade2D::kHeight;
    l.reset();
    std::vector<uint8_t> full;
    if (w <= 0 || h <= 0 || w > W || h > H || !l.put(mem, s, 0, 0) ||
        !assets::Arcade2D::compose(l.tiles.data(), l.chars.data(), l.pal.data(), true, full))
        return false;
    px.assign(size_t(w) * size_t(h) * 4, 0);
    bool any = false;
    for (int y = 0; y < h; ++y) {
        std::memcpy(&px[size_t(y) * size_t(w) * 4], &full[size_t(y) * size_t(W) * 4], size_t(w) * 4);
        for (int x = 0; x < w && !any; ++x) any = px[(size_t(y) * size_t(w) + size_t(x)) * 4 + 3] != 0;
    }
    return any;
}

bool openSprites(const std::string& regions, RomMem& mem, std::string& err)
{
    namespace fs = std::filesystem;
    if (readFile(fs::path(regions) / "maincpu.bin", mem.rom) && readFile(fs::path(regions) / "main_data.bin", mem.data)) return true;
    err = "maincpu.bin / main_data.bin not found in " + regions;
    return false;
}

} // namespace

bool arcadeSpritePicture(const std::string& regions, uint32_t sprite, int& w, int& h, std::vector<uint8_t>& rgba, std::string& err)
{
    RomMem mem;
    if (sprite >= 0x276 || !openSprites(regions, mem, err)) return false;
    PrivLayer l;
    return spritePixels(mem, l, sprite, w, h, rgba);
}

// <folder>/<arcade|pc>/<label>_<id>.png and index.tsv: models 0 arcade (regions: the ROM regions folder), 1 PC
int exportHudSprites(const std::string& folder, int models, const std::string& regions, const std::string& pcDir,
                     std::vector<std::string>& index, std::string& err)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    const char* src = models == 1 ? "pc" : "arcade";
    const fs::path dir = fs::path(folder) / src;
    fs::create_directories(dir, ec);
    if (ec) { err = "cannot make " + dir.string() + ": " + ec.message(); return -1; }
    int written = 0;
    auto note = [&](const std::string& id, const std::string& file, int w, int h) {
        index.push_back(std::string(src) + "\t" + id + "\t" + file + "\t" + std::to_string(w) + " x " + std::to_string(h));
    };
    if (models != 1) {
        RomMem mem;
        if (!openSprites(regions, mem, err)) return -1;
        PrivLayer l;
        for (uint32_t s = 0; s < 0x276; ++s) {
            int w = 0, h = 0;
            std::vector<uint8_t> px;
            if (!spritePixels(mem, l, s, w, h, px)) continue;
            const std::string name = std::string(labelOf(s)) + "_" + spriteId(s) + ".png";
            if (writePngRgba((dir / name).string(), w, h, px)) {
                ++written;
                note(spriteId(s), name, w, h);
            }
        }
        return written;
    }
    assets::PcSprites pcs;
    if (!pcs.load(pcDir, err, 1, 0))
        return -1;
    std::set<int> mapped;
    for (uint32_t s = 0; s < 0x276; ++s) {
        const int id = kArcadeToPcSprite[s];
        if (!id) continue;
        const int w = pcs.width(id), h = pcs.height(id);
        const std::vector<uint8_t> px = pcs.image(id);
        if (w <= 0 || h <= 0 || px.empty()) continue;
        const std::string name = std::string(labelOf(s)) + "_" + spriteId(s) + ".png";
        if (writePngRgba((dir / name).string(), w, h, px)) {
            mapped.insert(id);
            ++written;
            note(spriteId(s), name, w, h);
        }
    }
    // the PC's own pieces no arcade sprite maps to (its font, score digits, labels): by their PC sprite id
    for (int id = 1; id < 0x700; ++id) {
        if (mapped.count(id)) continue;
        const int w = pcs.width(id), h = pcs.height(id);
        if (w <= 0 || h <= 0) continue;
        const std::vector<uint8_t> px = pcs.image(id);
        if (px.empty()) continue;
        const std::string name = "pc-sprite_" + pcSpriteId(id) + ".png";
        if (writePngRgba((dir / name).string(), w, h, px)) {
            ++written;
            note(pcSpriteId(id), name, w, h);
        }
    }
    return written;
}

} // namespace hotd::game::hudmods
