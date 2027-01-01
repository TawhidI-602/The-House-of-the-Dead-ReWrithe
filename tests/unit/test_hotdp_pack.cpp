// HOTD1 prototype add-on: the pack (addon/hotdp/pack.h), on made-up data only.
#include "check.h"
#include "addon/hotdp/models.h"
#include <map>
#include "hotdp_fake.h"

#include "addon/hotdp/pack.h"
#include "util/png_read.h"

#include <filesystem>
#include <fstream>

using namespace hotdp_test;
namespace fs = std::filesystem;

TEST(hotdp, a_picture_keeps_its_pixels_on_a_canvas_of_the_boxs_shape)
{
    int w = 0, h = 0;
    double scale = 0;
    canvasSize({"m", "f_s1.png", 0, 0, 48, 120, 0, 0, -1}, 80, 160, w, h, scale);
    CHECK_EQ(w, 80);
    CHECK_EQ(h, 200);
    CHECK_NEAR(scale, 80.0 / 48, 1e-9);
    canvasSize({"m", "f_s1.png", 0, 0, 496, 384, 0, 0, -1}, 100, 50, w, h, scale);
    CHECK_EQ(w, 496);
    CHECK_EQ(h, 384);
    CHECK_NEAR(scale, 1.0, 1e-9);
    const Regions r = fakeProgram(1);
    Picture out;
    CHECK(render(r, {"m", "f_s1.png", 0, 0, 32, 32, 0, 0, -1}, out, 0x100, 1));
    CHECK_EQ(out.w, 32);
    if (out.rgba.size() == 32u * 32 * 4) {
        CHECK_EQ(int(out.rgba[4 * (12 * 32 + 8) + 3]), 255);   // the picture's top left corner: (8, 12)
        CHECK_EQ(int(out.rgba[4 * (11 * 32 + 8) + 3]), 0);
        CHECK_EQ(int(out.rgba[4 * (12 * 32 + 7) + 3]), 0);
    }
}

TEST(hotdp, the_pack_has_a_member_for_each_item_and_a_strangers_pack_stays)
{
    const Regions r = fakeProgram(0x137);
    const std::string packs = hotd::test::tempDir("hotdp_pack");
    std::string err;
    CHECK_EQ(int(packState(packs)), int(PackState::None));
    CHECK_MSG(buildPack(r, packs, {}, err, 0x100, 0x137) == Result::Ok, err);
    CHECK_EQ(int(packState(packs)), int(PackState::Current));
    const fs::path pack = fs::path(packs) / kPackFolder;
    for (const char* m : {"hud/title-prototype", "textures/cards-prototype", "hud/continue-prototype", "hud/gameover-prototype",
                          "hud/bacchus-prototype", "hud/devilon-prototype"})
        CHECK_MSG(fs::exists(pack / m / "mod.ini"), m);
    for (const Piece& p : pieces()) {
        bool found = false;
        for (const char* c : {"hud", "textures"}) found = found || fs::exists(pack / c / p.member / p.file);
        CHECK_MSG(found, p.file);
    }
    int w = 0, h = 0;
    Bytes px;
    CHECK(hotd::readPngRgba((pack / "hud/continue-prototype/hud/digit0_s109.png").string(), w, h, px, err));
    CHECK_EQ(w, 48);
    CHECK_EQ(h, 120);
    // cancelled: the old pack stays; not ours: left alone
    CHECK(buildPack(r, packs, [](int, int, const std::string&) { return false; }, err, 0x100, 0x137) == Result::Cancelled);
    CHECK(fs::exists(pack / "pack.ini"));
    CHECK(!fs::exists(fs::path(packs) / "hotd1-prototype.new"));
    std::ofstream(pack / "pack.ini") << "[pack]\nname = Mine\n";
    CHECK_EQ(int(packState(packs)), int(PackState::Foreign));
    CHECK(buildPack(r, packs, {}, err, 0x100, 0x137) == Result::Failed);
    CHECK(!removePack(packs, err));
    CHECK(fs::exists(pack / "pack.ini"));
}

