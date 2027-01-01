// HOTD2 add-on: the standing rest of the recap's bodies (rebind.h).
#include "addon/hotd2/rebind.h"

#include "addon/hotd2/cancel.h"

#include <cmath>

namespace hotd::hotd2 {

namespace {

// a rigid place: rotation (rows) and translation
struct Pose {
    double r[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    D3 p{0, 0, 0};
};
D3 turned(const Pose& m, const D3& v)
{
    D3 o{};
    for (int i = 0; i < 3; ++i) o[size_t(i)] = m.r[i][0] * v[0] + m.r[i][1] * v[1] + m.r[i][2] * v[2];
    return o;
}
Pose local(const std::array<double, 4>& q, const D3& t)
{
    const double x = q[0], y = q[1], z = q[2], w = q[3];
    Pose m;
    const double r[3][3] = {{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)},
                            {2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)},
                            {2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)}};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) m.r[i][j] = r[i][j];
    m.p = t;
    return m;
}
Pose then(const Pose& parent, const Pose& child)
{
    Pose o;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            o.r[i][j] = parent.r[i][0] * child.r[0][j] + parent.r[i][1] * child.r[1][j] + parent.r[i][2] * child.r[2][j];
    const D3 t = turned(parent, child.p);
    for (int i = 0; i < 3; ++i) o.p[size_t(i)] = t[size_t(i)] + parent.p[size_t(i)];
    return o;
}
std::vector<Pose> posed(const CharacterModel& model, const std::vector<std::array<double, 4>>& turns)
{
    const size_t N = model.nodes.size();
    std::vector<Pose> out(N);
    std::vector<char> done(N, 0);
    auto get = [&](auto&& self, size_t i) -> const Pose& {
        if (!done[i]) {
            const Pose own = local(turns[i], model.nodes[i].translation);
            const int p = model.nodes[i].parent;
            out[i] = p >= 0 ? then(self(self, size_t(p)), own) : own;
            done[i] = 1;
        }
        return out[i];
    };
    for (size_t i = 0; i < N; ++i) get(get, i);
    return out;
}

double dot(const D3& a, const D3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
double norm(const D3& a) { return std::sqrt(dot(a, a)); }
D3 minus(const D3& a, const D3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
D3 scaled(const D3& a, double k) { return {a[0] * k, a[1] * k, a[2] * k}; }

double standingScore(const std::vector<Pose>& w, const Standing& s)
{
    auto p = [&](int i) { return w[size_t(i)].p; };
    D3 up = minus(p(s.head), p(s.hips));
    up = scaled(up, 1 / norm(up));
    double score = 0;
    for (const auto& leg : s.legs) {   // along the body, knees straight
        const D3 d = minus(p(leg[2]), p(leg[0]));
        const double whole = norm(minus(p(leg[1]), p(leg[0]))) + norm(minus(p(leg[2]), p(leg[1])));
        score += -dot(scaled(d, 1 / norm(d)), up) + norm(d) / whole;
    }
    score += std::fabs(up[1]);   // an upright body (Y up)
    for (const auto& arm : s.arms) {   // arms hanging
        const D3 d = minus(p(arm[1]), p(arm[0]));
        score += -dot(scaled(d, 1 / norm(d)), up);
    }
    if (s.arms.size() == 2) {   // the shoulders square over the hips
        D3 sh = minus(p(s.arms[0][0]), p(s.arms[1][0])), hp = minus(p(s.legs[0][0]), p(s.legs[1][0]));
        sh = minus(sh, scaled(up, dot(sh, up))), hp = minus(hp, scaled(up, dot(hp, up)));
        score += 2 * dot(sh, hp) / std::max(norm(sh) * norm(hp), 1e-9);
    }
    return score;
}

// the inverse of a rigid place as a column-major 4 x 4
std::array<float, 16> inverseMatrix(const Pose& m)
{
    std::array<float, 16> out{};
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) out[size_t(4 * j + i)] = float(m.r[j][i]);
        out[size_t(12 + i)] = float(-(m.r[0][i] * m.p[0] + m.r[1][i] * m.p[1] + m.r[2][i] * m.p[2]));
    }
    out[15] = 1;
    return out;
}

} // namespace

