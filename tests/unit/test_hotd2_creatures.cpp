// HOTD2 add-on: the Gallery's HOTD2 creatures (addon/hotd2/creature_stills.h, gallery_creatures.h), on made-up data.
#include "check.h"

#include "addon/hotd2/gallery_creatures.h"

#include <cmath>

using namespace hotd;
using namespace hotd::hotd2;

TEST(h2creatures, a_piece_is_moved_and_its_normal_turned)
{
    Model one;
    one.chunks.resize(1);
    one.chunks[0].strips.resize(1);
    one.chunks[0].strips[0].verts.push_back({{1, 0, 0, 1, 0, 0, 0.25f, 0.75f}});
    Model all;
    const Affine at{M3{{{0, -1, 0}, {1, 0, 0}, {0, 0, 1}}}, {10, 20, 30}};
    addPiece(all, one, at);
    addPiece(all, one, {});
    CHECK_EQ(all.chunks.size(), size_t(2));
    if (all.chunks.size() != 2) return;
    const float* v = all.chunks[0].strips[0].verts[0].v;
    CHECK(v[0] == 10 && v[1] == 21 && v[2] == 30);
    CHECK(v[3] == 0 && v[4] == 1 && v[5] == 0);
    CHECK(v[6] == 0.25f && v[7] == 0.75f);
    CHECK(all.chunks[1].strips[0].verts[0].v[0] == 1);
}

TEST(h2creatures, turned_about_the_upright_axis)
{
    std::vector<Pose> steps{{{1, {M3{}, {0, 2, 3}}}}};
    turnAll(steps, 180);
    const Affine& a = steps[0][0].at;
    CHECK(std::abs(a.t[0]) < 1e-9 && a.t[1] == 2 && std::abs(a.t[2] + 3) < 1e-9);
    CHECK(std::abs(a.m.m[0][0] + 1) < 1e-9 && a.m.m[1][1] == 1 && std::abs(a.m.m[2][2] + 1) < 1e-9);
}

TEST(h2creatures, one_center_for_all_steps)
{
    const V3 c = sharedCenter({{{0, 0, 0}, {2, 2, 2}}, {{4, -2, 0}}});
    CHECK(c[0] == 2 && c[1] == 0 && c[2] == 1);
    CHECK(sharedCenter({})[0] == 0);
}

TEST(h2creatures, the_item_section)
{
    Creature c{"beast", "Beast", "It bites.", {Pose{}, Pose{}}};
    CHECK_EQ(creatureSection(c), std::string("\r\n[item]\r\nname = Beast\r\ngroup = creature\r\nfile = items/beast_0.glb\r\n"
                                             "step = items/beast_1.glb\r\ntext = It bites.\r\n"));
}

TEST(h2creatures, the_frog_opens_its_mouth_and_shuts_it)
{
    std::vector<Pose> steps(8, Pose{{0xC77, {}}, {0xC73, {}}});
    croak(steps);
    CHECK_EQ(steps[0][0].model, uint32_t(0xC77));
    CHECK_EQ(steps[4][0].model, uint32_t(0xC91));
    CHECK_EQ(steps[1][0].model, steps[7][0].model);
    for (const Pose& p : steps) CHECK(p[0].model <= 0xC94 && p[1].model == 0xC73);
}

TEST(h2creatures, the_green_worm_is_the_next_models)
{
    std::vector<Pose> steps{{{5396, {}}, {5412, {}}}};
    greenWorm(steps);
    CHECK(steps[0][0].model == 5397 && steps[0][1].model == 5413);
}

TEST(h2creatures, the_owl_flaps)
{
    const std::vector<Pose> f = owlFlight(8);
    CHECK_EQ(f.size(), size_t(8));
    if (f.size() != 8) return;
    CHECK_EQ(f[0].size(), size_t(12));
    CHECK_EQ(f[0][6].model, uint32_t(0xCD9));
    CHECK_EQ(f[0][9].model, uint32_t(0xCD8));
    CHECK(std::abs(f[0][7].at.t[0] + f[0][10].at.t[0]) < 1e-6);   // the wings mirror each other
    CHECK(std::abs(f[0][7].at.t[1] - f[0][10].at.t[1]) < 1e-6);
    CHECK(std::abs(f[0][7].at.t[1] - f[4][7].at.t[1]) > 0.1 || std::abs(f[0][7].at.t[2] - f[4][7].at.t[2]) > 0.1);
}
