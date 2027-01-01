// HOTD2 add-on: the civilians' height (civ_fit.h), on a made-up model
#include "check.h"

#include "addon/hotd2/civ_fit.h"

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

TEST(hotd2, a_civilians_head_comes_down_to_hotd1s)
{
    CharacterModel m = skeleton();
    // the chest's joint at 8, the head's 4 over it; the highest corner is the arms' or the blade's
    const D3 chest = m.world[1], head = m.world[2], hips = m.world[9], foot = m.world[12];
    std::string err;
    CHECK(fitCivilian(m, 4.93, err));
    CHECK(near(m.world[2][1], chest[1] + 3.8 / 1.034));
    CHECK(near(m.nodes[2].translation[1], 3.8 / 1.034));
    CHECK(near(m.parts[0][2].p[0][1], m.world[2][1]));       // the head's corners go with its joint
    CHECK(near(m.world[3][1] - head[1], 3.8 / 1.034 - 4));   // the shoulders down as far as the chest there
    CHECK(near(m.world[5][1] - head[1] - 8, 3.8 / 1.034 - 4));
    CHECK(near(m.world[9][1], hips[1]));
    CHECK(near(m.parts[0][12].p[0][1], foot[1]));           // a foot stays
}
