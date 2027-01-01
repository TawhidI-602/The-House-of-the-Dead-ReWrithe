// HOTD2 add-on: part fitting (part_fit.h). Our own code.
#include "addon/hotd2/part_fit.h"
#include "addon/hotd2/cancel.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace hotd::hotd2 {

V3 operator+(const V3& a, const V3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 operator-(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 operator*(double s, const V3& a) { return {s * a[0], s * a[1], s * a[2]}; }
V3 operator*(const M3& a, const V3& b)
{
    V3 r;
    for (int i = 0; i < 3; ++i) r[size_t(i)] = a.m[i][0] * b[0] + a.m[i][1] * b[1] + a.m[i][2] * b[2];
    return r;
}
M3 operator*(const M3& a, const M3& b)
{
    M3 r;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
    return r;
}
M3 transpose(const M3& a)
{
    M3 r;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) r.m[i][j] = a.m[j][i];
    return r;
}
double det(const M3& a)
{
    return a.m[0][0] * (a.m[1][1] * a.m[2][2] - a.m[1][2] * a.m[2][1]) - a.m[0][1] * (a.m[1][0] * a.m[2][2] - a.m[1][2] * a.m[2][0]) +
           a.m[0][2] * (a.m[1][0] * a.m[2][1] - a.m[1][1] * a.m[2][0]);
}
M3 inverse(const M3& a)
{
    M3 r;
    const double d = det(a);
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            const int i1 = (i + 1) % 3, i2 = (i + 2) % 3, j1 = (j + 1) % 3, j2 = (j + 2) % 3;
            r.m[j][i] = (a.m[i1][j1] * a.m[i2][j2] - a.m[i1][j2] * a.m[i2][j1]) / d;
        }
    return r;
}
double dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 cross(const V3& a, const V3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
double length(const V3& a) { return std::sqrt(dot(a, a)); }

void symmetricEigen(const M3& of, double value[3], M3& e)
{
    M3 a = of;
    e = M3{};
    for (int sweep = 0; sweep < 32; ++sweep)
        for (int p = 0; p < 2; ++p)
            for (int q = p + 1; q < 3; ++q) {
                if (std::fabs(a.m[p][q]) < 1e-15) continue;
                const double th = 0.5 * std::atan2(2 * a.m[p][q], a.m[q][q] - a.m[p][p]);
                M3 g;
                g.m[p][p] = g.m[q][q] = std::cos(th), g.m[p][q] = std::sin(th), g.m[q][p] = -std::sin(th);
                a = transpose(g) * a * g;
                e = e * g;
            }
    for (int i = 0; i < 3; ++i) value[i] = a.m[i][i];
}

namespace {

// hotd1skel.py's numbers are the addresses in THOTD.EXE, whose tables start 6 entries after the arcade's
constexpr int kShift = 6;

const char* const kRoleNames[kRoles] = {"chest", "hips", "head", "upperarm_l", "upperarm_r", "forearm_l", "forearm_r",
                                        "hand_l", "hand_r", "thigh_l", "thigh_r", "shin_l", "shin_r", "foot_l", "foot_r"};

M3 columns(const V3& a, const V3& b, const V3& c)
{
    M3 r;
    for (int i = 0; i < 3; ++i) r.m[i][0] = a[size_t(i)], r.m[i][1] = b[size_t(i)], r.m[i][2] = c[size_t(i)];
    return r;
}

M3 rot(int axis, int units)
{
    const double a = double(units) * 2 * 3.141592653589793 / 65536.0, c = std::cos(a), s = std::sin(a);
    M3 r;
    const int i = (axis + 1) % 3, j = (axis + 2) % 3;
    r.m[i][i] = c, r.m[i][j] = -s, r.m[j][i] = s, r.m[j][j] = c;
    return r;
}

std::vector<Frame3> pose(const std::vector<H1Node>& nodes, const std::vector<std::array<int16_t, 3>>& angles)
{
    std::vector<Frame3> out(nodes.size());
    for (size_t i = 0; i < nodes.size(); ++i) {
        const H1Node& n = nodes[i];
        const Frame3 base = n.parent < 0 ? Frame3{} : out[size_t(n.parent)];
        const std::array<int16_t, 3> a = size_t(n.joint) < angles.size() ? angles[size_t(n.joint)] : std::array<int16_t, 3>{0, 0, 0};
        out[i].p = base.p + base.r * V3{double(n.offset[0]), double(n.offset[1]), double(-n.offset[2])};
        out[i].r = base.r * (rot(2, -int(a[2])) * rot(1, a[1]) * rot(0, a[0]));
    }
    return out;
}

V3 unit(const V3& a, double floor = 1e-12) { return (1.0 / std::max(length(a), floor)) * a; }

M3 rotationBetween(V3 a, V3 b)
{
    a = unit(a), b = unit(b);
    const V3 v = cross(a, b);
    const double c = dot(a, b);
    M3 r;
    if (c < -0.999999) {
        const V3 axis = unit(std::fabs(a[0]) < 0.9 ? cross(a, {1, 0, 0}) : cross(a, {0, 1, 0}), 0);
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) r.m[i][j] = 2 * axis[size_t(i)] * axis[size_t(j)] - (i == j ? 1 : 0);
        return r;
    }
    M3 vx;
    const double k[3][3] = {{0, -v[2], v[1]}, {v[2], 0, -v[0]}, {-v[1], v[0], 0}};
    std::memcpy(vx.m, k, sizeof k);
    const M3 sq = vx * vx;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) r.m[i][j] = (i == j ? 1 : 0) + vx.m[i][j] + sq.m[i][j] / (1 + c);
    return r;
}