TEST(hotdp, a_second_the_stands_over_dead_and_the_prototypes_own_logo_is_the_default)
{
    // a logo of 53 x 28 cells with only its THE (columns 1..10, rows 2..7) and one cell of DEAD (column 40, row 7)
    Regions r = fakeProgram(2);
    put16(r.maincpu, 0x3100, 53), put16(r.maincpu, 0x3102, 28);
    for (int y = 0; y < 28; ++y)
        for (int x = 0; x < 53; ++x) {
            const bool set = (x >= 1 && x <= 10 && y >= 2 && y <= 7) || (x == 40 && y == 7);
            put16(r.maincpu, 0x3104 + 2 * size_t(y * 53 + x), set ? 0 : 5);
        }
    const Piece* own = nullptr;
    const Piece* again = nullptr;
    for (const Piece& p : pieces())
        if (std::string(p.file) == "hud/title_s027.png") (std::string(p.member) == "title-prototype" ? own : again) = &p;
    CHECK(own && again);
    if (!own || !again) return;
    CHECK_EQ(own->theAgain, 0);
    Piece a = *own, b = *again;
    a.sprite = b.sprite = 0, a.under = b.under = 1;
    Picture one, two;
    CHECK(render(r, a, one, 0x100, 2));
    CHECK(render(r, b, two, 0x100, 2));
    CHECK_EQ(one.w, two.w);
    CHECK_EQ(one.h, two.h);
    if (one.rgba.size() != two.rgba.size() || one.w != two.w) return;
    const int left = (one.w - 53 * 8) / 2, top = (one.h - 28 * 8) / 2;
    int added = 0, lost = 0, misplaced = 0;
    for (int y = 0; y < one.h; ++y)
        for (int x = 0; x < one.w; ++x) {
            const bool was = one.rgba[4 * (size_t(y) * size_t(one.w) + size_t(x)) + 3] != 0;
            const bool is = two.rgba[4 * (size_t(y) * size_t(one.w) + size_t(x)) + 3] != 0;
            const int lx = x - left - b.theAgain, ly = y - top;
            const bool the = lx >= 8 && lx < 88 && ly >= 16 && ly < 64;
            added += is && !was, lost += was && !is, misplaced += is && !was && !the;
        }
    CHECK_EQ(added, 80 * 48 - 8 * 8);   // (the cell of DEAD stands in its way and stays)
    CHECK_EQ(lost, 0);
    CHECK_EQ(misplaced, 0);

    const Regions all = fakeProgram(0x137);
    const std::string packs = hotd::test::tempDir("hotdp_title");
    std::string err;
    CHECK_MSG(buildPack(all, packs, {}, err, 0x100, 0x137) == Result::Ok, err);
    std::ifstream in(fs::path(packs) / kPackFolder / "pack.ini", std::ios::binary);
    const std::string ini((std::istreambuf_iterator<char>(in)), {});
    CHECK(ini.find("options = title-prototype, title-the-prototype, none\r\n") != std::string::npos);
    CHECK(ini.find("default = title-prototype\r\n") != std::string::npos);
    CHECK(ini.find("[part.title]\r\nlabel = Title Logo\r\nchoices = title\r\n") != std::string::npos);   // (its own line on the page)
}

TEST(hotdp, each_kenfis_version_is_a_whole_dog_for_all_three_kinds)
{
    // user 12-27: a choice of the prototype's three dogs. A version replaces every part and wound step of all three
    // release dogs; on its own kind the pairs are the ones measured for the Automatic member
    std::map<std::string, std::map<uint16_t, uint16_t>> by;
    for (const hotd::hotdp::ModelSwap& m : hotd::hotdp::modelSwaps()) {
        CHECK_MSG(!by[m.member].count(m.id), m.member);
        by[m.member][m.id] = m.proto;
    }
    for (const char* k : {"kenfis-1", "kenfis-2", "kenfis-3"}) CHECK_EQ(by[k].size(), size_t(87));
    int own = 0, same = 0;
    for (const auto& [id, proto] : by["kenfis-prototype"]) {
        const char* version = id >= 0xB00 ? "kenfis-3" : id >= 0x85D ? "kenfis-2" : "kenfis-1";
        ++own, same += by[version].count(id) && by[version][id] == proto;
    }
    CHECK_EQ(same, own);
    CHECK_EQ(int(by["kenfis-1"][0x860]), 0x7D3);   // (the dark dog's leg part as version 1's)
    // the first dog's tree as the prototype's own table lists it, node by node (the step is not the same everywhere)
    const uint16_t tree[20][2] = {{0x84A, 0x7DB}, {0x84C, 0x7DC}, {0x853, 0x7E3}, {0x840, 0x7D1}, {0x857, 0x7E7}, {0x84D, 0x7DD}, {0x854, 0x7E4}, {0x841, 0x7D2}, {0x858, 0x7E8}, {0x84E, 0x7DE},
                                  {0x842, 0x7D3}, {0x83F, 0x7D0}, {0x848, 0x7D9}, {0x85A, 0x7EA}, {0x856, 0x7E6}, {0x85C, 0x7EC}, {0x846, 0x7D7}, {0x859, 0x7E9}, {0x855, 0x7E5}, {0x85B, 0x7EB}};
    for (const auto& [release, proto] : tree) CHECK_EQ(int(by["kenfis-1"][release]), int(proto));
}
