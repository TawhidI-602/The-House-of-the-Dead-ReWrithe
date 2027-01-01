// HOTD2 add-on: Strength as Samson (samson_shape.h) and pack.ini's choice, on a made-up model
#include "check.h"

#include "addon/hotd2/pack_ini.h"
#include "addon/hotd2/samson_shape.h"

#include <cmath>
#include <string>

using namespace hotd::hotd2;

namespace {

// HOTD2's 16-joint skeleton: every bone one up from its parent, a triangle on every joint at the joint's place
CharacterModel skeleton()
{
    static constexpr int kParents[16] = {-1, 0, 1, 1, 3, 4, 1, 6, 7, 0, 9, 10, 11, 9, 13, 14};
    static constexpr const char* kNames[16] = {"root", "chest", "head", "R_upperarm", "R_forearm", "R_hand", "L_upperarm",
                                               "L_forearm", "L_hand", "hips", "R_thigh", "R_shin", "R_foot", "L_thigh",
                                               "L_shin", "L_foot"};
    CharacterModel m;
    m.body = "made_up";
    for (int i = 0; i < 16; ++i) {
        CharNode n;
        n.name = std::string(i < 10 ? "0" : "") + std::to_string(i) + "_" + kNames[i];
        n.parent = kParents[i];
        n.translation = {i == 0 ? 0.0 : 1.0, 4.0, 0.0};
        m.nodes.push_back(n);
        D3 w = n.translation;
        if (n.parent >= 0)
            for (size_t k = 0; k < 3; ++k) w[k] += m.world[size_t(n.parent)][k];
        m.world.push_back(w);
    }
    CharMaterial skin, saw;
    skin.name = "boss4_t1", saw.name = "boss4_t20";
    m.materials = {skin, saw};
    m.parts.resize(2);
    for (int i = 0; i < 16; ++i) {
        Triangle t{};
        for (size_t k = 0; k < 3; ++k) t.p[k] = m.world[size_t(i)], t.n[k] = {0, 0, 1}, t.joint[k] = i;
        m.parts[0].push_back(t);
    }
    Triangle blade{};
    for (size_t k = 0; k < 3; ++k) blade.p[k] = {m.world[5][0], m.world[5][1], m.world[5][2] + 10}, blade.joint[k] = 5;
    m.parts[1].push_back(blade);
    return m;
}

bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

} // namespace

TEST(hotd2, strength_is_shaped_as_samson)
{
    CharacterModel m = skeleton();
    const D3 chest = m.world[1], wrist = m.world[5];
    std::string err;
    CHECK(shapeSamson(m, err));
    CHECK(near(m.world[1][1], chest[1] + 2.6));
    CHECK(near(m.nodes[2].translation[1], 4 * 1.25 + 1.5));
    CHECK(near(m.nodes[9].translation[1], 4));   // the hips' side is as it was
    CHECK(near(m.world[2][1], chest[1] + 2.6 + 4 * 1.25 + 1.5));
    CHECK(near(m.parts[0][2].p[0][1], m.world[2][1]));
    // the blade: 10 ahead of the wrist, turned 30 degrees (down) and 0.64 as long, then the upper body's 1.25 and 2.6
    const double y = wrist[1] - 0.5 * 10 * 0.64;
    CHECK(near(m.parts[1][0].p[0][1], y + 0.25 * (y - chest[1]) + 2.6));
    CHECK_EQ(m.extra.size(), size_t(11));
    CHECK(m.extra[0].node == "stump_head");
    CharacterModel other = skeleton();
    other.materials[1].name = "boss4_t2";
    CHECK(!shapeSamson(other, err));   // no chainsaw: not Strength
}

TEST(hotd2, pack_ini_offers_strength_first_for_samson)
{
    const std::string both = packIni({"samson-strength", "samson-recap"});
    CHECK(both.find("[choice.samson]\nlabel = Samson\noptions = samson-strength, samson-recap, none\n"
                    "labels = Strength, Recap, HOTD1\ndefault = samson-strength\n") != std::string::npos);
    CHECK(both.find("order = samson-strength, samson-recap\n") != std::string::npos);
    CHECK(both.find("choices = samson\n") != std::string::npos);
    const std::string arcadeOnly = packIni({"samson-strength"});
    CHECK(arcadeOnly.find("options = samson-strength, none\n") != std::string::npos);
}