V3 mean(const std::vector<V3>& v)
{
    V3 s{0, 0, 0};
    for (const V3& p : v) s = s + p;
    return (1.0 / double(v.size())) * s;
}

// the long axis of a point cloud (largest eigenvector of the covariance, Jacobi), pointing away from the origin
V3 longAxis(const std::vector<V3>& v)
{
    const V3 c = mean(v);
    M3 a;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            a.m[i][j] = 0;
            for (const V3& p : v) a.m[i][j] += (p[size_t(i)] - c[size_t(i)]) * (p[size_t(j)] - c[size_t(j)]);
        }
    double value[3];
    M3 e;
    symmetricEigen(a, value, e);
    int best = 0;
    for (int i = 1; i < 3; ++i)
        if (value[i] > value[best]) best = i;
    V3 axis{e.m[0][best], e.m[1][best], e.m[2][best]};
    return dot(axis, c) >= 0 ? axis : -1.0 * axis;
}

bool footRotation(const Frame3& f, const V3* toe, const std::vector<V3>& dst, M3& out)
{
    const V3 up{-1, 0, 0};
    const V3 d = toe ? transpose(f.r) * (*toe - f.p) : mean(dst);
    V3 fwd = d - dot(d, up) * up;
    if (length(fwd) < 1e-6) return false;
    fwd = unit(fwd);
    out = columns(-1.0 * cross(up, fwd), up, fwd);
    return true;
}

const Role kScaleBones[][2] = {{kChest, kHead}, {kThighL, kShinL}, {kShinL, kFootL}, {kThighR, kShinR}, {kShinR, kFootR},
                               {kUpperArmL, kForearmL}, {kUpperArmR, kForearmR}, {kForearmL, kHandL}, {kForearmR, kHandR},
                               {kHips, kThighL}, {kHips, kThighR}};

Role limbChild(Role r)
{
    switch (r) {
    case kUpperArmL: return kForearmL;
    case kForearmL: return kHandL;
    case kUpperArmR: return kForearmR;
    case kForearmR: return kHandR;
    case kThighL: return kShinL;
    case kShinL: return kFootL;
    case kThighR: return kShinR;
    case kShinR: return kFootR;
    default: return kRoles;
    }
}

} // namespace