bool rebindStanding(CharacterModel& model, const Standing& s, std::string& err)
{
    const size_t N = model.nodes.size();
    auto inside = [&](int i) { return i >= 0 && size_t(i) < N; };
    bool fits = inside(s.hips) && inside(s.chest) && inside(s.head) && !model.clips.empty();
    for (const auto& leg : s.legs) fits = fits && inside(leg[0]) && inside(leg[1]) && inside(leg[2]);
    for (const auto& arm : s.arms) fits = fits && inside(arm[0]) && inside(arm[1]);
    if (!fits) {
        err = model.body + ": no standing pose can be told (nodes or clips missing)";
        return false;
    }
    std::vector<std::array<double, 4>> rest(N), best, turns(N);
    for (size_t i = 0; i < N; ++i) rest[i] = model.nodes[i].rotation;
    double bestScore = 0;
    for (const CharClip& c : model.clips) {
        checkCancel();
        for (size_t f = 0; f < size_t(c.frames); ++f) {
            turns = rest;
            bool any = false;
            for (const ClipChannel& ch : c.channels)
                if (ch.rotation && inside(ch.node) && 4 * f + 3 < ch.values.size()) {
                    turns[size_t(ch.node)] = {ch.values[4 * f], ch.values[4 * f + 1], ch.values[4 * f + 2], ch.values[4 * f + 3]};
                    any = true;
                }
            if (!any) continue;
            const double score = standingScore(posed(model, turns), s);
            if (best.empty() || score > bestScore) bestScore = score, best = turns;
        }
    }
    if (best.empty()) {
        err = model.body + ": no clip to stand in";
        return false;
    }
    const std::vector<Pose> from = posed(model, rest), to = posed(model, best);
    // each joint's move: out of the old bind place into the new one
    std::vector<Pose> move(N);
    for (size_t k = 0; k < N; ++k) {
        Pose back;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) back.r[i][j] = from[k].r[j][i];
        const D3 o = turned(back, from[k].p);
        back.p = {-o[0], -o[1], -o[2]};
        move[k] = then(to[k], back);
    }
    auto pose = [&](Groups& groups) {
        for (auto& group : groups)
            for (Triangle& t : group)
                for (int c = 0; c < 3; ++c) {
                    D3 p{0, 0, 0}, n{0, 0, 0};
                    const int joint[2] = {t.joint[c], t.joint2[c]};
                    const double weight[2] = {double(t.weight[c]), 1.0 - double(t.weight[c])};
                    for (int w = 0; w < 2; ++w) {
                        if (weight[w] <= 0 || !inside(joint[w])) continue;
                        const Pose& m = move[size_t(joint[w])];
                        const D3 q = turned(m, t.p[size_t(c)]), r = turned(m, t.n[size_t(c)]);
                        for (int a = 0; a < 3; ++a) p[size_t(a)] += weight[w] * (q[size_t(a)] + m.p[size_t(a)]), n[size_t(a)] += weight[w] * r[size_t(a)];
                    }
                    const double l = std::max(norm(n), 1e-12);
                    t.p[size_t(c)] = p, t.n[size_t(c)] = scaled(n, 1 / l);
                }
    };
    pose(model.parts), pose(model.belt), pose(model.gun);
    model.bind.clear();
    for (size_t i = 0; i < N; ++i) {
        model.nodes[i].rotation = best[i];
        model.world[i] = to[i].p;
        model.bind.push_back(inverseMatrix(to[i]));
    }
    return true;
}

void moveJoint(CharacterModel& model, int node, double dy)
{
    if (node < 0 || size_t(node) >= model.nodes.size() || model.bind.size() != model.nodes.size()) return;
    std::vector<std::array<double, 4>> turns;
    for (const CharNode& n : model.nodes) turns.push_back(n.rotation);
    const std::vector<Pose> w = posed(model, turns);
    Pose moved = w[size_t(node)];
    moved.p[1] += dy;
    const int parent = model.nodes[size_t(node)].parent;
    const Pose up = parent >= 0 ? w[size_t(parent)] : Pose{};
    const D3 d = minus(moved.p, up.p);
    D3 own{};
    for (int i = 0; i < 3; ++i) own[size_t(i)] = up.r[0][i] * d[0] + up.r[1][i] * d[1] + up.r[2][i] * d[2];
    model.nodes[size_t(node)].translation = own;
    model.world[size_t(node)] = moved.p;
    model.bind[size_t(node)] = inverseMatrix(moved);
}

bool standRecapBody(CharacterModel& model, std::string& err)
{
    const Standing players{9, 1, 2, {{{10, 11, 12}, {13, 14, 15}}}, {{3, 5}, {6, 8}}};
    const Standing curien{1, 12, 13, {{{4, 5, 6}, {8, 9, 10}}}, {{14, 16}, {17, 19}}};
    const Standing samson{9, 1, 2, {{{10, 11, 12}, {14, 15, 16}}}, {{3, 5}, {6, 8}}};
    const std::string& b = model.body;
    const bool player = b == "logan_hod1" || b == "hou_hod1";
    if (!player && b != "curien" && b != "samson") return true;
    if (!rebindStanding(model, player ? players : b == "curien" ? curien : samson, err)) return false;
    if (player) moveJoint(model, 2, -0.55);
    return true;
}

} // namespace hotd::hotd2
