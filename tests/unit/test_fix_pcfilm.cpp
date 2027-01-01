// GitHub #102 ("Chapter screens look bugged", PC graphics mode): the chapter card's film sprites (0x4D4..0x4D6) are
// 640 x 480 pictures of 105..116 pieces, and only the first 64 were read: the lower half of the screen had no film.
// A made-up SPR.RBH / BIGGER.VMC with one sprite of 100 pieces: every piece must be drawn.
#include "check.h"

#include "assets/sprites_pc.h"

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace hotd;

namespace {
void put16(std::string& s, int v) { s += char(v & 0xFF), s += char(v >> 8 & 0xFF); }
void put32(std::string& s, uint32_t v) { put16(s, int(v & 0xFFFF)), put16(s, int(v >> 16)); }
} // namespace

TEST(fixes, pc_sprite_of_more_than_64_pieces)
{
    constexpr int kPieces = 100, kPerRow = 10, kSide = 8;
    const fs::path dir = test::tempDir("pcfilm");
    fs::create_directories(dir / "SPRITE");
    fs::create_directories(dir / "ART" / "STAGE1" / "CREATURE");

    // the body: two sprite offsets (0 is never drawn: both point at the one sprite), then the sprite and its pieces
    std::string body;
    put32(body, 8), put32(body, 8);
    put32(body, kPieces);
    for (int v : {0, 0, kPerRow * kSide, kPieces / kPerRow * kSide, kPerRow * kSide, kPieces / kPerRow * kSide}) put16(body, v);
    for (int k = 0; k < kPieces; ++k) {
        const int x = k % kPerRow * kSide, y = k / kPerRow * kSide;
        put16(body, x), put16(body, y), put16(body, x + kSide), put16(body, y + kSide);
        put16(body, 0);                  // u, v
        put16(body, 0);
        put16(body, 1), put16(body, 1);  // page 1, flags
    }
    std::string rbh = "PIFF";
    rbh.resize(0x20, '\0');
    rbh += "BODY";
    put32(rbh, uint32_t(body.size()));
    rbh += body;
    std::ofstream(dir / "SPRITE" / "SPR.RBH", std::ios::binary) << rbh;

    // one page, all white (ARGB1555)
    std::string vmc = "PIFF";
    put32(vmc, 0);
    vmc += "VVTP";
    vmc += "BODY";
    put32(vmc, 64 + 256 * 256 * 2);
    std::string head(64, '\0');
    head[4] = 1;           // the page's number
    head[9] = 1, head[11] = 1;   // 256 x 256
    vmc += head;
    vmc += std::string(256 * 256 * 2, '\xFF');
    std::ofstream(dir / "ART" / "STAGE1" / "CREATURE" / "BIGGER.VMC", std::ios::binary) << vmc;

    assets::PcSprites sprites;
    std::string err;
    CHECK(sprites.load(dir.string(), err, 1, 0, "", true));
    std::vector<uint8_t> canvas(size_t(assets::PcSprites::kWidth) * assets::PcSprites::kHeight * 4, 0);
    sprites.draw(canvas, 1, 0, 0);
    int drawn = 0;
    for (size_t i = 3; i < canvas.size(); i += 4)
        drawn += canvas[i] != 0;
    CHECK_EQ(drawn, kPieces * kSide * kSide);
}