Role hotd2Role(int node)
{
    static const Role kByNode[16] = {kRoles, kChest, kHead, kUpperArmR, kForearmR, kHandR, kUpperArmL, kForearmL,
                                     kHandL, kHips, kThighR, kShinR, kFootR, kThighL, kShinL, kFootL};
    return node >= 0 && node < 16 ? kByNode[node] : kRoles;
}

Role roleOf(const std::string& name, const std::string& prefix)
{
    static const struct { const char* token; const char* role; } kTokens[] = {
        {"atama", "head"}, {"aata", "head"}, {"kao", "head"}, {"amune", "chest"}, {"amun", "chest"}, {"mune", "chest"},
        {"hara", "hips"}, {"koshi", "hips"}, {"kosi", "hips"}, {"akos", "hips"}, {"kata", "upperarm"}, {"aka", "upperarm"},
        {"ude", "forearm"}, {"aud", "forearm"}, {"te", "hand"}, {"ate", "hand"}, {"momo", "thigh"}, {"amo", "thigh"},
        {"sune", "shin"}, {"hiza", "shin"}, {"asu", "shin"}, {"ashi", "foot"}, {"asi", "foot"}, {"shil", "foot"},
        {"aas", "foot"}};
    static const char* const kSkip[] = {"obi", "saki", "armer", "kuti", "tuma", "kosiobi", "tama", "kusari", "ken"};
    std::string n = name;
    for (char& ch : n) ch = char(ch >= 'A' && ch <= 'Z' ? ch + 32 : ch);
    if (n == "ter00a") return kHandR;   // the AMS agents' shared right hand with the gun
    if (n.rfind(prefix, 0) != 0) return kRoles;
    std::string rest = n.substr(prefix.size());
    rest.erase(0, rest.find_first_not_of('_'));
    for (const char* s : kSkip)
        if (rest.rfind(s, 0) == 0) return kRoles;
    for (const auto& t : kTokens) {
        if (rest.rfind(t.token, 0) != 0) continue;
        std::string tail = rest.substr(std::strlen(t.token));
        tail.erase(0, tail.find_first_not_of('_'));
        if (tail.size() >= 2 && tail[0] == 'b' && (tail[1] == 'l' || tail[1] == 'r')) tail.erase(0, 1);
        std::string role = t.role;
        if (role != "head" && role != "chest" && role != "hips") {
            if (tail.empty() || (tail[0] != 'l' && tail[0] != 'r')) return kRoles;
            role += std::string("_") + tail[0];
        }
        for (int i = 0; i < kRoles; ++i)
            if (role == kRoleNames[i]) return Role(i);
        return kRoles;
    }
    return kRoles;
}

bool standingFrames(const Hotd1Data& h1, int body, std::vector<Frame3>& out)
{
    const std::vector<H1Node>& nodes = h1.body(body);
    const int joints = h1.bodyJoints(body);
    std::vector<int> firstChild(nodes.size(), -1);
    for (size_t i = 0; i < nodes.size(); ++i)
        if (nodes[i].parent >= 0 && firstChild[size_t(nodes[i].parent)] < 0) firstChild[size_t(nodes[i].parent)] = int(i);
    double best = std::numeric_limits<double>::infinity();
    for (int m = kShift; m < h1.motionCount(); ++m) {
        if (h1.motionJoints(m) != joints) continue;
        for (int f = 0; f < std::max(h1.motionFrames(m), 1); f += 3) {
            std::vector<Frame3> p = pose(nodes, h1.frame(m, f).angles);
            double score = 0;
            for (size_t i = 0; i < nodes.size(); ++i) {
                if (firstChild[i] < 0 || nodes[i].parent < 0) continue;
                const V3 d = p[size_t(firstChild[i])].p - p[i].p;
                const double ln = length(d);
                if (ln < 1e-6) continue;
                score += 1.0 - std::fabs(d[1]) / ln;   // vertical bones score 0
            }
            if (score < best) best = score, out = std::move(p);
        }
    }
    return best < std::numeric_limits<double>::infinity();
}

