// Judgment, HOTD2's Chapter 1 boss (addon/hotd2/judgment.h): the hung wing tree, its motion, the idle clips
#include "check.h"

#include "addon/hotd2/judgment.h"
#include "addon/hotd2/rest_pose.h"
#include "assets/model_import.h"
#include "game/h2idle.h"

#include <cmath>
#include <vector>

using namespace hotd;
using namespace hotd::hotd2;

TEST(judgment, the_wings_hang_on_the_chest)
{
    std::vector<SkelNode> body(3), wing(3);
    body[1].parent = 0, body[1].slot = 1, body[2].parent = 1, body[2].slot = 2;
    wing[1].parent = 0, wing[1].slot = 1, wing[2].parent = 1, wing[2].slot = 2;
    hangTree(body, wing, 1, 16);
    CHECK_EQ(body.size(), size_t(6));
    CHECK_EQ(body[3].parent, 1);
    CHECK_EQ(body[4].parent, 3);
    CHECK_EQ(body[5].parent, 4);
    CHECK_EQ(body[3].slot, 16);
    CHECK_EQ(body[5].slot, 18);
}

TEST(judgment, the_flap_goes_round_and_the_root_is_lifted)
{
    Motion body, flap;
    body.frames = 3, body.nodes = 1, body.root = {0, 1, 0, 0, 2, 0, 0, 3, 0}, body.rot = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    flap.frames = 2, flap.nodes = 1, flap.rot = {10, 11, 12, 13, 14, 15};
    hangMotion(body, &flap, 1, 8.0f);
    CHECK_EQ(body.nodes, 2);
    CHECK(body.rot == (std::vector<int16_t>{1, 2, 3, 10, 11, 12, 4, 5, 6, 13, 14, 15, 7, 8, 9, 10, 11, 12}));
    CHECK(body.root == (std::vector<float>{0, 9, 0, 0, 10, 0, 0, 11, 0}));
}

TEST(judgment, a_missing_flap_leaves_the_wings_at_rest)
{
    Motion body;
    body.frames = 1, body.nodes = 1, body.root = {0, 0, 0}, body.rot = {1, 2, 3};
    hangMotion(body, nullptr, 2, 0.0f);
    CHECK_EQ(body.nodes, 3);
    CHECK(body.rot == (std::vector<int16_t>{1, 2, 3, 0, 0, 0, 0, 0, 0}));
}

TEST(judgment, each_stands_in_its_idle)
{
    for (const auto& [rig, clip] : {std::pair{"rig/boss1q.glb", "boss1_14_m907"}, std::pair{"rig/boss1z.glb", "boss1_35_m1043"}}) {
        ImportSkin s;
        for (const char* n : {"boss1_06_m899", "boss1_14_m907", "boss1_35_m1043"}) s.clips.push_back({n, 1.0f, {}});
        CHECK(game::h2IdleFirst(s, rig));
        CHECK_EQ(s.clips.front().name, std::string(clip));
    }
}

TEST(judgment, a_wings_rest_is_its_first_frame_and_clips_look_the_same)
{
    CharacterModel m;
    m.nodes.resize(2);
    m.nodes[1].parent = 0, m.nodes[1].translation = {2, 0, 0};
    m.world = {D3{0, 0, 0}, D3{2, 0, 0}};
    Triangle t{};
    for (int k = 0; k < 3; ++k) t.p[size_t(k)] = {3, 0, 0}, t.n[size_t(k)] = {1, 0, 0}, t.joint[k] = 1;
    m.parts = {{t}};
    CharClip c;
    c.frames = 1, c.channels = {{1, true, {0, 1, 0, 0}}};   // a half turn about Y
    m.clips = {c};
    restFromClip(m, 1);
    CHECK(std::fabs(m.parts[0][0].p[0][0] - 1.0) < 1e-6);   // (its corner now beyond the joint, the other way)
    CHECK(std::fabs(m.parts[0][0].n[0][0] + 1.0) < 1e-6);
    CHECK(std::fabs(m.world[1][0] - 2.0) < 1e-6);
    CHECK(std::fabs(std::fabs(m.clips[0].channels[0].values[3]) - 1.0f) < 1e-6f);   // no turn left in the clip
}
