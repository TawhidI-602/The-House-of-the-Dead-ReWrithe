// HOTD2 add-on: samson_shape.h.
#include "addon/hotd2/samson_shape.h"

#include <cmath>
#include <set>

namespace hotd::hotd2 {

namespace {

constexpr int kChest = 1, kHead = 2, kWristR = 5;   // the skeleton's nodes (HOTD2's humanoids)
constexpr double kSawDegrees = 30.0, kSawSize = 0.64, kUpper = 1.25, kChestUp = 2.6, kHeadUp = 1.5;
// the chainsaw's pictures in boss4.bin (the hand it is in has others)
constexpr const char* kSaw[] = {"boss4_t20", "boss4_t21", "boss4_t22", "boss4_t23", "boss4_t24", "boss4_t25", "boss4_t26"};

bool under(const CharacterModel& m, int node, int top)
{
    for (int p = node; p >= 0; p = m.nodes[size_t(p)].parent)
        if (p == top) return true;
    return false;
}

} // namespace

bool shapeSamson(CharacterModel& model, std::string& err)
{
    const size_t N = model.nodes.size();
    if (N != 16 || model.world.size() != N || model.parts.empty()) {
        err = model.body + ": not Strength's skeleton";
        return false;
    }
    auto each = [&](auto&& f) {
        for (Groups* g : {&model.parts, &model.belt, &model.gun})
            for (size_t m = 0; m < g->size(); ++m)
                for (Triangle& t : (*g)[m]) f(t, m);
    };

    // the saw, about the wrist's rest place
    const D3 w = model.world[kWristR];
    const double a = kSawDegrees * 3.14159265358979323846 / 180.0, cs = std::cos(a), sn = std::sin(a);
    auto turn = [&](const D3& q) { return D3{q[0], cs * q[1] - sn * q[2], sn * q[1] + cs * q[2]}; };
    int saws = 0;
    for (size_t m = 0; m < model.parts.size() && m < model.materials.size(); ++m) {
        bool saw = false;
        for (const char* name : kSaw) saw = saw || model.materials[m].name == name;
        if (!saw) continue;
        for (Triangle& t : model.parts[m])
            for (size_t k = 0; k < 3; ++k) {
                const D3 r = turn({t.p[k][0] - w[0], t.p[k][1] - w[1], t.p[k][2] - w[2]});
                for (size_t i = 0; i < 3; ++i) t.p[k][i] = r[i] * kSawSize + w[i];
                t.n[k] = turn(t.n[k]);
                ++saws;
            }
    }
    if (!saws) {
        err = model.body + ": no chainsaw pictures";
        return false;
    }

    // the upper body larger about the chest's joint: each corner by the share of its joints that hang on the chest
    const D3 c = model.world[kChest];
    each([&](Triangle& t, size_t) {
        for (size_t k = 0; k < 3; ++k) {
            const double share = (under(model, t.joint[k], kChest) ? double(t.weight[k]) : 0.0) +
                                 (under(model, t.joint2[k], kChest) ? 1.0 - double(t.weight[k]) : 0.0);
            for (size_t i = 0; i < 3; ++i) t.p[k][i] += share * (kUpper - 1) * (t.p[k][i] - c[i]);
        }
    });
    for (size_t i = 0; i < N; ++i)
        if (int(i) != kChest && under(model, int(i), kChest))
            for (double& v : model.nodes[i].translation) v *= kUpper;

    // raised
    each([&](Triangle& t, size_t) {
        for (size_t k = 0; k < 3; ++k) {
            auto up = [&](int j) {
                return (under(model, j, kChest) ? kChestUp : 0.0) + (under(model, j, kHead) ? kHeadUp : 0.0);
            };
            t.p[k][1] += double(t.weight[k]) * up(t.joint[k]) + (1.0 - double(t.weight[k])) * up(t.joint2[k]);
        }
    });
    model.nodes[kChest].translation[1] += kChestUp;
    model.nodes[kHead].translation[1] += kHeadUp;
    // the rest places again (parents come first)
    for (size_t i = 0; i < N; ++i) {
        const int p = model.nodes[i].parent;
        if (p < 0) continue;
        if (under(model, int(i), kChest))
            for (size_t k = 0; k < 3; ++k) model.world[i][k] = model.world[size_t(p)][k] + model.nodes[i].translation[k];
    }

    Triangle stump;
    for (size_t k = 0; k < 3; ++k) {
        stump.p[k] = {0, 30 + kChestUp, 0}, stump.n[k] = {0, 0, 1}, stump.uv[k][0] = stump.uv[k][1] = 0;
        stump.joint[k] = kChest;
    }
    for (const char* role : {"head", "upperarm_l", "upperarm_r", "forearm_l", "forearm_r", "hand_l", "hand_r", "thigh_l",
                             "thigh_r", "shin_l", "shin_r"}) {
        const std::string name = std::string("stump_") + role;
        model.extra.push_back({name, name, Groups{{stump}}});
    }
    return true;
}

} // namespace hotd::hotd2