std::vector<V3> corners(const std::vector<PartTri>& tris)
{
    std::vector<V3> v;
    v.reserve(tris.size() * 3);
    for (const PartTri& t : tris)
        for (const V3& p : t.p) v.push_back(p);
    return v;
}

M3 bodyAxes(const std::vector<H1Part>& parts)
{
    std::map<Role, V3> pos;
    for (const H1Part& p : parts)
        if (p.role != kRoles) pos[p.role] = p.frame.p;
    const V3 up{0, -1, 0};
    V3 left;
    if (pos.count(kThighL) && pos.count(kThighR))
        left = pos[kThighL] - pos[kThighR];
    else if (pos.count(kUpperArmL) && pos.count(kUpperArmR))
        left = pos[kUpperArmL] - pos[kUpperArmR];
    else {
        M3 r;
        r.m[0][0] = r.m[1][1] = -1;
        return r;
    }
    left[1] = 0;
    left = unit(left, 1e-9);
    return columns(left, up, cross(up, left));
}

double bodyScale(const std::map<Role, V3>& h1, const std::map<Role, V3>& h2)
{
    double a = 0, b = 0;
    for (const auto& bone : kScaleBones) {
        if (!h1.count(bone[0]) || !h1.count(bone[1]) || !h2.count(bone[0]) || !h2.count(bone[1])) continue;
        a += length(h1.at(bone[1]) - h1.at(bone[0]));
        b += length(h2.at(bone[1]) - h2.at(bone[0]));
    }
    return b > 1e-6 ? a / b : 1.0;
}

M3 hotd2BodyFrame(const std::map<Role, V3>& h2)
{
    const auto base = h2.count(kHips) ? h2.find(kHips) : h2.find(kChest);
    if (!h2.count(kHead) || base == h2.end() || !h2.count(kThighL) || !h2.count(kThighR)) return {};
    const V3 up = unit(h2.at(kHead) - base->second, 1e-9);
    V3 left = h2.at(kThighL) - h2.at(kThighR);
    left = left - dot(left, up) * up;
    if (length(left) < 1e-6) return {};
    left = unit(left);
    return columns(left, up, cross(left, up));
}

