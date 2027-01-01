// HOTD2 add-on: the rest pose from a motion (rest_pose.h).
#include "addon/hotd2/rest_pose.h"

#include <vector>

namespace hotd::hotd2 {

namespace {

struct Quat {
    double x = 0, y = 0, z = 0, w = 1;
};
Quat mul(const Quat& a, const Quat& b)
{
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
Quat conj(const Quat& q) { return {-q.x, -q.y, -q.z, q.w}; }
D3 rotate(const Quat& q, const D3& v)
{
    const Quat r = mul(mul(q, {v[0], v[1], v[2], 0}), conj(q));
    return {r.x, r.y, r.z};
}

} // namespace

void restFromClip(CharacterModel& model, size_t first)
{
    const size_t N = model.nodes.size();
    if (model.clips.empty() || first >= N) return;
    std::vector<Quat> turn(N);   // every node's turn at the new rest, in the model
    for (const ClipChannel& ch : model.clips.front().channels)
        if (ch.rotation && size_t(ch.node) >= first && ch.values.size() >= 4)
            turn[size_t(ch.node)] = {ch.values[0], ch.values[1], ch.values[2], ch.values[3]};
    const std::vector<D3> before = model.world;
    for (size_t i = first; i < N; ++i) {
        const size_t p = size_t(model.nodes[i].parent);
        turn[i] = mul(turn[p], turn[i]);
        model.nodes[i].translation = rotate(turn[p], model.nodes[i].translation);
        for (int a = 0; a < 3; ++a) model.world[i][size_t(a)] = model.world[p][size_t(a)] + model.nodes[i].translation[size_t(a)];
    }

    auto move = [&](Triangle& t) {
        for (int k = 0; k < 3; ++k) {
            const size_t j = size_t(t.joint[k]);
            if (j < first) continue;
            D3 v;
            for (int a = 0; a < 3; ++a) v[size_t(a)] = t.p[size_t(k)][size_t(a)] - before[j][size_t(a)];
            v = rotate(turn[j], v);
            for (int a = 0; a < 3; ++a) t.p[size_t(k)][size_t(a)] = model.world[j][size_t(a)] + v[size_t(a)];
            t.n[size_t(k)] = rotate(turn[j], t.n[size_t(k)]);
        }
    };
    for (Groups* groups : {&model.parts, &model.belt})
        for (auto& group : *groups)
            for (Triangle& t : group) move(t);

    for (CharClip& c : model.clips)
        for (ClipChannel& ch : c.channels) {
            const size_t i = size_t(ch.node);
            if (i < first || !ch.rotation) continue;
            const Quat parent = turn[size_t(model.nodes[i].parent)], back = conj(turn[i]);
            for (size_t f = 0; 4 * f + 3 < ch.values.size(); ++f) {
                float* v = &ch.values[4 * f];
                const Quat q = mul(mul(parent, {v[0], v[1], v[2], v[3]}), back);
                v[0] = float(q.x), v[1] = float(q.y), v[2] = float(q.z), v[3] = float(q.w);
            }
        }
}

} // namespace hotd::hotd2
