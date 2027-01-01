// HOTD2 add-on slugs-hotd2 (addon/hotd2/slugs_member.h): every model the game draws for a slug has the pack's Buyo, the
// spit blob stays HOTD1's, and HOTD2's crawl table is found by its shape.
#include "check.h"

#include "addon/hotd2/pack_ini.h"
#include "addon/hotd2/slugs_member.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>

using namespace hotd;

namespace {
bool has(uint32_t id)
{
    const std::vector<uint32_t> ids = hotd2::slugModelIds();
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}
} // namespace

TEST(slugs, every_slug_model_has_a_buyo)
{
    // kind 141 crawls with 971 + 0..44, kind 142 with 971..99c; both burst as 99f; the spitter rears with 9a0..9bd
    // (port/prop_kinds.cpp)
    for (uint32_t id = 0x971; id <= 0x99D; ++id) CHECK_MSG(has(id), "crawl model " + std::to_string(id));
    CHECK(has(0x99F));
    for (uint32_t id = 0x9A0; id <= 0x9BD; ++id) CHECK_MSG(has(id), "spit model " + std::to_string(id));
    CHECK_EQ(hotd2::slugModelIds().size(), size_t(45 + 1 + 30));
    for (uint32_t id = 0x9BE; id <= 0x9DB; ++id) CHECK_MSG(!has(id), "the spit blob " + std::to_string(id));
    CHECK(!has(0x99E));
}

TEST(slugs, the_gallery_steps)
{
    std::ifstream in(test::sourceDir() + "/src/game/gallery.cpp", std::ios::binary);
    const std::string src{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    const size_t at = src.find("{\"name\", \"Name\"");
    CHECK(at != std::string::npos);
    const size_t a = src.find("\"971 ", at);
    CHECK(a != std::string::npos);
    std::istringstream steps(src.substr(a + 1, src.find('"', a + 1) - a - 1));
    int n = 0;
    for (std::string s; steps >> s; ++n) {
        const uint32_t id = uint32_t(std::stoul(s, nullptr, 16));
        CHECK_MSG(has(id) || id == 0x99E, "the Gallery's " + s);   // (99e: the spit ball itself)
    }
    CHECK_EQ(n, 6);
}

TEST(slugs, the_crawl_table_by_its_shape)
{
    std::vector<uint8_t> bytes(64, 0x11);
    for (int i = 0; i < 60; ++i) {
        const int up = i <= 25 ? i : i < 55 ? (59 - i) * 25 / 34 : i == 57 ? -1 : 0;   // (a dip below the start, as HOTD2's)
        for (const int v : {5000 + 300 * up, 14000 - 100 * up, 13000 - 200 * up})
            bytes.push_back(uint8_t(v & 255)), bytes.push_back(uint8_t(v >> 8));
    }
    bytes.resize(bytes.size() + 64, 0x22);
    const auto t = hotd2::findBuyoCrawl(bytes.data(), bytes.size());
    CHECK_EQ(t.size(), size_t(60));
    if (t.size() == 60) CHECK(t[0][0] == 5000 && t[25][0] == 12500 && t[25][1] == 11500 && t[59][2] == 13000);
    CHECK(hotd2::findBuyoCrawl(bytes.data(), 200).empty());
    CHECK(hotd2::findBuyoCrawl(nullptr, 0).empty());
}

TEST(slugs, a_row_of_its_own_beside_the_frogs)
{
    const std::string ini = hotd2::packIni({"zombies-hotd2", "creatures-hotd2", "slugs-hotd2"});
    CHECK(ini.find("members = zombies-hotd2, creatures-hotd2, slugs-hotd2") != std::string::npos);
    CHECK(ini.find("order = creatures-hotd2, slugs-hotd2, zombies-hotd2") != std::string::npos);
}