Fit skeletonFit(const FitInput& in)
{
    checkCancel();
    const std::map<Role, V3>& h1 = *in.h1;
    const std::map<Role, V3>& h2 = *in.h2;
    const std::vector<V3>& pts = *in.pts;
    const std::vector<V3>& dst = *in.dst;
    const M3 back = transpose(in.frame.r);
    const M3 r0 = back * in.c;
    const Role child = limbChild(in.role);
    M3 r = r0;
    if (child != kRoles && h1.count(child) && h2.count(child)) {
        const V3 b2 = r0 * (h2.at(child) - h2.at(in.role));
        const V3 b1 = back * (h1.at(child) - in.frame.p);
        r = rotationBetween(b2, b1) * r0;
    }
    std::vector<Role> kids;
    if (in.role == kChest) kids = {kHead, kUpperArmL, kUpperArmR};
    else if (in.role == kHips) kids = {kThighL, kThighR};
    else if (child != kRoles) kids = {child};
    std::vector<V3> a2, a1;
    if (in.role != kHips) a2.push_back({0, 0, 0}), a1.push_back({0, 0, 0});   // (HOTD1's hips pivot sits higher)
    for (const Role c : kids) {
        if (!h1.count(c) || !h2.count(c)) continue;
        a2.push_back(h2.at(c) - h2.at(in.role));
        a1.push_back(transpose(r) * (back * (h1.at(c) - in.frame.p)));
    }
    V3 k{in.scale, in.scale, in.scale}, tp{0, 0, 0};
    for (int a = 0; a < 3 && !a2.empty(); ++a) {
        const size_t ax = size_t(a), n = a2.size();
        double lo = a2[0][ax], hi = lo, m2 = 0, m1 = 0;
        for (size_t i = 0; i < n; ++i)
            lo = std::min(lo, a2[i][ax]), hi = std::max(hi, a2[i][ax]), m2 += a2[i][ax] / double(n), m1 += a1[i][ax] / double(n);
        if (n > 1 && hi - lo > 0.5) {   // a least-squares line through the joints, within 0.8..1.25 of the body's scale
            double sxy = 0, sxx = 0;
            for (size_t i = 0; i < n; ++i) sxy += (a2[i][ax] - m2) * (a1[i][ax] - m1), sxx += (a2[i][ax] - m2) * (a2[i][ax] - m2);
            k[ax] = std::min(std::max(sxy / sxx, 0.8 * in.scale), 1.25 * in.scale);
        }
        for (size_t i = 0; i < n; ++i) tp[ax] += (a1[i][ax] - k[ax] * a2[i][ax]) / double(n);
    }
    bool turned = false;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) turned |= std::fabs(in.b2.m[i][j] - (i == j ? 1 : 0)) > 0.1 + 1e-5 * (i == j ? 1 : 0);
    if (in.role == kHead && !dst.empty() && turned)   // (bodies resting turned: the head's long axis onto HOTD1's)
        r = rotationBetween(r * longAxis(pts), longAxis(dst)) * r;
    if (in.role == kFootL || in.role == kFootR) {
        M3 rf;
        if (footRotation(in.frame, in.toe, dst, rf)) r = rf * transpose(in.b2);
    } else if ((in.role == kHandL || in.role == kHandR) && in.parentFrame) {
        // the twist inherited from the forearm, then joint -> mesh centre laid onto HOTD1's
        r = back * in.parentFrame->r * *in.parentRot;
        const V3 c2 = r * mean(pts), c1 = mean(dst);
        if (length(c2) > 1e-6 && length(c1) > 1e-6) r = rotationBetween(c2, c1) * r;
    }
    Fit f;
    M3 scale;
    for (int i = 0; i < 3; ++i) scale.m[i][i] = k[size_t(i)];
    f.m = r * scale;
    f.rot = r;
    f.t = r * tp;
    return f;
}

void closeWaist(std::vector<PartTri>& hips, const std::vector<PartTri>& chest, const Fit& fh, const Fit& fc, const Frame3& h,
                const Frame3& c)
{
    checkCancel();
    const std::vector<V3> p = corners(hips);
    double lo[3], hi[3];
    for (int a = 0; a < 3; ++a) lo[a] = hi[a] = p[0][size_t(a)];
    for (const V3& v : p)
        for (int a = 0; a < 3; ++a) lo[a] = std::min(lo[a], v[size_t(a)]), hi[a] = std::max(hi[a], v[size_t(a)]);
    const double half = (hi[0] - lo[0]) / 2 * 0.8, cx = (lo[0] + hi[0]) / 2;
    const M3 im = inverse(fh.m);
    std::vector<double> mid;
    for (const V3& v : corners(chest)) {   // the chest's points in the hips' HOTD2 node space
        const V3 world = c.r * (fc.m * v + fc.t) + c.p;
        const V3 q = im * (transpose(h.r) * (world - h.p) - fh.t);
        if (std::fabs(q[0] - cx) < half) mid.push_back(q[1]);
    }
    if (mid.empty()) return;
    std::sort(mid.begin(), mid.end());
    const double rank = 0.03 * double(mid.size() - 1);
    const size_t i = size_t(rank);
    const double bottom = mid[i] + (rank - double(i)) * (mid[std::min(i + 1, mid.size() - 1)] - mid[i]);
    const double top = hi[1], gap = bottom - top;
    if (gap <= 0.02) return;
    const double band = std::min(0.9, 0.35 * (hi[1] - lo[1])), lift = gap + 0.2;
    for (PartTri& t : hips)
        for (V3& v : t.p) v[1] += std::min(std::max((v[1] - (top - band)) / band, 0.0), 1.0) * lift;
}

} // namespace hotd::hotd2
