// HOTD2 add-on: Lance in Chapter 2's water tank (tank_figure.h). Every limb points the way HOTD1's figure's does: the
// ways are read off its model once (its 17 pieces' joints), the joints' lengths are Lance's own. Our own code.
#include "addon/hotd2/tank_figure.h"

#include "addon/hotd2/still_figure.h"

#include <algorithm>
#include <cmath>

namespace hotd::hotd2 {

namespace {

constexpr uint32_t kFigure = 0x1478;
// a standing frame to start from: only its bones' ways are used
constexpr const char* kFamily = "zom";
constexpr int kPlace = 82;
constexpr size_t kFrame = 7;
constexpr double kHeadDown = 38;   // degrees: it looks down

// HOTD2's humanoid nodes (part_fit.h hotd2Role)
enum Node { kRoot = 0, kChestN = 1, kHeadN = 2, kArmR = 3, kArmL = 6, kHipsN = 9, kLegR = 10, kLegL = 13, kNodes = 16 };
// the figure's right limbs, from each joint to the next (a hand's: to its middle, a foot's: to its toes): out to the side, up,
// ahead; the left ones are their mirror
struct Way {
    int right, left, next;   // (next: the right joint's child, -1 the end)
    double side, up, ahead;
};
constexpr Way kWays[] = {
    {3, 6, 4, .26, -.87, -.42},  {4, 7, 5, .2, -.96, .22},      {5, 8, -1, .11, -.99, -.05},    // arm, forearm, hand
    {10, 13, 11, .13, -.99, .09}, {11, 14, 12, .01, -.96, -.27}, {12, 15, -1, .22, -.72, .66},   // thigh, shin, foot
};

V3 unit(const V3& v) { return (1.0 / std::max(length(v), 1e-9)) * v; }

M3 turn(const V3& axis, double angle)   // (axis: unit)
{
    const M3 k{{{0, -axis[2], axis[1]}, {axis[2], 0, -axis[0]}, {-axis[1], axis[0], 0}}};
    const M3 kk = k * k;
    M3 r;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) r.m[i][j] += std::sin(angle) * k.m[i][j] + (1 - std::cos(angle)) * kk.m[i][j];
    return r;
}

M3 onto(const V3& from, const V3& to)   // the shortest turn
{
    const V3 a = unit(from), b = unit(to), c = cross(a, b);
    const double s = length(c);
    return s < 1e-9 ? M3{} : turn((1.0 / s) * c, std::atan2(s, dot(a, b)));
}

// the corners a node carries alone, from its joint, in the pose
std::vector<V3> corners(const CharacterModel& model, const std::vector<Affine>& world, int node)
{
    std::vector<V3> out;
    const V3 rest{model.world[size_t(node)][0], model.world[size_t(node)][1], model.world[size_t(node)][2]};
    for (const auto* groups : {&model.parts, &model.belt})
        for (const auto& tris : *groups)
            for (const Triangle& t : tris)
                for (int k = 0; k < 3; ++k)
                    if (t.joint[k] == node && t.weight[k] > 0.9f)
                        out.push_back(world[size_t(node)].m * (V3{t.p[size_t(k)][0], t.p[size_t(k)][1], t.p[size_t(k)][2]} - rest));
    return out;
}
V3 middle(const std::vector<V3>& v)
{
    V3 c{0, 0, 0};
    for (const V3& p : v) c = c + p;
    return (1.0 / double(std::max<size_t>(v.size(), 1))) * c;
}
V3 toes(std::vector<V3> v, const V3& ahead)   // the middle of the foremost tenth
{
    std::sort(v.begin(), v.end(), [&](const V3& a, const V3& b) { return dot(a, ahead) > dot(b, ahead); });
    v.resize(std::max<size_t>(v.size() / 10, 1));
    return middle(v);
}

struct Box {
    V3 lo{1e300, 1e300, 1e300}, hi{-1e300, -1e300, -1e300};
    void add(const V3& v)
    {
        for (size_t i = 0; i < 3; ++i) lo[i] = std::min(lo[i], v[i]), hi[i] = std::max(hi[i], v[i]);
    }
};

} // namespace

