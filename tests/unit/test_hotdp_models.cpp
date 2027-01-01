// HOTD1 prototype add-on: the models (addon/hotdp/models.h), on made-up data only.
#include "check.h"
#include "hotdp_fake.h"

#include "addon/hotdp/models.h"
#include "util/png_read.h"

#include <cstring>
#include <filesystem>
#include <fstream>

using namespace hotdp_test;
namespace fs = std::filesystem;

namespace {

ModelLayout fakeLayout()
{
    ModelLayout l;
    l.modelTable = 0, l.lumaTable = 0x10000, l.rowLists = 0x100;
    l.palettes = {0x200, 0x800, 0x800, 0x800};
    return l;
}

// every model ID below 0x1000 is the same textured quad (8 x 8 ... a 32 x 32 texture mirrored in x, translucent)
Regions fakeModel()
{
    Regions r;
    r.maincpu.assign(0x2000, 0);
    r.main_data.assign(0x400000, 0);
    r.polygons.assign(0x400, 0);
    r.textures.assign(0x100, 0);
    for (size_t i = 0; i < 0x1000; ++i) {
        put32(r.main_data, i * 16, 0);                 // texture points
        put32(r.main_data, i * 16 + 4, 16);            // header
        put32(r.main_data, i * 16 + 8, 0x800000);      // polygons
        put32(r.main_data, i * 16 + 12, 1);            // links
    }
    auto f = [&](size_t word, float v) {
        uint32_t u;
        std::memcpy(&u, &v, 4);
        put32(r.polygons, word * 4, u);
    };
    f(0, 1.0f), f(3, 2.0f);                            // p0 = (1, 0, 0), p1 = (2, 0, 0)
    put32(r.polygons, 6 * 4, 1 | 2 << 8);              // a quad, shown
    f(7, 0.0f), f(9, -1.0f);                           // its normal
    f(10, 3.0f), f(13, 4.0f);                          // pa = (3, 0, 0), pb = (4, 0, 0)
    for (int i = 0; i < 4; ++i) put16(r.textures, size_t(4 * i), uint32_t(8 * i)), put16(r.textures, size_t(4 * i + 2), 16);
    put16(r.textures, 32, 0x4000 | 0x2000 | 0x100);    // header: textured, translucent, mirrored in x, 32 x 32
    put16(r.textures, 38, 1 << 6);                     // palette entry 1
    put16(r.main_data, 0, 0xF00F);                     // block 0: texels (0, 0) and (1, 1) are shade 15
    put16(r.maincpu, 0x200, 2), put16(r.maincpu, 0x204, 0x001F);
    return r;
}

} // namespace

TEST(hotdp, a_model_keeps_its_corners_and_texture_points)
{
    std::vector<Polygon> p;
    CHECK(decodeModel(fakeModel(), 5, p, fakeLayout()));
    CHECK_EQ(int(p.size()), 1);
    if (p.size() == 1) {
        CHECK_EQ(p[0].corners, 4);
        CHECK_NEAR(p[0].pos[0][0], 2.0, 1e-6);   // p1, p0, pa, pb
        CHECK_NEAR(p[0].pos[1][0], 1.0, 1e-6);
        CHECK_NEAR(p[0].pos[3][0], 4.0, 1e-6);
        CHECK_NEAR(p[0].uv[3][0], 2.0, 1e-6);    // u is the pair's second word
        CHECK_NEAR(p[0].uv[3][1], 3.0, 1e-6);
        CHECK_NEAR(p[0].normal[2], -1.0, 1e-6);
    }
    CHECK(!hasModels(Regions(), fakeLayout()));
}

TEST(hotdp, a_model_member_has_a_mesh_and_a_cut_out_picture)
{
    const fs::path dir = fs::path(hotd::test::tempDir("hotdp_models"));
    std::string ini, err;
    CHECK_MSG(writeModels(fakeModel(), "axe-prototype", dir, ini, err, fakeLayout()), err);
    CHECK(ini.find("id = 5bb\nfile = models\\m05bb.glb") != std::string::npos);
    std::ifstream in(dir / "models" / "m05bb.glb", std::ios::binary);
    char magic[4]{};
    in.read(magic, 4);
    CHECK(std::memcmp(magic, "glTF", 4) == 0);
    int pictures = 0;
    for (const auto& e : fs::directory_iterator(dir / "models")) {
        if (e.path().extension() != ".png") continue;
        ++pictures;
        int w = 0, h = 0;
        Bytes px;
        CHECK(hotd::readPngRgba(e.path().string(), w, h, px, err));
        CHECK_EQ(w, 64);   // mirrored: twice as wide
        CHECK_EQ(h, 32);
        if (px.size() == 64u * 32 * 4) {
            CHECK_EQ(int(px[3]), 0);            // shade 15, translucent
            CHECK_EQ(int(px[4 + 3]), 255);
            CHECK_EQ(int(px[63 * 4 + 3]), 0);   // the mirrored copy
        }
    }
    CHECK(pictures >= 1);
}

TEST(hotdp, blood_coloured_parts_follow_the_players_blood_color)
{
    for (const int entry : {1, 4, 1023}) {
        Regions r = fakeModel();
        put16(r.textures, 38, uint32_t(entry) << 6);
        const fs::path dir = fs::path(hotd::test::tempDir("hotdp_blood" + std::to_string(entry)));
        std::string ini, err;
        CHECK_MSG(writeModels(r, "axe-prototype", dir, ini, err, fakeLayout()), err);
        std::ifstream in(dir / "models" / "m05bb.glb", std::ios::binary);
        const std::string glb((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        CHECK_EQ(glb.find("\"blood\":\"shape\"") != std::string::npos, entry != 1);
    }
}
