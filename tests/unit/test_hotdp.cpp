// HOTD1 prototype add-on (src/addon/hotdp): the reader and the sprite decoder, on made-up data only.
#include "check.h"
#include "hotdp_fake.h"

#include "addon/hotdp/sprites.h"
#include "assets/archive.h"

#include <filesystem>
#include <fstream>

using namespace hotd::hotdp;
namespace fs = std::filesystem;

namespace {

using namespace hotdp_test;

Bytes zipOf(const std::vector<std::pair<std::string, Bytes>>& files)
{
    Bytes z, dir;
    auto le = [](Bytes& o, uint32_t v, int n) {
        for (int i = 0; i < n; ++i) o.push_back(uint8_t(v >> (8 * i)));
    };
    for (const auto& [name, data] : files) {
        const uint32_t at = uint32_t(z.size()), crc = hotd::crc32(data.data(), data.size()), n = uint32_t(data.size());
        le(z, 0x04034b50, 4), le(z, 20, 2), le(z, 0, 2), le(z, 0, 2), le(z, 0, 4), le(z, crc, 4), le(z, n, 4), le(z, n, 4);
        le(z, uint32_t(name.size()), 2), le(z, 0, 2);
        z.insert(z.end(), name.begin(), name.end());
        z.insert(z.end(), data.begin(), data.end());
        le(dir, 0x02014b50, 4), le(dir, 20, 2), le(dir, 20, 2), le(dir, 0, 2), le(dir, 0, 2), le(dir, 0, 4), le(dir, crc, 4);
        le(dir, n, 4), le(dir, n, 4), le(dir, uint32_t(name.size()), 2), le(dir, 0, 2), le(dir, 0, 2), le(dir, 0, 2);
        le(dir, 0, 2), le(dir, 0, 4), le(dir, at, 4);
        dir.insert(dir.end(), name.begin(), name.end());
    }
    const uint32_t dirAt = uint32_t(z.size());
    z.insert(z.end(), dir.begin(), dir.end());
    le(z, 0x06054b50, 4), le(z, 0, 4), le(z, uint32_t(files.size()), 2), le(z, uint32_t(files.size()), 2);
    le(z, uint32_t(dir.size()), 4), le(z, dirAt, 4), le(z, 0, 2);
    return z;
}

void save(const fs::path& p, const Bytes& d)
{
    std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size()));
}

// the real chips' names with 8 made-up bytes each
struct Fake {
    Layout layout;
    std::vector<std::pair<std::string, Bytes>> files;
    Fake()
    {
        uint8_t n = 0;
        for (const ChipSpec& c : hotdpLayout().chips) {
            Bytes b;
            for (int i = 0; i < 8; ++i) b.push_back(uint8_t(n * 8 + i));
            ++n;
            layout.chips.push_back({c.chip, 8, hotd::crc32(b.data(), b.size())});
            files.emplace_back(c.chip, b);
        }
    }
    const Bytes& chip(const std::string& name) const
    {
        for (const auto& [n, b] : files)
            if (n == name) return b;
        return files.front().second;
    }
};

} // namespace

TEST(hotdp, the_chips_are_found_in_a_zip_inside_a_zip_and_the_regions_built)
{
    const Fake f;
    const fs::path dir = hotd::test::tempDir("hotdp_zip");
    save(dir / "outer.zip", zipOf({{"hotdp.zip", zipOf(f.files)}}));
    Source s(f.layout);
    s.offerPath((dir / "outer.zip").string());
    std::string err;
    CHECK_MSG(s.finish(err), err);
    const Regions r = s.regions();
    CHECK_EQ(r.maincpu.size(), size_t(16));
    CHECK_EQ(r.main_data.size(), size_t(48));
    CHECK_EQ(r.textures.size(), size_t(32));   // both texture pairs whole
    CHECK_EQ(r.samples.size(), size_t(32));
    // words interleaved: prg0's first, prg1's first, prg0's second
    CHECK_EQ(int(r.maincpu[0]), int(f.chip("prg0.15")[0]));
    CHECK_EQ(int(r.maincpu[2]), int(f.chip("prg1.16")[0]));
    CHECK_EQ(int(r.maincpu[4]), int(f.chip("prg0.15")[2]));
    CHECK_EQ(int(r.textures[0]), int(f.chip("tex1.27")[0]));
    CHECK_EQ(int(r.textures[2]), int(f.chip("tex0.25")[0]));
    CHECK_EQ(int(r.textures[16]), int(f.chip("tex3.28")[0]));
    CHECK_EQ(int(r.samples[0]), int(f.chip("sound1.32")[1]));   // byte-swapped
}

TEST(hotdp, a_missing_and_a_wrong_chip_are_named_and_the_second_sum_is_accepted)
{
    const Fake f;
    const fs::path dir = hotd::test::tempDir("hotdp_loose");
    for (const auto& [name, bytes] : f.files) {
        if (name == "dat2.9") continue;
        Bytes b = bytes;
        if (name == "tgp0.17") b[0] ^= 1;
        save(dir / name, b);
    }
    Source s(f.layout);
    s.offerPath(dir.string());
    std::string err;
    CHECK(!s.finish(err));
    CHECK_EQ(s.missingChips().size(), size_t(2));
    CHECK(err.find("dat2.9 (CRC ") != std::string::npos);
    CHECK(err.find("tgp0.17 is not the prototype's chip") != std::string::npos);
    CHECK(err.find("prg0.15") == std::string::npos);
    Layout two = f.layout;
    for (ChipSpec& c : two.chips)
        if (std::string(c.chip) == "tex1.27") c.altCrc = c.crc, c.crc = 1;
    Source t(two);
    for (const auto& [name, bytes] : f.files) CHECK(t.offer(name, bytes));
    CHECK_MSG(t.finish(err), err);
}

TEST(hotdp, a_sprite_is_decoded_with_pen_0_clear)
{
    const Regions r = fakeProgram(1);
    Picture p;
    CHECK(decodeSprite(r, 0, p, 0x100, 1));
    CHECK_EQ(p.w, 16);
    CHECK_EQ(p.h, 8);
    if (p.rgba.size() == 16u * 8 * 4) {
        CHECK_EQ(int(p.rgba[0]), 255);
        CHECK_EQ(int(p.rgba[3]), 255);
        CHECK_EQ(int(p.rgba[7 * 4 + 1]), 255);
        CHECK_EQ(int(p.rgba[8 * 4 + 3]), 0);
    }
    CHECK(!decodeSprite(r, 1, p, 0x100, 1));
    Regions cut = r;
    cut.main_data.resize(0x20);   // the tiles run out of the region
    CHECK(!decodeSprite(cut, 0, p, 0x100, 1));
}