bool tankFigure(const CharacterModel& lance, Hotd1Data& h1, const std::filesystem::path& root, std::string& ini, std::string& err)
{
    const H1Model* figure = h1.model(kFigure);
    if (!figure || figure->tris.empty()) {
        err = "HOTD1's figure in the tank cannot be read";
        return false;
    }
    const auto clip = std::find_if(lance.clips.begin(), lance.clips.end(), [](const CharClip& c) { return c.family == kFamily && c.place == kPlace; });
    if (clip == lance.clips.end() || lance.nodes.size() < size_t(kNodes)) {
        err = lance.body + " cannot stand in the tank";
        return false;
    }
    std::vector<Affine> local = clipLocals(lance, *clip, kFrame);
    const std::vector<Affine> base = worldOf(lance, local);
    const auto at = [&](int n) { return base[size_t(n)].t; };
    const V3 up{0, 1, 0};
    const std::vector<V3> footR = corners(lance, base, 12), footL = corners(lance, base, 15);
    if (footR.empty() || footL.empty()) {
        err = lance.body + " has no feet";
        return false;
    }
    V3 ahead = middle(footR) + middle(footL);
    ahead[1] = 0, ahead = unit(ahead);
    const V3 side = unit(cross(up, ahead));
    const double right = dot(at(kArmR) - at(kArmL), side) < 0 ? -1 : 1;   // which side his right is on

    std::vector<M3> r(lance.nodes.size());
    for (size_t i = 0; i < r.size(); ++i) r[i] = base[i].m;
    // the trunk upright, its shoulders and hips square to the front
    const M3 upright = onto(0.5 * (at(kArmR) + at(kArmL)) - at(kHipsN), up + 0.06 * ahead);
    for (int n : {int(kRoot), int(kChestN), int(kHipsN)}) r[size_t(n)] = upright * r[size_t(n)];
    const auto square = [&](int n, int a, int b) {
        V3 v = upright * (at(a) - at(b));
        v[1] = 0;
        r[size_t(n)] = onto(v, right * side) * r[size_t(n)];
    };
    square(kChestN, kArmR, kArmL);
    square(kHipsN, kLegR, kLegL);
    r[kHeadN] = turn(side, kHeadDown * 3.14159265358979323846 / 180) * onto(middle(corners(lance, base, kHeadN)), up) * r[kHeadN];
    for (const Way& w : kWays)
        for (const bool left : {false, true}) {
            const int n = left ? w.left : w.right;
            const V3 now = w.next >= 0 ? at(left ? w.next + 3 : w.next) - at(n)
                           : n == 12 || n == 15 ? toes(corners(lance, base, n), ahead) : middle(corners(lance, base, n));
            const V3 want = ((left ? -right : right) * w.side) * side + w.up * up + w.ahead * ahead;
            r[size_t(n)] = onto(now, want) * r[size_t(n)];
        }
    for (int n : {int(kArmR), int(kArmL)})   // (the shoulders where the body has them: the clip moves them)
        local[size_t(n)].t = {lance.nodes[size_t(n)].translation[0], lance.nodes[size_t(n)].translation[1], lance.nodes[size_t(n)].translation[2]};
    for (size_t i = 0; i < local.size(); ++i) {
        const int p = lance.nodes[i].parent;
        if (i < size_t(kNodes)) local[i].m = p >= 0 ? transpose(r[size_t(p)]) * r[i] : r[i];
    }
    std::vector<StillPrim> prims = skinned(lance, worldOf(lance, local));

    // facing HOTD1's front (+z), as tall as the figure and where it is
    const double yaw = std::atan2(ahead[0], ahead[2]);   // (mirrored: x turned round)
    const double c = std::cos(yaw), s = std::sin(yaw);
    const M3 face{{{c, 0, s}, {0, 1, 0}, {-s, 0, c}}};
    Box was, is;
    for (const H1Triangle& t : figure->tris)
        for (const auto& p : t.p) was.add({p[0], p[1], p[2]});
    for (StillPrim& p : prims) {
        for (V3& v : p.p) v = face * v, is.add(v);
        for (V3& v : p.n) v = unit(face * v);
    }
    const double k = (was.hi[1] - was.lo[1]) / std::max(is.hi[1] - is.lo[1], 1e-6);
    const V3 from{(is.lo[0] + is.hi[0]) / 2, is.lo[1], (is.lo[2] + is.hi[2]) / 2}, to{(was.lo[0] + was.hi[0]) / 2, was.lo[1], (was.lo[2] + was.hi[2]) / 2};
    for (StillPrim& p : prims)
        for (V3& v : p.p) v = k * (v - from) + to;
    std::error_code ec;
    std::filesystem::create_directories(root / "models", ec);
    if (!writeStill(lance, prims, {}, "tank_1478", root / "models" / "tank_1478_lance.glb", err)) return false;
    ini += "\r\n[model]\r\n; HOTD1's still figure in Chapter 2's water tank <- HOTD2 " + lance.body +
           " in its pose\r\nid = 1478\r\nfile = models\\tank_1478_lance.glb\r\n";
    return true;
}

} // namespace hotd::hotd2
