// HOTD2 add-on: civ_fit.h.
#include "addon/hotd2/civ_fit.h"

#include <algorithm>
#include <map>

namespace hotd::hotd2 {

namespace {

constexpr double kSize = 1.034, kNeck = 3.8;   // the rigs' size in the game; HOTD1's chest joint to head joint

// the node whose name ends in "_<part>" ("03_R_upperarm"); -1: none
int named(const CharacterModel& m, const std::string& part)
{
    for (size_t i = 0; i < m.nodes.size(); ++i) {
        const std::string& n = m.nodes[i].name;
        const size_t at = n.find('_');
        if (at != std::string::npos && n.compare(at + 1, std::string::npos, part) == 0) return int(i);
    }
    return -1;
}

} // namespace

bool fitCivilian(CharacterModel& model, double top, std::string& err)
{
    const int chest = named(model, "chest"), head = named(model, "head");
    const int arms[2] = {named(model, "R_upperarm"), named(model, "L_upperarm")};
    if (chest < 0 || head < 0 || arms[0] < 0 || arms[1] < 0 || model.world.size() != model.nodes.size()) {
        err = model.body + ": no chest, head and arms to fit";
        return false;
    }
    const std::vector<D3> old = model.world;
    const D3 c = old[size_t(chest)], h0 = old[size_t(head)];
    double highest = -1e30;
    auto each = [&](auto&& f) {
        for (Groups* g : {&model.parts, &model.belt, &model.gun})
            for (auto& group : *g)
                for (Triangle& t : group) f(t);
        for (Triangle& t : model.band) f(t);
        for (ExtraMesh& x : model.extra)
            for (auto& group : x.groups)
                for (Triangle& t : group) f(t);
    };
    each([&](Triangle& t) {
        for (const D3& p : t.p) highest = std::max(highest, p[1]);
    });
    const double sy = kNeck / kSize / (h0[1] - c[1]);
    const double hs = std::clamp((top - kNeck) / kSize / (highest - h0[1]), 0.8, 1.0);
    const D3 h1{h0[0], c[1] + (h0[1] - c[1]) * sy, h0[2]};
    std::map<int, double> lower;   // the arms' joints: moved with their shoulder
    for (const int arm : arms) {
        const double shift = (old[size_t(arm)][1] - c[1]) * (sy - 1);
        for (size_t i = 0; i < model.nodes.size(); ++i)
            for (int p = int(i); p >= 0; p = model.nodes[size_t(p)].parent)
                if (p == arm) lower[int(i)] = shift;
    }
    auto moved = [&](const D3& q, int joint) {
        D3 r = q;
        if (joint == head)
            for (size_t a = 0; a < 3; ++a) r[a] = h1[a] + hs * (q[a] - h0[a]);
        else if (const auto at = lower.find(joint); at != lower.end())
            r[1] += at->second;
        else if (joint == chest && q[1] > c[1])
            r[1] = c[1] + (q[1] - c[1]) * sy;
        return r;
    };
    each([&](Triangle& t) {
        for (size_t k = 0; k < 3; ++k) {
            const D3 a = moved(t.p[k], t.joint[k]), b = moved(t.p[k], t.joint2[k]);
            const double w = double(t.weight[k]);
            for (size_t i = 0; i < 3; ++i) t.p[k][i] = w * a[i] + (1 - w) * b[i];
        }
    });
    model.world[size_t(head)] = h1;
    for (const auto& [i, shift] : lower) model.world[size_t(i)][1] += shift;
    for (size_t i = 0; i < model.nodes.size(); ++i) {
        const int p = model.nodes[i].parent;
        if (p < 0 || (model.world[i] == old[i] && model.world[size_t(p)] == old[size_t(p)])) continue;
        for (size_t a = 0; a < 3; ++a) model.nodes[i].translation[a] = model.world[i][a] - model.world[size_t(p)][a];
    }
    return true;
}

} // namespace hotd::hotd2
