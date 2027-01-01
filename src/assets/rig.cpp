// Rig swaps (rigswap, 2026-12-19): bone matching, the retarget and the CPU skinning. See rig.h and
// docs/rigged_characters.md. Our own code (MIT); the naming schemes recognised are the public conventions of Mixamo,
// Blender's Rigify / metarig, Unity's humanoid avatar, 3ds Max Biped (also GTA San Andreas' skins), VRM and DAZ.
#include "assets/rig.h"
#include "assets/clip_pose.h"
#include "assets/rig_loose.h"
#include "util/parallel_for.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>

namespace hotd::rig {

namespace {

const char* const kRoleNames[kRoles] = {
    "hips", "spine", "chest", "neck", "head",
    "shoulder_l", "upperarm_l", "forearm_l", "hand_l",
    "shoulder_r", "upperarm_r", "forearm_r", "hand_r",
    "thigh_l", "shin_l", "foot_l", "toe_l",
    "thigh_r", "shin_r", "foot_r", "toe_r",
    "coat_l", "coat_r"};

// the sided roles: L -> R
int toRight(int r)
{
    if (r >= kShoulderL && r <= kHandL) return r + 4;
    if (r >= kThighL && r <= kToeL) return r + 4;
    if (r == kCoatL) return kCoatR;
    return r;
}
int toLeft(int r)
{
    if (r >= kShoulderR && r <= kHandR) return r - 4;
    if (r >= kThighR && r <= kToeR) return r - 4;
    if (r == kCoatR) return kCoatL;
    return r;
}
bool sided(int r) { return toRight(r) != r || toLeft(r) != r; }

std::string lower(std::string s)
{
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// a name's words: split at non-letters / digits, lower -> upper case steps and letter <-> digit steps
std::vector<std::string> words(const std::string& s)
{
    std::vector<std::string> t;
    std::string cur;
    auto flush = [&] {
        if (!cur.empty()) t.push_back(lower(cur));
        cur.clear();
    };
    for (char ch : s) {
        const unsigned char c = static_cast<unsigned char>(ch);
        if (!std::isalnum(c)) { flush(); continue; }
        if (!cur.empty()) {
            const unsigned char p = static_cast<unsigned char>(cur.back());
            if ((std::islower(p) && std::isupper(c)) || (!std::isdigit(p)) != (!std::isdigit(c))) flush();
        }
        cur += char(c);
    }
    flush();
    return t;
}

bool contains(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }

} // namespace

const char* roleName(int role) { return role >= 0 && role < kRoles ? kRoleNames[role] : ""; }

int nameRole(const std::string& boneName, int& side)
{
    side = -1;
    static const std::set<std::string> kPrefix = {"mixamorig", "def", "bip", "j", "cc", "base", "valvebiped", "armature", "rig",
                                                  "b", "jnt", "joint", "bone", "bn", "sk", "c", "ue", "char", "skeleton"};
    static const std::set<std::string> kIgnore = {
        "twist", "roll", "end", "nub", "ik", "pole", "target", "tgt", "ctrl", "control", "helper", "mch", "org", "wgt", "vis",
        "socket", "attach", "weapon", "prop", "eye", "eyes", "jaw", "tongue", "teeth", "brow", "lid", "eyelid", "finger",
        "fingers", "thumb", "index", "middle", "ring", "pinky", "little", "breast", "hair", "skirt", "cape", "tail", "top",
        "dummy", "null", "offset", "pivot", "adjust", "corrective", "fix", "ear", "nose", "cheek", "lip", "mouth", "carpal",
        "metacarpal", "fk", "heel", "pad"};
    static const std::set<std::string> kLeft = {"l", "left", "lft", "lf"}, kRight = {"r", "right", "rgt", "rt"};
    std::string joined;
    for (std::string w : words(boneName)) {
        if (std::isdigit(static_cast<unsigned char>(w[0]))) continue;
        if (kIgnore.count(w)) return kNoRole;
        if (kLeft.count(w)) { side = 0; continue; }
        if (kRight.count(w)) { side = 1; continue; }
        if (kPrefix.count(w)) continue;
        // a side glued to the front ("lthigh", "rshin"): the rest a known word
        if (w.size() > 3 && (w[0] == 'l' || w[0] == 'r')) {
            int s2;
            const int r2 = nameRole(w.substr(1), s2);
            if (r2 != kNoRole && s2 < 0 && sided(r2)) { side = w[0] == 'l' ? 0 : 1; w = w.substr(1); }
        }
        joined += w;
    }
    if (joined.empty()) return kNoRole;
    auto any = [&](std::initializer_list<const char*> ws) {
        for (const char* w : ws)
            if (contains(joined, w)) return true;
        return false;
    };
    int r = kNoRole;
    if (any({"forearm", "lowerarm", "lowarm", "elbow", "radius", "ulna"})) r = kForearmL;
    else if (any({"upperarm", "uparm", "humerus", "shldr"}) || joined == "arm") r = kUpperArmL;
    else if (any({"shoulder", "clavicle", "collar", "clav"})) r = kShoulderL;
    else if (any({"hand", "wrist", "palm"})) r = kHandL;
    else if (any({"thigh", "upleg", "upperleg", "femur"})) r = kThighL;
    else if (any({"shin", "calf", "lowerleg", "lowleg", "knee", "tibia"}) || joined == "leg") r = kShinL;
    else if (any({"toe", "ball"})) r = kToeL;
    else if (any({"foot", "ankle"})) r = kFootL;
    else if (any({"neck"})) r = kNeck;
    else if (any({"head", "skull"})) r = kHead;
    else if (any({"pelvis", "hips"}) || joined == "hip") r = side < 0 ? kHips : joined == "hip" ? kThighL : kNoRole;   // (Rigify's DEF-pelvis.L: flesh, not a leg)
    else if (any({"chest", "ribcage", "thorax"})) r = kChest;
    else if (any({"spine", "abdomen", "torso", "waist", "belly", "lumbar"}) || joined == "back") r = kSpine;
    else if (any({"coat"})) r = kCoatL;
    if (r != kNoRole && !sided(r)) side = -1;
    return r;
}

int roleFromText(const std::string& text)
{
    std::string t = lower(text);
    while (!t.empty() && std::isspace(static_cast<unsigned char>(t.back()))) t.pop_back();
    while (!t.empty() && std::isspace(static_cast<unsigned char>(t.front()))) t.erase(t.begin());
    if (t == "none" || t == "-" || t == "off") return -2;
    for (int r = 0; r < kRoles; ++r)
        if (t == kRoleNames[r]) return r;
    int side;
    const int r = nameRole(t, side);
    if (r == kNoRole) return -1;
    if (sided(r) && side < 0) return -1;   // (an arm needs its side)
    return side == 1 ? toRight(r) : r;
}

// ---- math ----
namespace {
V3 sub(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 add(const V3& a, const V3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 scl(const V3& a, float k) { return {a[0] * k, a[1] * k, a[2] * k}; }
float dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 cross(const V3& a, const V3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
float len(const V3& a) { return std::sqrt(dot(a, a)); }
M3 ident() { return {1, 0, 0, 0, 1, 0, 0, 0, 1}; }
M3 mul(const M3& a, const M3& b)
{
    M3 r{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) r[size_t(i * 3 + j)] = a[size_t(i * 3)] * b[size_t(j)] + a[size_t(i * 3 + 1)] * b[size_t(3 + j)] + a[size_t(i * 3 + 2)] * b[size_t(6 + j)];
    return r;
}
V3 mv(const M3& m, const V3& v)
{
    return {m[0] * v[0] + m[1] * v[1] + m[2] * v[2], m[3] * v[0] + m[4] * v[1] + m[5] * v[2], m[6] * v[0] + m[7] * v[1] + m[8] * v[2]};
}
float det(const M3& m)
{
    return m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) + m[2] * (m[3] * m[7] - m[4] * m[6]);
}
// rotation <-> quaternion (x, y, z, w)
std::array<float, 4> quatOf(const M3& m)
{
    std::array<float, 4> q;
    const float tr = m[0] + m[4] + m[8];
    if (tr > 0) {
        const float s = std::sqrt(tr + 1.0f) * 2;
        q = {(m[7] - m[5]) / s, (m[2] - m[6]) / s, (m[3] - m[1]) / s, 0.25f * s};
    } else if (m[0] > m[4] && m[0] > m[8]) {
        const float s = std::sqrt(1.0f + m[0] - m[4] - m[8]) * 2;
        q = {0.25f * s, (m[1] + m[3]) / s, (m[2] + m[6]) / s, (m[7] - m[5]) / s};
    } else if (m[4] > m[8]) {
        const float s = std::sqrt(1.0f + m[4] - m[0] - m[8]) * 2;
        q = {(m[1] + m[3]) / s, 0.25f * s, (m[5] + m[7]) / s, (m[2] - m[6]) / s};
    } else {
        const float s = std::sqrt(1.0f + m[8] - m[0] - m[4]) * 2;
        q = {(m[2] + m[6]) / s, (m[5] + m[7]) / s, 0.25f * s, (m[3] - m[1]) / s};
    }
    return q;
}
M3 matOf(std::array<float, 4> q)
{
    const float n = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (n > 0) for (float& v : q) v /= n;
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    return {1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w),
            2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w),
            2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)};
}
M3 slerp(const M3& a, const M3& b, float t)
{
    std::array<float, 4> qa = quatOf(a), qb = quatOf(b);
    float d = qa[0] * qb[0] + qa[1] * qb[1] + qa[2] * qb[2] + qa[3] * qb[3];
    if (d < 0) { for (float& v : qb) v = -v; d = -d; }
    std::array<float, 4> q;
    if (d > 0.9995f) {
        for (int i = 0; i < 4; ++i) q[size_t(i)] = qa[size_t(i)] + (qb[size_t(i)] - qa[size_t(i)]) * t;
    } else {
        const float th = std::acos(std::min(1.0f, d)), s = std::sin(th);
        const float wa = std::sin((1 - t) * th) / s, wb = std::sin(t * th) / s;
        for (int i = 0; i < 4; ++i) q[size_t(i)] = qa[size_t(i)] * wa + qb[size_t(i)] * wb;
    }
    return matOf(q);
}
} // namespace

M3 arcRotation(const V3& from, const V3& to)
{
    const float lf = len(from), lt = len(to);
    if (lf < 1e-6f || lt < 1e-6f) return ident();
    const V3 a = scl(from, 1 / lf), b = scl(to, 1 / lt);
    const float c = dot(a, b);
    V3 ax = cross(a, b);
    const float s = len(ax);
    if (s < 1e-6f) {
        if (c > 0) return ident();
        // opposite: half a turn about any axis square to a
        ax = std::abs(a[0]) < 0.9f ? cross(a, V3{1, 0, 0}) : cross(a, V3{0, 1, 0});
        ax = scl(ax, 1 / len(ax));
        return {2 * ax[0] * ax[0] - 1, 2 * ax[0] * ax[1], 2 * ax[0] * ax[2],
                2 * ax[1] * ax[0], 2 * ax[1] * ax[1] - 1, 2 * ax[1] * ax[2],
                2 * ax[2] * ax[0], 2 * ax[2] * ax[1], 2 * ax[2] * ax[2] - 1};
    }
    ax = scl(ax, 1 / s);
    const float t = 1 - c, x = ax[0], y = ax[1], z = ax[2];
    return {t * x * x + c, t * x * y - s * z, t * x * z + s * y,
            t * x * y + s * z, t * y * y + c, t * y * z - s * x,
            t * x * z - s * y, t * y * z + s * x, t * z * z + c};
}

M3 orthonormal(const float r[9], float* scale)
{
    // the columns (the part's axes), Gram-Schmidt from x then y; z = x cross y (a mirrored part keeps its handedness)
    V3 x{r[0], r[3], r[6]}, y{r[1], r[4], r[7]}, z{r[2], r[5], r[8]};
    const float lx = len(x), ly = len(y), lz = len(z);
    if (scale) *scale = (lx + ly + lz) / 3;
    if (lx < 1e-8f || ly < 1e-8f) return ident();
    x = scl(x, 1 / lx);
    y = sub(y, scl(x, dot(x, y)));
    const float l2 = len(y);
    if (l2 < 1e-8f) return ident();
    y = scl(y, 1 / l2);
    V3 zz = cross(x, y);
    if (dot(zz, z) < 0) zz = scl(zz, -1);
    return {x[0], y[0], zz[0], x[1], y[1], zz[1], x[2], y[2], zz[2]};
}

// ---- matching the rig's bones to the roles ----
namespace {

struct Tree {
    const std::vector<RigBone>& b;
    std::vector<std::vector<int>> kids;
    std::vector<float> lowY, highY, minX, maxX;
    std::vector<int> size;
    float height = 1;
    explicit Tree(const std::vector<RigBone>& bones) : b(bones), kids(bones.size())
    {
        const size_t n = b.size();
        for (size_t i = 0; i < n; ++i)
            if (b[i].parent >= 0 && size_t(b[i].parent) < n) kids[size_t(b[i].parent)].push_back(int(i));
        lowY.assign(n, 0), highY.assign(n, 0), minX.assign(n, 0), maxX.assign(n, 0), size.assign(n, 1);
        float lo = 1e30f, hi = -1e30f;
        for (const RigBone& r : b) lo = std::min(lo, r.rest[1]), hi = std::max(hi, r.rest[1]);
        height = std::max(hi - lo, 1e-3f);
        // the subtrees' reach (bones sorted deepest first: a child before its parent)
        std::vector<int> ord(n);
        for (size_t i = 0; i < n; ++i) ord[i] = int(i);
        std::sort(ord.begin(), ord.end(), [&](int x, int y) { return b[size_t(x)].depth > b[size_t(y)].depth; });
        for (int i : ord) {
            const size_t u = size_t(i);
            lowY[u] = highY[u] = b[u].rest[1];
            minX[u] = maxX[u] = b[u].rest[0];
            for (int c : kids[u]) {
                lowY[u] = std::min(lowY[u], lowY[size_t(c)]), highY[u] = std::max(highY[u], highY[size_t(c)]);
                minX[u] = std::min(minX[u], minX[size_t(c)]), maxX[u] = std::max(maxX[u], maxX[size_t(c)]);
                size[u] += size[size_t(c)];
            }
        }
    }
    bool ancestor(int a, int x) const   // a is x or above it
    {
        for (int d = 0; x >= 0 && d < 4096; x = b[size_t(x)].parent, ++d)
            if (x == a) return true;
        return false;
    }
    int lca(int x, int y) const
    {
        for (int d = 0; x >= 0 && d < 4096; x = b[size_t(x)].parent, ++d)
            if (ancestor(x, y)) return x;
        return -1;
    }
    float dist(int x, int y) const { return len(sub(b[size_t(x)].rest, b[size_t(y)].rest)); }
    // the bones strictly between ancestor a and x
    std::vector<int> between(int a, int x) const
    {
        std::vector<int> v;
        for (int p = x >= 0 ? b[size_t(x)].parent : -1, d = 0; p >= 0 && p != a && d < 4096; p = b[size_t(p)].parent, ++d) v.push_back(p);
        std::reverse(v.begin(), v.end());
        return v;
    }
};

// the limb's three joints in a chain before `end` (thigh, knee, ankle / shoulder, elbow, wrist): s < e < end with
// the two segments most alike and longest (twist bones in between do not win)
void limbPair(const Tree& t, const std::vector<int>& chain, int end, const std::vector<int>& weighted, int& s, int& e)
{
    s = e = -1;
    bool anyW = false;
    for (int i = 0; i < end; ++i) anyW |= weighted[size_t(chain[size_t(i)])] > 0;
    float best = -1;
    for (int i = 0; i + 1 < end; ++i)
        for (int j = i + 1; j < end; ++j) {
            if (anyW && (weighted[size_t(chain[size_t(i)])] == 0 || weighted[size_t(chain[size_t(j)])] == 0)) continue;
            const float a = t.dist(chain[size_t(i)], chain[size_t(j)]), b2 = t.dist(chain[size_t(j)], chain[size_t(end)]);
            const float sc = std::max(a, b2) > 0 ? std::min(a, b2) / std::max(a, b2) * (a + b2) : 0;
            if (sc > best) best = sc, s = i, e = j;
        }
}

// the shape alone: hips where two legs go down and the body up, the chest where the arms go sideways, the head the
// bulk at the top. known: roles already found by name (hips / chest kept when set)
std::array<int, kRoles> topology(const Tree& t, const std::array<int, kRoles>& known, const std::vector<int>& weighted, float fz)
{
    std::array<int, kRoles> r;
    r.fill(-1);
    const int n = int(t.b.size());
    const float h = t.height;
    auto y = [&](int i) { return t.b[size_t(i)].rest[1]; };
    auto x = [&](int i) { return t.b[size_t(i)].rest[0]; };
    int H = known[kHips];
    if (H < 0) {
        int bestSize = -1;
        for (int pass = 0; pass < 2 && H < 0; ++pass)
            for (int j = 0; j < n; ++j) {
                int down = 0, up = 0;
                for (int c : t.kids[size_t(j)]) {
                    down += t.lowY[size_t(c)] < y(j) - 0.25f * h;
                    up += t.highY[size_t(c)] > y(j) + 0.15f * h;
                }
                if (down >= 2 && (up >= 1 || pass == 1) && t.size[size_t(j)] > bestSize) H = j, bestSize = t.size[size_t(j)];
            }
    }
    if (H < 0) return r;
    r[kHips] = H;
    // the legs: the two children reaching lowest, each followed down
    std::vector<int> legs;
    for (int c : t.kids[size_t(H)])
        if (t.lowY[size_t(c)] < y(H) - 0.25f * h) legs.push_back(c);
    std::sort(legs.begin(), legs.end(), [&](int a, int b) { return t.lowY[size_t(a)] < t.lowY[size_t(b)]; });
    if (legs.size() > 2) legs.resize(2);
    for (size_t li = 0; li < legs.size(); ++li) {
        std::vector<int> ch{legs[li]};
        for (int cur = legs[li], d = 0; !t.kids[size_t(cur)].empty() && d < 64; ++d) {
            int nx = t.kids[size_t(cur)][0];
            for (int c : t.kids[size_t(cur)])
                if (t.lowY[size_t(c)] < t.lowY[size_t(nx)]) nx = c;
            ch.push_back(cur = nx);
        }
        // its side: by place (the other leg's place when both sit on one side)
        const float dx = (x(ch.back()) + x(ch[0]) - 2 * x(H)) * fz;
        bool right = dx > 0;
        if (legs.size() == 2) {
            const int o = legs[1 - li];
            const float ox = (t.minX[size_t(o)] + t.maxX[size_t(o)]) * 0.5f, mx = (t.minX[size_t(legs[li])] + t.maxX[size_t(legs[li])]) * 0.5f;
            right = (mx - ox) * fz > 0;
        }
        const int base = right ? kThighR : kThighL;
        const int m = int(ch.size());
        int foot = -1;
        for (int i = 2; i + 1 < m; ++i) {
            const V3 d = sub(t.b[size_t(ch[size_t(i + 1)])].rest, t.b[size_t(ch[size_t(i)])].rest);
            if (std::abs(d[1]) < std::sqrt(d[0] * d[0] + d[2] * d[2])) { foot = i; break; }
        }
        if (foot < 0 && m >= 3) {
            foot = m - 1;
            while (foot > 2 && weighted[size_t(ch[size_t(foot)])] == 0 && t.kids[size_t(ch[size_t(foot)])].empty()) --foot;   // (an end bone)
        }
        if (foot >= 2) {
            int s, e;
            limbPair(t, ch, foot, weighted, s, e);
            if (s >= 0) r[size_t(base)] = ch[size_t(s)], r[size_t(base + 1)] = ch[size_t(e)];
            r[size_t(base + 2)] = ch[size_t(foot)];
            if (foot + 1 < m && (weighted[size_t(ch[size_t(foot + 1)])] > 0 || foot + 2 < m)) r[size_t(base + 3)] = ch[size_t(foot + 1)];
        } else {
            r[size_t(base)] = ch[0];
            if (m > 1) r[size_t(base + 1)] = ch[1];
        }
    }
    // the spine up to the chest (where the arms branch sideways)
    int up = -1;
    for (int c : t.kids[size_t(H)])
        if (std::find(legs.begin(), legs.end(), c) == legs.end() && (up < 0 || t.highY[size_t(c)] > t.highY[size_t(up)])) up = c;
    if (up < 0 || t.highY[size_t(up)] <= y(H) + 0.15f * h) {
        // nothing goes up from the hips: the body hangs beside them (the chest a sibling of the hips under the root, as
        // in the game's own skeletons; or another root): the highest-reaching of those
        int side = -1;
        const int hp = t.b[size_t(H)].parent;
        for (int j = 0; j < n; ++j)
            if (j != H && t.b[size_t(j)].parent == hp && t.highY[size_t(j)] > y(H) + 0.15f * h && (side < 0 || t.highY[size_t(j)] > t.highY[size_t(side)])) side = j;
        if (side >= 0) up = side;
    }
    int C = known[kChest];
    auto lateral = [&](int c, int from) { return std::max(std::abs(t.maxX[size_t(c)] - x(from)), std::abs(t.minX[size_t(c)] - x(from))); };
    if (C < 0)
        for (int cur = up, d = 0; cur >= 0 && d < 64; ++d) {
            int left = 0, right = 0;
            for (int c : t.kids[size_t(cur)])
                if (lateral(c, cur) > 0.12f * h) {
                    const float mx = (t.maxX[size_t(c)] + t.minX[size_t(c)]) * 0.5f;
                    ((mx - x(cur)) * fz > 0 ? right : left)++;
                }
            if (left >= 1 && right >= 1) { C = cur; break; }
            int nx = -1;
            for (int c : t.kids[size_t(cur)])
                if (nx < 0 || t.highY[size_t(c)] > t.highY[size_t(nx)]) nx = c;
            cur = nx;
        }
    if (C < 0) return r;
    r[kChest] = C;
    // the arms: the chest's most sideways child on each side, followed outward
    int arm[2] = {-1, -1};
    for (int c : t.kids[size_t(C)]) {
        if (lateral(c, C) <= 0.12f * h) continue;
        const float mx = (t.maxX[size_t(c)] + t.minX[size_t(c)]) * 0.5f;
        const int s = (mx - x(C)) * fz > 0 ? 1 : 0;
        if (arm[s] < 0 || lateral(c, C) > lateral(arm[s], C)) arm[s] = c;
    }
    for (int s = 0; s < 2; ++s) {
        if (arm[s] < 0) continue;
        std::vector<int> ch{arm[s]};
        for (int cur = arm[s], d = 0; !t.kids[size_t(cur)].empty() && d < 64; ++d) {
            if (t.kids[size_t(cur)].size() >= 2 && ch.size() >= 3) break;   // (the fingers: the hand reached)
            int nx = t.kids[size_t(cur)][0];
            for (int c : t.kids[size_t(cur)])
                if (lateral(c, C) > lateral(nx, C)) nx = c;
            ch.push_back(cur = nx);
        }
        int m = int(ch.size());
        while (m > 3 && weighted[size_t(ch[size_t(m - 1)])] == 0 && t.kids[size_t(ch[size_t(m - 1)])].empty()) --m;   // (an end bone)
        const int hand = m - 1;
        const int base = s ? kShoulderR : kShoulderL;
        if (hand >= 2) {
            int a, e;
            limbPair(t, ch, hand, weighted, a, e);
            if (a >= 0) {
                r[size_t(base + 1)] = ch[size_t(a)], r[size_t(base + 2)] = ch[size_t(e)];
                if (a > 0) r[size_t(base)] = ch[0];
            }
            r[size_t(base + 3)] = ch[size_t(hand)];
        } else {
            r[size_t(base + 1)] = ch[0];
            if (m > 1) r[size_t(base + 2)] = ch[1];
        }
    }
    // the head: up from the chest, the bone holding the most of the mesh on that way; the neck below it
    int top = -1;
    for (int c : t.kids[size_t(C)])
        if (c != arm[0] && c != arm[1] && t.highY[size_t(c)] > y(C) + 0.03f * h && (top < 0 || t.highY[size_t(c)] > t.highY[size_t(top)])) top = c;
    if (top >= 0) {
        std::vector<int> ch{top};
        for (int cur = top, d = 0; !t.kids[size_t(cur)].empty() && d < 64; ++d) {
            int nx = t.kids[size_t(cur)][0];
            for (int c : t.kids[size_t(cur)])
                if (t.highY[size_t(c)] > t.highY[size_t(nx)]) nx = c;
            ch.push_back(cur = nx);
        }
        int head = ch[0];
        for (int c : ch)
            if (weighted[size_t(c)] > weighted[size_t(head)]) head = c;
        r[kHead] = head;
        if (head != ch[0]) r[kNeck] = ch[0];
    }
    return r;
}

} // namespace

std::vector<int> mapBones(const std::vector<RigBone>& bones, const std::vector<int>& weightedIn, float fz,
                          const std::map<std::string, std::string>& overrides, std::vector<std::string>& log)
{
    const int n = int(bones.size());
    std::vector<int> weighted = weightedIn;
    weighted.resize(size_t(n), 0);
    const Tree t(bones);
    std::vector<int> role(size_t(n), kNoRole);
    std::vector<std::string> why = std::vector<std::string>(size_t(n));
    // 1. names
    float cx = 0;
    {
        float lo = 1e30f, hi = -1e30f;
        for (const RigBone& b : bones) lo = std::min(lo, b.rest[0]), hi = std::max(hi, b.rest[0]);
        cx = n ? (lo + hi) * 0.5f : 0;
    }
    // rigfix (2026-12-20): a rest that is not a body shape (the HOTD2 bosses' files: every joint angle 0, every limb along
    // +x, both arms on one side) says nothing by place: when a pair named Left and Right sits on one side, the names
    // decide every side
    bool placeOk = true;
    {
        std::map<int, std::array<int, 2>> placeOfNamed;   // L role -> the place side of its Left-named / Right-named bone
        for (int i = 0; i < n; ++i) {
            int side;
            const int r = nameRole(bones[size_t(i)].name, side);
            if (r == kNoRole || !sided(r) || side < 0) continue;
            const float dx = (bones[size_t(i)].rest[0] - cx) * fz;
            auto& pr = placeOfNamed.try_emplace(r, std::array<int, 2>{-2, -2}).first->second;
            pr[size_t(side)] = std::abs(dx) < 0.01f * t.height ? -1 : dx > 0 ? 1 : 0;
        }
        for (const auto& [r, pr] : placeOfNamed)
            if (pr[0] > -2 && pr[1] > -2 && (pr[0] == pr[1] || pr[0] < 0 || pr[1] < 0)) placeOk = false;
    }
    for (int i = 0; i < n; ++i) {
        int side;
        int r = nameRole(bones[size_t(i)].name, side);
        if (r == kNoRole) continue;
        if (sided(r)) {
            // the side by place (a mirrored file's "Left" arm on the game's right follows the right arm); the name's
            // side when the bone sits on the middle (or when the places say nothing: placeOk)
            const float dx = (bones[size_t(i)].rest[0] - cx) * fz;
            const int ps = std::abs(dx) < 0.01f * t.height ? -1 : dx > 0 ? 1 : 0;
            const int s = !placeOk && side >= 0 ? side : ps >= 0 ? ps : side;
            if (s < 0) continue;
            r = s == 1 ? toRight(r) : toLeft(r);
        }
        role[size_t(i)] = r;
        why[size_t(i)] = "name";
    }
    auto boneOf = [&](int r) {
        int best = -1;
        for (int i = 0; i < n; ++i)
            if (role[size_t(i)] == r && (best < 0 || bones[size_t(i)].depth < bones[size_t(best)].depth)) best = i;
        return best;
    };
    // one bone a role (the one nearest the root: a limb's twist / extra segments follow it); spine / neck: several
    for (int r = 0; r < kRoles; ++r) {
        if (r == kSpine || r == kNeck) continue;
        const int keep = boneOf(r);
        for (int i = 0; i < n; ++i)
            if (role[size_t(i)] == r && i != keep) role[size_t(i)] = kNoRole, why[size_t(i)] = "a second " + std::string(roleName(r));
    }
    // 2. the hips where the legs meet, the chest where the arms meet
    auto setRole = [&](int b, int r, const char* w) {
        for (int i = 0; i < n; ++i)
            if (role[size_t(i)] == r) role[size_t(i)] = kNoRole;
        role[size_t(b)] = r;
        why[size_t(b)] = w;
    };
    if (const int tl = boneOf(kThighL), tr = boneOf(kThighR); tl >= 0 && tr >= 0) {
        const int l = t.lca(tl, tr), hh = boneOf(kHips);
        if (l >= 0 && l != tl && l != tr && !(hh >= 0 && (hh == l || t.ancestor(hh, l)))) setRole(l, kHips, "where the legs meet");
    }
    {
        const int al = boneOf(kShoulderL) >= 0 ? boneOf(kShoulderL) : boneOf(kUpperArmL);
        const int ar = boneOf(kShoulderR) >= 0 ? boneOf(kShoulderR) : boneOf(kUpperArmR);
        if (al >= 0 && ar >= 0) {
            const int l = t.lca(al, ar);
            if (l >= 0 && l != al && l != ar && role[size_t(l)] != kHips && role[size_t(l)] != kChest) setRole(l, kChest, "where the arms meet");
        }
    }
    // 3. the shape for what the names did not give
    static const int kEssential[] = {kHips, kChest, kHead, kUpperArmL, kForearmL, kHandL, kUpperArmR, kForearmR, kHandR,
                                     kThighL, kShinL, kFootL, kThighR, kShinR, kFootR};
    bool missing = false;
    for (int r : kEssential) missing |= boneOf(r) < 0;
    if (missing) {
        std::array<int, kRoles> known;
        for (int r = 0; r < kRoles; ++r) known[size_t(r)] = boneOf(r);
        const std::array<int, kRoles> tp = topology(t, known, weighted, fz);
        for (int r = 0; r < kRoles; ++r) {
            const int b = tp[size_t(r)];
            if (b < 0 || boneOf(r) >= 0) continue;
            if (role[size_t(b)] != kNoRole && role[size_t(b)] != kSpine && role[size_t(b)] != kNeck) continue;
            role[size_t(b)] = r;
            why[size_t(b)] = "shape";
        }
    }
    // spine: only between the hips and the chest; neck: only between the chest and the head
    {
        const int hb = boneOf(kHips), cb = boneOf(kChest), hd = boneOf(kHead);
        const std::vector<int> sp = hb >= 0 && cb >= 0 && t.ancestor(hb, cb) ? t.between(hb, cb) : std::vector<int>();
        const std::vector<int> nk = cb >= 0 && hd >= 0 && t.ancestor(cb, hd) ? t.between(cb, hd) : std::vector<int>();
        for (int i = 0; i < n; ++i) {
            if (role[size_t(i)] == kSpine && std::find(sp.begin(), sp.end(), i) == sp.end()) role[size_t(i)] = kNoRole;
            if (role[size_t(i)] == kNeck && std::find(nk.begin(), nk.end(), i) == nk.end()) role[size_t(i)] = kNoRole;
        }
        for (int i : sp)
            if (role[size_t(i)] == kNoRole) role[size_t(i)] = kSpine, why[size_t(i)] = "between the hips and the chest";
        for (int i : nk)
            if (role[size_t(i)] == kNoRole) role[size_t(i)] = kNeck, why[size_t(i)] = "between the chest and the head";
    }
    // 4. the mod.ini's own lines win
    for (int i = 0; i < n; ++i) {
        auto o = overrides.find(lower(bones[size_t(i)].name));
        if (o == overrides.end()) continue;
        const int r = roleFromText(o->second);
        if (r == -1) {
            log.push_back(std::string(1, kLogProblem) + "; joint." + bones[size_t(i)].name + " = " + o->second + ": not a role (left as matched)");
            continue;
        }
        if (r == -2) {
            role[size_t(i)] = kNoRole, why[size_t(i)] = "mod.ini";
            continue;
        }
        if (r != kSpine && r != kNeck)
            for (int k = 0; k < n; ++k)
                if (role[size_t(k)] == r) role[size_t(k)] = kNoRole, why[size_t(k)] = "mod.ini gave " + std::string(roleName(r)) + " to another bone";
        role[size_t(i)] = r, why[size_t(i)] = "mod.ini";
    }
    for (int i = 0; i < n; ++i) {
        const std::string& nm = bones[size_t(i)].name;
        if (role[size_t(i)] != kNoRole)
            log.push_back("joint." + nm + " = " + roleName(role[size_t(i)]) + "   ; " + why[size_t(i)]);
        else
            log.push_back("joint." + nm + " = none   ; follows its parent" + (why[size_t(i)].empty() ? "" : " (" + why[size_t(i)] + ")"));
    }
    return role;
}

// ---- the game's skeletons ----
namespace {
// a role's next role along its limb (its rest direction points there); kNoRole: none
int nextRole(int r)
{
    switch (r) {
    case kUpperArmL: case kForearmL: case kUpperArmR: case kForearmR:
    case kThighL: case kShinL: case kFootL: case kThighR: case kShinR: case kFootR: return r + 1;
    case kChest: return kHead;
    default: return kNoRole;
    }
}
// the roles the game's parts drive (the others follow their parents or share the spine's turn)
bool driven(int r) { return r != kNoRole && r != kSpine && r != kNeck && r != kShoulderL && r != kShoulderR; }
} // namespace

GameRig buildGameRig(int type, const Skeleton& sk, const std::function<int(int)>& classOf, const std::vector<Xform>* stand)
{
    GameRig g;
    g.type = type;
    g.nodeOfRole.fill(-1);
    for (V3& d : g.dir) d = {0, 0, 0};
    const size_t n = sk.nodes.size();
    g.roleOfNode.assign(n, kNoRole);
    g.restPos.assign(n, V3{0, 0, 0});
    for (size_t i = 0; i < n; ++i) {
        const SkeletonNode& nd = sk.nodes[i];
        const V3 off{nd.offset[0], nd.offset[1], -nd.offset[2]};   // T(x, y, -z): every joint angle 0
        g.restPos[i] = nd.parent >= 0 && size_t(nd.parent) < i ? add(g.restPos[size_t(nd.parent)], off) : off;
    }
    // the kinds by part class (sides later, by place)
    std::vector<int> kind(n, kNoRole);
    for (size_t i = 0; i < n; ++i) {
        const SkeletonNode& nd = sk.nodes[i];
        if (nd.parent < 0) continue;   // (the root: no part)
        const int c = classOf(nd.joint);
        const int pk = size_t(nd.parent) < i ? kind[size_t(nd.parent)] : kNoRole;
        int k = kNoRole;
        switch (c) {
        case 1: k = kHead; break;
        case 8: k = kChest; break;
        case 9: k = kHips; break;
        case 2: case 3: k = kUpperArmL; break;
        case 4: case 5: k = kForearmL; break;
        case 6: case 7: k = kHandL; break;
        case 10: case 11: k = kThighL; break;
        case 12: case 13: k = kShinL; break;
        case 14: case 15: k = pk == kFootL ? kToeL : kFootL; break;
        case 16: k = pk == kChest ? kUpperArmL : pk == kUpperArmL ? kForearmL : pk == kForearmL ? kHandL : kNoRole; break;   // (Robert's iron arm, Samson's saw hand)
        case 0: k = pk == kHips && nd.model ? kCoatL : kNoRole; break;
        default: break;
        }
        kind[i] = k;
    }
    // the reference (standing) pose: given, else the rest
    g.standPos.assign(n, V3{0, 0, 0});
    g.standRot.assign(n, ident());
    for (size_t i = 0; i < n; ++i) {
        if (stand && i < stand->size()) {
            const Xform& x = (*stand)[i];
            g.standPos[i] = {x.pos[0], x.pos[1], x.pos[2]};
            g.standRot[i] = orthonormal(x.rot);
        } else {
            g.standPos[i] = g.restPos[i];
        }
    }
    // the body's axes in that pose: up from the hips to the head, the front where the toes point
    auto firstOf = [&](int k) {
        for (size_t i = 0; i < n; ++i)
            if (kind[i] == k) return int(i);
        return -1;
    };
    const int hipN = firstOf(kHips), headN = firstOf(kHead);
    if (hipN >= 0 && headN >= 0) {
        V3 u = sub(g.standPos[size_t(headN)], g.standPos[size_t(hipN)]);
        if (len(u) > 1e-6f) g.up = scl(u, 1 / len(u));
    }
    V3 f{0, 0, 0};
    for (size_t i = 0; i < n; ++i)
        if (kind[i] == kToeL && sk.nodes[i].parent >= 0) f = add(f, sub(g.standPos[i], g.standPos[size_t(sk.nodes[i].parent)]));
    f = sub(f, scl(g.up, dot(f, g.up)));
    if (len(f) <= 1e-6f) {
        // a tree without toes (Ebitan C, type 46: a zombie's tree without hands and feet): the front from the two
        // thighs, the right one the one of part class 10 (the zombies' trees have it first; Parlor's, types 68 / 87, second:
        // his HOTD2 body Lance faced backward, his head the wrong way round: user 2026-12-28). The fallback below lay along their
        // hips' width there: both arms fell on one side and the rig was matched node by node, twisted
        std::vector<int> th;
        for (size_t i = 0; i < n; ++i)
            if (kind[i] == kThighL) th.push_back(int(i));
        if (th.size() == 2) {
            if (classOf(sk.nodes[size_t(th[0])].joint) == 11 && classOf(sk.nodes[size_t(th[1])].joint) == 10) std::swap(th[0], th[1]);
            f = cross(sub(g.standPos[size_t(th[0])], g.standPos[size_t(th[1])]), g.up);
            f = sub(f, scl(g.up, dot(f, g.up)));
        }
    }
    if (len(f) > 1e-6f) g.fwd = scl(f, 1 / len(f));
    else g.fwd = len(cross(g.up, V3{0, 0, 1})) > 0.5f ? V3{0, 0, 1} : V3{1, 0, 0};
    g.fwd = scl(sub(g.fwd, scl(g.up, dot(g.fwd, g.up))), 1.0f);
    g.fwd = scl(g.fwd, 1 / std::max(len(g.fwd), 1e-6f));
    g.right = cross(g.up, g.fwd);   // (left-handed: up x front = the character's right)
    // the sides: right of the hips (or the chest, for the arms) by the standing places
    for (size_t i = 0; i < n; ++i) {
        int r = kind[i];
        if (r == kNoRole) continue;
        if (sided(r) && hipN >= 0) r = dot(sub(g.standPos[i], g.standPos[size_t(hipN)]), g.right) > 0 ? toRight(r) : r;
        if (g.nodeOfRole[size_t(r)] >= 0) continue;   // (the first node of a role)
        g.nodeOfRole[size_t(r)] = int(i);
        g.roleOfNode[i] = r;
    }
    for (int r = 0; r < kRoles; ++r) {
        const int nx = nextRole(r);
        if (nx == kNoRole || g.nodeOfRole[size_t(r)] < 0 || g.nodeOfRole[size_t(nx)] < 0) continue;
        g.dir[size_t(r)] = sub(g.standPos[size_t(g.nodeOfRole[size_t(nx)])], g.standPos[size_t(g.nodeOfRole[size_t(r)])]);
    }
    for (int s = 0; s < 2 && g.legLength <= 0; ++s) {
        const int th = s ? kThighR : kThighL;
        const int a = g.nodeOfRole[size_t(th)], b = g.nodeOfRole[size_t(th + 1)], c = g.nodeOfRole[size_t(th + 2)];
        if (a >= 0 && b >= 0 && c >= 0) g.legLength = len(sub(g.restPos[size_t(b)], g.restPos[size_t(a)])) + len(sub(g.restPos[size_t(c)], g.restPos[size_t(b)]));
        else if (a >= 0 && b >= 0) g.legLength = 2.0f * len(sub(g.restPos[size_t(b)], g.restPos[size_t(a)]));   // (no foot, type 46: the shin as long as the thigh; without it the rig hung a leg's end over the floor)
    }
    g.ok = g.nodeOfRole[kHips] >= 0 && g.nodeOfRole[kChest] >= 0 && g.nodeOfRole[kHead] >= 0;
    return g;
}

bool humanBodied(const Skeleton& sk, const std::function<int(int)>& classOf)
{
    if (sk.nodes.size() != 18 && sk.nodes.size() != 20) return false;
    const GameRig g = buildGameRig(-1, sk, classOf);
    if (!g.ok) return false;
    // two of each limb part (whatever side the rest pose puts them on)
    std::array<int, kRoles> count{};
    for (int r : g.roleOfNode)
        if (r != kNoRole) ++count[size_t(toLeft(r))];
    for (int r : {kUpperArmL, kForearmL, kThighL, kShinL})
        if (count[size_t(r)] < 1) return false;
    int arms = 0, legs = 0;
    for (size_t i = 0; i < sk.nodes.size(); ++i) {
        const int c = classOf(sk.nodes[i].joint);
        const int p = sk.nodes[i].parent;
        arms += c == 2 || c == 3 || (c == 16 && p >= 0 && classOf(sk.nodes[size_t(p)].joint) == 8);   // (Robert: an iron arm, class 16)
        legs += c == 10 || c == 11;
    }
    return arms == 2 && legs == 2;
}

// rigqa (2026-12-21, QA #6: "Dr. Curien's neck breaks in Ch4", his head bent ~90 degrees back in every scene): a type
// whose part models are built for motions of its own takes the mean over those alone. Dr. Curien's head model is built
// turned in its node, and his own motions (the developers' MO_kyu*: kyu_gaku_a, kyuri_talk ...) hold his head on the
// chest 97 degrees from the people family's mean (measured over the family's 418 clips; the players' p_ 6.4, the
// researchers' s_ 15.2, the people's k_ 10.0): against the family's mean his rig's head lay that far back
const char* ownMotionPrefix(int type)
{
    return type == 60 || type == 78 ? "MO_kyu" : nullptr;   // (Dr. Curien: the cut-scenes' and the ending's)
}
namespace {
// rigfix (2026-12-20, "the heads and necks look broken"): the standing frame decides which turn of each game part the
// rig's rest stands for, and for the head (no bone above it to aim at) all of its turn. The families' standing frames
// hold the head far from its usual place (the zombies' 32.9 degrees from their mean over every frame of every motion,
// the people's 13.9; the chest twisted 26.1 / 19.9 degrees on the hips), so a rig's upright head sat that far off
// whenever HOTD1's head was where it usually is (and further when the game turns it to look at the player). The
// reference now takes the mean turn over all the family's frames for the head (from the chest), the chest (from the
// hips), the hands (from the forearms) and the feet (from the shins); the rest of the standing frame follows its
// parents (the places re-chained from each part's own offset)
void neutralReference(const CreatureAnimations& anim, int type, const Skeleton& sk, const GameRig& rest, std::vector<Xform>& pose)
{
    const std::pair<int, int> meanOf[] = {{kChest, kHips}, {kHead, kChest}, {kHandL, kForearmL}, {kHandR, kForearmR}, {kFootL, kShinL}, {kFootR, kShinR}};
    std::array<std::array<float, 4>, kRoles> sum{};
    std::vector<Xform> f2;
    const char* own = ownMotionPrefix(type);
    for (int m = 0; m < anim.motionCount(); ++m) {
        if (anim.motionJoints(m) != sk.joints || anim.motionFrames(m) <= 0) continue;
        if (own && anim.motionName(m).rfind(own, 0) != 0) continue;
        for (int f = 1; f <= anim.motionFrames(m); ++f) {
            anim.pose(type, m, f, f2);
            if (f2.size() != sk.nodes.size()) continue;
            for (const auto& [r, par] : meanOf) {
                const int n = rest.nodeOfRole[size_t(r)], pn = rest.nodeOfRole[size_t(par)];
                if (n < 0 || pn < 0) continue;
                const M3 pr = orthonormal(f2[size_t(pn)].rot);
                const M3 prT{pr[0], pr[3], pr[6], pr[1], pr[4], pr[7], pr[2], pr[5], pr[8]};
                std::array<float, 4> q = quatOf(mul(prT, orthonormal(f2[size_t(n)].rot)));
                std::array<float, 4>& s = sum[size_t(r)];
                if (q[0] * s[0] + q[1] * s[1] + q[2] * s[2] + q[3] * s[3] < 0) for (float& v : q) v = -v;
                for (int i = 0; i < 4; ++i) s[size_t(i)] += q[size_t(i)];
            }
        }
    }
    const size_t nn = pose.size();
    std::vector<M3> R0(nn), R1(nn);
    std::vector<V3> P1(nn);
    for (size_t i = 0; i < nn; ++i) R0[i] = orthonormal(pose[i].rot);
    std::vector<int> roleAt(nn, kNoRole), parAt(nn, -1);
    for (const auto& [r, par] : meanOf) {
        const int n = rest.nodeOfRole[size_t(r)], pn = rest.nodeOfRole[size_t(par)];
        const std::array<float, 4>& s = sum[size_t(r)];
        if (n >= 0 && pn >= 0 && s[0] * s[0] + s[1] * s[1] + s[2] * s[2] + s[3] * s[3] > 0) roleAt[size_t(n)] = r, parAt[size_t(n)] = pn;
    }
    for (size_t i = 0; i < nn; ++i) {   // (parents before their children: the skeleton's order)
        const int p = sk.nodes[i].parent;
        const V3 pos{pose[i].pos[0], pose[i].pos[1], pose[i].pos[2]};
        if (p < 0 || size_t(p) >= i) { R1[i] = R0[i], P1[i] = pos; continue; }
        const size_t pu = size_t(p);
        const M3 pT{R0[pu][0], R0[pu][3], R0[pu][6], R0[pu][1], R0[pu][4], R0[pu][7], R0[pu][2], R0[pu][5], R0[pu][8]};
        P1[i] = add(P1[pu], mv(R1[pu], mv(pT, sub(pos, V3{pose[pu].pos[0], pose[pu].pos[1], pose[pu].pos[2]}))));
        if (roleAt[i] != kNoRole) {
            const size_t pn = size_t(parAt[i]);
            R1[i] = mul(pn < i ? R1[pn] : R0[pn], matOf(sum[size_t(roleAt[i])]));
        } else {
            R1[i] = mul(R1[pu], mul(pT, R0[i]));
        }
    }
    for (size_t i = 0; i < nn; ++i) {
        std::copy(R1[i].begin(), R1[i].end(), pose[i].rot);
        for (int c = 0; c < 3; ++c) pose[i].pos[c] = P1[i][size_t(c)];
    }
}
} // namespace

namespace {
// the standing frame's search (buildGameRig, standingFrame): every motion's first and middle frames scored (prefix: only
// the motions whose name starts with it)
bool bestStanding(const CreatureAnimations& anim, int type, const GameRig& rest, const char* prefix, int& bestM, int& bestF)
{
    auto cls = [&](int j) { return anim.partClass(type, j); };
    const Skeleton& sk = anim.skeleton(type);
    const int hip = rest.nodeOfRole[kHips], head = rest.nodeOfRole[kHead];
    int footA = -1, footB = -1;   // (the two feet: class 14 / 15 under a shin, 12 / 13)
    for (size_t i = 0; i < sk.nodes.size(); ++i) {
        const int c = cls(sk.nodes[i].joint), p = sk.nodes[i].parent;
        const int pc = p >= 0 ? cls(sk.nodes[size_t(p)].joint) : -1;
        if ((c == 14 || c == 15) && (pc == 12 || pc == 13)) (footA < 0 ? footA : footB) = int(i);
    }
    if (footA < 0)   // (no feet, type 46: the shins' own places stand for them)
        footA = rest.nodeOfRole[kShinL], footB = rest.nodeOfRole[kShinR];
    // every motion's first and middle frames scored: upright (creature y up), the legs straight and together, the
    // hands below the shoulders, the toes ahead; the best is the reference (only the bones' twist and the hips' /
    // chest's turn depend on it: a bone's direction always follows its part's)
    const int sh[2] = {rest.nodeOfRole[kUpperArmL], rest.nodeOfRole[kUpperArmR]}, hd[2] = {rest.nodeOfRole[kHandL], rest.nodeOfRole[kHandR]};
    std::vector<Xform> pose;
    float best = -1e30f;
    bestM = -1, bestF = 1;
    if (footA >= 0 && footB >= 0 && hip >= 0 && head >= 0)
        for (int m = 0; m < anim.motionCount(); ++m) {
            if (anim.motionJoints(m) != sk.joints || anim.motionFrames(m) <= 0) continue;
            if (prefix && anim.motionName(m).rfind(prefix, 0) != 0) continue;
            for (int f : {1, (anim.motionFrames(m) + 1) / 2}) {
                anim.pose(type, m, f, pose);
                if (pose.size() != sk.nodes.size()) continue;
                auto P = [&](int i) { return V3{pose[size_t(i)].pos[0], pose[size_t(i)].pos[1], pose[size_t(i)].pos[2]}; };
                const V3 h = P(hip), up = sub(P(head), h);
                const float lu = len(up);
                if (lu < 1e-3f || up[1] / lu < 0.9f) continue;   // (upright)
                const V3 fa = sub(P(footA), h), fb = sub(P(footB), h);
                float s = 2 * up[1] / lu + (std::min(len(fa), rest.legLength) + std::min(len(fb), rest.legLength)) / std::max(rest.legLength, 1e-3f) -
                          len(sub(fa, fb)) / std::max(rest.legLength, 1e-3f);
                for (int k = 0; k < 2; ++k)
                    if (sh[k] >= 0 && hd[k] >= 0) s += std::clamp((P(sh[k])[1] - P(hd[k])[1]) / std::max(rest.legLength, 1e-3f), -1.0f, 1.0f);
                if (s > best) best = s, bestM = m, bestF = f;
            }
        }
    return bestM >= 0;
}
} // namespace

bool standingFrame(const CreatureAnimations& anim, int type, const char* prefix, int& motion, int& frame)
{
    motion = -1, frame = 1;
    if (type < 0 || type >= anim.typeCount()) return false;
    auto cls = [&](int j) { return anim.partClass(type, j); };
    const GameRig rest = buildGameRig(type, anim.skeleton(type), cls);
    return rest.ok && bestStanding(anim, type, rest, prefix, motion, frame);
}

float headOffOwnMeanDeg(const CreatureAnimations& anim, int type, int motion, int frame)
{
    if (type < 0 || type >= anim.typeCount() || motion < 0 || motion >= anim.motionCount()) return -1;
    auto cls = [&](int j) { return anim.partClass(type, j); };
    const Skeleton& sk = anim.skeleton(type);
    const GameRig rest = buildGameRig(type, sk, cls);
    const int hn = rest.nodeOfRole[kHead], cn = rest.nodeOfRole[kChest];
    if (hn < 0 || cn < 0) return -1;
    std::vector<Xform> f2;
    auto onChest = [&](int m, int f, std::array<float, 4>& q) {
        anim.pose(type, m, f, f2);
        if (f2.size() != sk.nodes.size()) return false;
        const M3 pr = orthonormal(f2[size_t(cn)].rot);
        q = quatOf(mul(M3{pr[0], pr[3], pr[6], pr[1], pr[4], pr[7], pr[2], pr[5], pr[8]}, orthonormal(f2[size_t(hn)].rot)));
        return true;
    };
    std::array<float, 4> sum{0, 0, 0, 0}, q{};
    const char* own = ownMotionPrefix(type);
    for (int m = 0; m < anim.motionCount(); ++m) {
        if (anim.motionJoints(m) != sk.joints || anim.motionFrames(m) <= 0) continue;
        if (own && anim.motionName(m).rfind(own, 0) != 0) continue;
        for (int f = 1; f <= anim.motionFrames(m); ++f) {
            if (!onChest(m, f, q)) continue;
            if (q[0] * sum[0] + q[1] * sum[1] + q[2] * sum[2] + q[3] * sum[3] < 0) for (float& v : q) v = -v;
            for (int i = 0; i < 4; ++i) sum[size_t(i)] += q[size_t(i)];
        }
    }
    const float l = std::sqrt(sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2] + sum[3] * sum[3]);
    if (l <= 0 || anim.motionJoints(motion) != sk.joints || !onChest(motion, std::clamp(frame, 1, std::max(1, anim.motionFrames(motion))), q)) return -1;
    const float d = std::fabs(q[0] * sum[0] + q[1] * sum[1] + q[2] * sum[2] + q[3] * sum[3]) / l;
    return 2 * std::acos(std::clamp(d, 0.0f, 1.0f)) * 57.29578f;
}

namespace {
GameRig buildGameRigNow(const CreatureAnimations& anim, int type);
}

// menulag (2026-12-22): built once per process per type and game data (every view built every replaced type's again,
// its standing frame searched over all its motions: ~0.6 s of the menu's frames a view with the HOTD2 pack). The key: the
// type, its skeleton (models, offsets, joints, parents) and the motions' frame counts; HOTD_RIG_STAND_REF in the key too
GameRig buildGameRig(const CreatureAnimations& anim, int type)
{
    if (type < 0 || type >= anim.typeCount()) return buildGameRigNow(anim, type);
    std::ostringstream k;
    k.precision(9);
    k << type << '|' << anim.typeCount() << '|' << anim.motionCount() << '|' << (std::getenv("HOTD_RIG_STAND_REF") ? 1 : 0);
    for (const SkeletonNode& n : anim.skeleton(type).nodes)
        k << '|' << n.model << ',' << n.offset[0] << ',' << n.offset[1] << ',' << n.offset[2] << ',' << n.joint << ',' << n.parent << ',' << n.flag
          << ',' << anim.partClass(type, n.joint);
    uint64_t frames = 1469598103934665603ull;
    for (int m = 0; m < anim.motionCount(); ++m) frames = (frames ^ uint64_t(anim.motionFrames(m))) * 1099511628211ull;
    k << '|' << frames;
    static std::mutex mu;
    static std::map<std::string, GameRig> cache;
    {
        std::lock_guard<std::mutex> lk(mu);
        if (auto it = cache.find(k.str()); it != cache.end()) return it->second;
    }
    GameRig g = buildGameRigNow(anim, type);
    std::lock_guard<std::mutex> lk(mu);
    return cache.emplace(k.str(), std::move(g)).first->second;
}

namespace {
GameRig buildGameRigNow(const CreatureAnimations& anim, int type)
{
    auto cls = [&](int j) { return anim.partClass(type, j); };
    const Skeleton& sk = anim.skeleton(type);
    const GameRig rest = buildGameRig(type, sk, cls);
    if (!rest.ok) return rest;
    int bestM = -1, bestF = 1;
    std::vector<Xform> pose;
    bestStanding(anim, type, rest, nullptr, bestM, bestF);
    if (bestM >= 0) {
        anim.pose(type, bestM, bestF, pose);
        if (!std::getenv("HOTD_RIG_STAND_REF")) neutralReference(anim, type, sk, rest, pose);   // (testing: the standing frame as it is)
        GameRig g = buildGameRig(type, sk, cls, &pose);
        g.standMotion = bestM;
        return g;
    }
    return rest;   // (no standing frame found: the rest pose; the caller logs standMotion -1)
}
} // namespace

M3 creatureToRig(const GameRig& g)
{
    // rows: the creature's right, up, front -> the rig's x, y, z
    return {g.right[0], g.right[1], g.right[2], g.up[0], g.up[1], g.up[2], g.fwd[0], g.fwd[1], g.fwd[2]};
}

// ---- the rig file ----
namespace {
// rigfix (2026-12-20, "the heads and necks look broken"): rigs whose parts are skinned rigidly (each corner on one
// bone, as most game rips) may carry the neck in the head's mesh. HOTD1 turns its heads at run time up to 45 degrees
// each way to look at the player (body_look_at: the zombies' eyes, the people in cut-scenes): a rigid neck then
// twisted out of the collar. So such a neck band is blended toward the chest: fully the chest's at its lowest corner,
// fully the head's at the band's top. Corners the file already spreads over several bones are left as they are.
// rigqa (2026-12-21, QA #1 / #2: "lower jaws snap out of place on every HOTD2 rig body"; triangles stretched up to
// 876 x): the band was every head corner on the chest's side of the head joint, and the same at the waist (the chest's
// corners below the chest joint toward the hips). The HOTD2 heads' joints sit mid-head with the neck in the CHEST's
// mesh: that set was the jaw, the mouth and the chin, dragged toward the collar; and the waist blend stretched the
// skirts and coats (rig_audit: hito_baba 262 x, hou 876 x, the Magician's head 103 x). Now:
//  - the waist is never blended (the file's own weights there: the HOTD2 bodies carry their own chest / hips band);
//  - only a true neck band is blended. The head mesh's lowest slice (kSlice of its height) must surround the axis
//    through the head joint toward the chest, be narrower than the head (kNarrow of its widest reach from the axis: a
//    neck, not a jaw line) and go down into the chest's mesh (the chest's corners round it, within the head's widest
//    reach from the axis, reach above its lowest corner: a neck set in the collar) with none of the chest's mesh rising
//    inside it (that neck is the chest's: the tube is a helmet's rim round it, HOTD2's Adventure Armor). A bottom
//    that lies to one side of the axis (a chin, a jaw, hair), is as wide as the head, hangs above the collar or rings
//    the chest's own neck is no neck: the head stays rigid, as HOTD2's own motions turn it;
//  - the band runs from the lowest corner up to the lowest corner wider than that tube (kWide x its radius: the jaw
//    line, the chin), at most kBand of the head's height; only corners within the tube's width and behind the face
//    (kFaceFront of the head's height in front of the axis: rig.h's audit measures the face from there) are blended
float bandAxisLateral(const V3& toward, float fz, V3& e1, V3& e2)
{
    const V3 front{0, 0, fz};
    e1 = sub(front, scl(toward, dot(front, toward)));
    if (len(e1) < 1e-3f) e1 = cross(toward, V3{1, 0, 0});
    e1 = scl(e1, 1 / len(e1));
    e2 = cross(toward, e1);
    return len(e2);
}
void smoothJoints(RigModel& rig, float fz)
{
    constexpr float kSlice = 0.1f, kWide = 1.25f, kBand = 0.2f, kSurround = 0.25f, kNarrow = 0.6f;
    const size_t n = rig.bind.size();
    if (rig.boneRegion.size() != rig.bones.size()) return;
    const int cb = rig.boneOfRole[kHead], pb = rig.boneOfRole[kChest];
    if (cb < 0 || pb < 0) return;
    const V3 pivot = rig.bones[size_t(cb)].rest;
    V3 toward = sub(rig.bones[size_t(pb)].rest, pivot);
    if (len(toward) < 1e-6f) return;
    toward = scl(toward, 1 / len(toward));
    V3 e1, e2;
    bandAxisLateral(toward, fz, e1, e2);
    // the head's and the chest's rigid corners: d along the axis toward the chest, r away from it
    struct Pt { size_t c; float d, u, v, r; };
    std::vector<Pt> pts, chest;
    float low = -1e30f, top = 1e30f;
    for (size_t c = 0; c < n; ++c) {
        const size_t t = c / 3;
        if (t < rig.triVariant.size() && rig.triVariant[t] >= 0) continue;
        const ImportSkin::Corner& w = rig.corners[c];
        int best = 0;
        for (int k = 1; k < 4; ++k)
            if (w.w[k] > w.w[best]) best = k;
        if (w.w[best] < 0.99f || w.j[best] >= rig.bones.size()) continue;
        const int region = rig.boneRegion[w.j[best]];
        if (region != kHead && region != kChest) continue;
        const V3 o = sub(rig.bind[c], pivot);
        const float d = dot(o, toward), u = dot(o, e1), v = dot(o, e2);
        (region == kHead ? pts : chest).push_back({c, d, u, v, std::sqrt(u * u + v * v)});
        if (region == kHead) low = std::max(low, d), top = std::min(top, d);
    }
    const float height = low - top;
    if (pts.empty() || height < 1e-5f) return;
    // the lowest slice: its reach from the axis and whether it lies all round it
    float reach = 0, widest = 0, umin = 1e30f, umax = -1e30f, vmin = 1e30f, vmax = -1e30f;
    for (const Pt& p : pts) {
        widest = std::max(widest, p.r);
        if (p.d >= low - kSlice * height) {
            reach = std::max(reach, p.r);
            umin = std::min(umin, p.u), umax = std::max(umax, p.u), vmin = std::min(vmin, p.v), vmax = std::max(vmax, p.v);
        }
    }
    const float m = kSurround * reach;
    // the chest's mesh round the tube (within the head's widest reach) reaches above the head's lowest corner: a
    // collar; the chest's mesh INSIDE the tube rises a slice into it: the neck is the chest's (a helmet's rim round it)
    bool collar = false, chestNeck = false;
    for (const Pt& p : chest) {
        collar = collar || (p.r > reach && p.r <= widest && p.d < low);
        chestNeck = chestNeck || (p.r < reach && p.d < low - kSlice * height);
    }
    if (reach < 1e-6f || reach > kNarrow * widest || !(umin < -m && umax > m && vmin < -m && vmax > m) || !collar || chestNeck) {
        ++rig.bandsRefused;
        return;
    }
    float bandTop = low - kBand * height;
    for (const Pt& p : pts)
        if (p.r > kWide * reach) bandTop = std::max(bandTop, p.d);
    const float depth = low - bandTop;
    if (depth < 1e-5f) return;
    size_t count = 0;
    for (const Pt& p : pts) {
        if (p.d <= bandTop || p.r > kWide * reach || p.u > kFaceFront * height) continue;
        ImportSkin::Corner& w = rig.corners[p.c];
        int best = 0;
        for (int k = 1; k < 4; ++k)
            if (w.w[k] > w.w[best]) best = k;
        const float s = std::clamp((p.d - bandTop) / depth, 0.0f, 1.0f);
        const uint16_t own = w.j[best];
        w = ImportSkin::Corner{{own, uint16_t(pb), 0, 0}, {1 - s, s, 0, 0}};
        ++count;
    }
    rig.smoothed += count;
    rig.neckStub = count;
}
} // namespace

std::vector<V3> smoothNormals(const std::vector<V3>& corners, const std::vector<int>& groups, float creaseDeg)
{
    const size_t nc = corners.size() - corners.size() % 3, nt = nc / 3;
    std::vector<V3> out(corners.size(), V3{0, 0, 0});
    // the faces: their area-weighted normal (the cross product) and its direction
    std::vector<V3> fw(nt), fu(nt);
    for (size_t t = 0; t < nt; ++t) {
        fw[t] = cross(sub(corners[t * 3 + 1], corners[t * 3]), sub(corners[t * 3 + 2], corners[t * 3]));
        const float l = len(fw[t]);
        fu[t] = l > 0 ? scl(fw[t], 1 / l) : V3{0, 0, 0};
    }
    // the corners sorted by (group, point): the ones on the same point (exactly: a file's seams repeat its points) side by side
    auto group = [&](size_t c) { return c / 3 < groups.size() ? groups[c / 3] : -1; };
    std::vector<uint32_t> order(nc);
    for (size_t c = 0; c < nc; ++c) order[c] = uint32_t(c);
    auto key = [&](uint32_t c) { return std::array<float, 4>{float(group(c)), corners[c][0], corners[c][1], corners[c][2]}; };
    std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) {   // (ties by index: a triangle's corners together)
        const auto ka = key(a), kb = key(b);
        return ka < kb || (ka == kb && a < b);
    });
    const float cosCrease = std::cos(creaseDeg * 3.14159265f / 180.0f);
    for (size_t g0 = 0; g0 < nc;) {
        size_t g1 = g0 + 1;
        while (g1 < nc && key(order[g1]) == key(order[g0])) ++g1;
        for (size_t i = g0; i < g1; ++i) {
            const size_t c = order[i], t = c / 3;
            if (dot(fu[t], fu[t]) == 0) continue;   // (degenerate: no face to smooth from)
            V3 s{0, 0, 0};
            for (size_t j = g0; j < g1; ++j) {
                const size_t u = order[j] / 3;
                if (j > g0 && order[j - 1] / 3 == u) continue;   // (a triangle with two corners here: once)
                if (dot(fu[t], fu[u]) >= cosCrease) s = add(s, fw[u]);
            }
            const float l = len(s);
            out[c] = l > 0 ? scl(s, 1 / l) : fu[t];
        }
        g0 = g1;
    }
    return out;
}

bool buildRig(const ImportModel& im, const RigOptions& opt, float fz, RigModel& out, std::string& err)
{
    if (!im.skin || im.skin->joints.empty()) { err = "no skin (joints and weights): export the mesh with its armature (docs/rigged_characters.md)"; return false; }
    const ImportSkin& sk = *im.skin;
    if (sk.joints.size() > 256) { err = std::to_string(sk.joints.size()) + " joints (256 at most)"; return false; }
    if (im.tris.empty() || sk.corners.size() != im.tris.size() * 3) { err = "no skinned triangles"; return false; }
    const size_t n = sk.joints.size();
    // rigfix (wounds): the variant meshes (damage_<role> / stump_<role> nodes, or the mod.ini's damage.<role> = <node>)
    std::map<std::string, int> variantOfNode;   // node name (lower case) -> 2 x role + kind
    std::map<std::string, int> stageOfNode;     // the further damage stages' nodes -> stage
    for (int r = 0; r < kRoles; ++r)
        for (int s = 2; s <= kStageEmpty; ++s) {
            const std::string name = std::string(s == kStageEmpty ? "empty_" : s == kStageShort ? "damageshort_" : s == 2 ? "damage2_" : "damage3_") + roleName(r);
            variantOfNode[name] = 2 * r;
            stageOfNode[name] = s;
        }
    for (int r = 0; r < kRoles; ++r)
        for (int kind = 0; kind < 2; ++kind) {
            const std::string key = std::string(kind ? "stump" : "damage") + "." + roleName(r);
            variantOfNode[std::string(kind ? "stump_" : "damage_") + roleName(r)] = 2 * r + kind;
            variantOfNode[key] = 2 * r + kind;
            if (auto o = opt.variants.find(key); o != opt.variants.end()) variantOfNode[lower(o->second)] = 2 * r + kind;
        }
    std::vector<int> triVariant(im.tris.size(), -1);
    for (size_t t = 0; t < triVariant.size() && t < sk.triNode.size(); ++t)
        if (auto v = variantOfNode.find(lower(sk.triNode[t])); v != variantOfNode.end()) triVariant[t] = v->second;
    std::vector<int> weighted(n, 0);
    for (size_t ci = 0; ci < sk.corners.size(); ++ci) {
        if (triVariant[ci / 3] >= 0) continue;   // (the variants do not count for the head's bulk)
        const ImportSkin::Corner& c = sk.corners[ci];
        int best = 0;
        for (int k = 1; k < 4; ++k)
            if (c.w[k] > c.w[best]) best = k;
        if (c.j[best] < n) ++weighted[c.j[best]];
    }
    float urot[9];
    importRotation(opt.rotation, urot);
    const bool userTurn = opt.rotation[0] != 0 || opt.rotation[1] != 0 || opt.rotation[2] != 0;
    for (int attempt = 0; attempt < 2; ++attempt) {
        out = RigModel{};
        out.facingTurned = attempt == 1;
        // glTF (right-handed, +z the front) -> the game (left-handed, forwardZ the front): z to the front, x mirrored
        const M3 base{-fz, 0, 0, 0, 1, 0, 0, 0, fz};
        const M3 turn = out.facingTurned ? M3{-1, 0, 0, 0, 1, 0, 0, 0, -1} : ident();
        M3 u;
        std::copy(urot, urot + 9, u.begin());
        out.conv = mul(u, mul(turn, base));
        out.userScale = opt.scale > 0 ? opt.scale : 1;
        out.fold = opt.fold;
        out.roll.assign(n, 0.0f);
        for (size_t i = 0; i < n; ++i)
            if (auto rl = opt.roll.find(lower(sk.joints[i].name)); rl != opt.roll.end()) out.roll[i] = rl->second;
        out.bones.resize(n);
        for (size_t i = 0; i < n; ++i) {
            RigBone& b = out.bones[i];
            b.name = sk.joints[i].name;
            b.parent = sk.joints[i].parent;
            b.rest = mv(out.conv, V3{sk.joints[i].rest[12], sk.joints[i].rest[13], sk.joints[i].rest[14]});
        }
        for (size_t i = 0; i < n; ++i) {
            int d = 0;
            for (int p = out.bones[i].parent; p >= 0 && d < 4096; p = out.bones[size_t(p)].parent) ++d;
            out.bones[i].depth = float(d);
        }
        const std::vector<int> roles = mapBones(out.bones, weighted, fz, opt.joints, out.log);
        out.boneOfRole.fill(-1);
        for (size_t i = 0; i < n; ++i) {
            out.bones[i].role = roles[i];
            if (roles[i] != kNoRole && out.boneOfRole[size_t(roles[i])] < 0) out.boneOfRole[size_t(roles[i])] = int(i);
            if (roles[i] == kNoRole) out.unmapped.push_back(out.bones[i].name);
        }
        // the toes point backward (a file made facing away): turned half round, once (not when the mod.ini turns it)
        float dz = 0;
        for (int s = 0; s < 2; ++s) {
            const int f = out.boneOfRole[size_t(s ? kFootR : kFootL)], t = out.boneOfRole[size_t(s ? kToeR : kToeL)];
            if (f >= 0 && t >= 0) dz += out.bones[size_t(t)].rest[2] - out.bones[size_t(f)].rest[2];
        }
        if (attempt == 0 && !userTurn && dz * fz < 0) continue;
        break;
    }
    if (out.boneOfRole[kHips] < 0) { err = "no hips found (name a bone \"hips\", or add joint.<bone> = hips to mod.ini)"; return false; }
    out.order.resize(n);
    for (size_t i = 0; i < n; ++i) out.order[i] = int(i);
    std::stable_sort(out.order.begin(), out.order.end(), [&](int a, int b) { return out.bones[size_t(a)].depth < out.bones[size_t(b)].depth; });
    // the corners in game space; the conversion mirrors (det < 0): each triangle turned over to face out again
    out.bind.resize(sk.corners.size());
    out.corners = sk.corners;
    for (size_t i = 0; i < im.tris.size(); ++i)
        for (int k = 0; k < 3; ++k) {
            const float* p = im.tris[i].p[k];
            out.bind[i * 3 + size_t(k)] = mv(out.conv, V3{p[0], p[1], p[2]});
        }
    if (det(out.conv) < 0)
        for (size_t i = 0; i + 2 < out.bind.size(); i += 3) {
            std::swap(out.bind[i + 1], out.bind[i + 2]);
            std::swap(out.corners[i + 1], out.corners[i + 2]);
        }
    // smooth: the corners' normals at rest, in the bind's order. The file's NORMAL turned by conv (a rotation, mirrored or
    // not: its inverse transpose is itself, and the swap above keeps the faces' winding on the same side); a triangle
    // without one (or a zero one) takes the normal made from the rest mesh
    {
        const bool mirrored = det(out.conv) < 0;
        std::vector<V3> made;
        auto madeAt = [&](size_t c) {   // (made once, on the first corner that needs it)
            if (made.empty()) made = smoothNormals(out.bind, triVariant);
            ++out.madeNormals;
            return made[c];
        };
        out.bindN.resize(out.bind.size());
        const bool fileN = !std::getenv("HOTD_RIG_MADE_NORMALS");   // (testing: HOTD_RIG_MADE_NORMALS=1, made ones for every corner)
        for (size_t i = 0; i < im.tris.size(); ++i)
            for (int k = 0; k < 3; ++k) {
                const size_t c = i * 3 + size_t(mirrored && k ? 3 - k : k);
                const ImportModel::Tri& t = im.tris[i];
                const V3 n = t.hasN && fileN ? mv(out.conv, V3{t.n[k][0], t.n[k][1], t.n[k][2]}) : V3{0, 0, 0};
                const float l = len(n);
                out.bindN[c] = l > 1e-6f ? scl(n, 1 / l) : madeAt(c);
            }
        if (out.madeNormals) out.log.push_back("; " + std::to_string(out.madeNormals) + " corners without a file normal: smooth normals made (60-degree crease)");
    }
    out.skin = im.skin;
    // rigfix (wounds): the regions (a bone: its nearest driven role at or above it) and the variants
    out.boneRegion.assign(n, kNoRole);
    for (int b : out.order) {
        const int r = out.bones[size_t(b)].role, p = out.bones[size_t(b)].parent;
        out.boneRegion[size_t(b)] = driven(r) ? r : p >= 0 ? out.boneRegion[size_t(p)] : kNoRole;
    }
    const size_t nt = out.corners.size() / 3;
    out.triRegion.assign(nt, kNoRole);
    out.triVariant = triVariant;
    out.triVariant.resize(nt, -1);
    out.triStage.assign(nt, 0);
    for (size_t t = 0; t < nt && t < sk.triNode.size(); ++t)
        if (const int v = out.triVariant[t]; v >= 0 && !(v & 1)) {
            const auto s = stageOfNode.find(lower(sk.triNode[t]));
            out.triStage[t] = uint8_t(s == stageOfNode.end() ? 1 : s->second);
            out.stages[size_t(v / 2)] |= uint8_t(1u << out.triStage[t]);
        }
    if (sk.triLoop.size() == nt) out.triLoop = sk.triLoop;   // fxanim: the loop attachments' frames (hideLoopFrames)
    for (size_t t = 0; t < nt; ++t) {
        int reg[3];
        for (int k = 0; k < 3; ++k) {
            const ImportSkin::Corner& c = out.corners[t * 3 + size_t(k)];
            int best = 0;
            for (int q = 1; q < 4; ++q)
                if (c.w[q] > c.w[best]) best = q;
            reg[k] = c.j[best] < n ? out.boneRegion[c.j[best]] : kNoRole;
        }
        out.triRegion[t] = reg[1] == reg[2] ? reg[1] : reg[0];
        // h2body (user 2026-12-22: open gaps): a mesh node `belt`: the cloth between parts (a waist, a coat's hem, a skirt), its corners
        // on several of them: it belongs to none, so it stays when one is swapped for its wounded look
        if (t < sk.triNode.size() && lower(sk.triNode[t]) == "belt") out.triRegion[t] = kNoRole;
        if (const int v = out.triVariant[t]; v >= 0) {
            (v & 1 ? out.hasStump : out.hasDamage)[size_t(v / 2)] = true;
            out.anyVariant = true;
        }
    }
    // h2car (held gun): the mesh node `gun`, on the part its triangles' region names (most of them)
    std::array<size_t, kRoles> heldOn{};
    bool grip = false;
    for (size_t t = 0; t < nt && t < sk.triNode.size(); ++t)
        if (const std::string nm = lower(sk.triNode[t]); (nm == "gun" || nm == "grip") && out.triVariant[t] < 0) {
            grip = grip || nm == "grip";
            if (out.triHeld.empty()) out.triHeld.assign(nt, 0);
            out.triHeld[t] = 1;
            if (out.triRegion[t] != kNoRole) ++heldOn[size_t(out.triRegion[t])];
        }
    if (!out.triHeld.empty()) {
        const auto most = std::max_element(heldOn.begin(), heldOn.end());
        out.heldRole = *most ? int(most - heldOn.begin()) : kNoRole;
        if (grip && out.heldRole != kNoRole) {
            out.triBare.assign(nt, 0);
            for (size_t t = 0; t < nt; ++t) out.triBare[t] = out.triRegion[t] == out.heldRole && !out.triHeld[t] && out.triVariant[t] < 0;
        }
        out.log.push_back(std::string("; gun: ") + std::to_string(std::count(out.triHeld.begin(), out.triHeld.end(), char(1))) +
                          " triangles held on " + (out.heldRole != kNoRole ? roleName(out.heldRole) : "no part") +
                          " (hidden while the game draws that part with its empty hand)");
    }
    if (!std::getenv("HOTD_RIG_LOOSE")) markLoose(out);   // (testing: as before)
    // rigqa (audits): each corner's own bone in the file (rigid on it), before the blend below
    out.fileBone.assign(out.corners.size(), -1);
    for (size_t c = 0; c < out.corners.size(); ++c) {
        const ImportSkin::Corner& w = out.corners[c];
        int best = 0;
        for (int k = 1; k < 4; ++k)
            if (w.w[k] > w.w[best]) best = k;
        if (w.w[best] >= 0.99f && w.j[best] < n) out.fileBone[c] = w.j[best];
    }
    if (!std::getenv("HOTD_RIG_NO_SMOOTH") && opt.blend) smoothJoints(out, fz);   // (testing: HOTD_RIG_NO_SMOOTH=1, the file's weights as they are)
    if (out.smoothed) out.log.push_back("; " + std::to_string(out.smoothed) + " rigidly skinned corners of the head's neck band blended toward the chest");
    if (out.bandsRefused) out.log.push_back("; the head left rigid: its mesh's lowest part is no neck set in the collar (a jaw, a chin; the waist is never blended)");
    for (int r = 0; r < kRoles; ++r)
        if (out.hasDamage[size_t(r)] || out.hasStump[size_t(r)])
            out.log.push_back(std::string("; ") + (out.hasDamage[size_t(r)] ? "damage." : "") + (out.hasDamage[size_t(r)] && out.hasStump[size_t(r)] ? " / " : "") +
                              (out.hasStump[size_t(r)] ? "stump." : "") + roleName(r) + ": the rig's own (shown when the game swaps that part)");
    if (out.facingTurned) out.log.insert(out.log.begin(), "; its toes pointed backward: turned to face the front (rotation = 0, 180, 0 does the same)");
    // rigeng2: the blend bands' triangles (a corner on 2+ bones), skinRig's per-frame choice of dual quaternions
    out.bandTris.clear();
    for (size_t t = 0; t * 3 + 2 < out.corners.size(); ++t)
        for (size_t c = t * 3; c < t * 3 + 3; ++c) {
            int on = 0;
            for (int k = 0; k < 4; ++k) on += out.corners[c].w[k] > 0;
            if (on > 1) { out.bandTris.push_back(uint32_t(t)); break; }
        }
    return true;
}

namespace {
bool readRigFileNow(const std::string& file, const std::vector<ModAttach>& attach, ImportModel& im,
                    std::string& err, std::vector<std::string>* notes);
// menulag (2026-12-22): a rig file read once per process (the view's rigs and the mods' build read the same files, every
// view again: the menu's live attract, its settings pictures, the game). Keyed by the files' paths, sizes and times
// (an edited file is read again); a copy of the read model is handed out (its pictures shared)
struct RigFileCache {
    struct Entry { bool ok = false; std::string err; ImportModel im; std::vector<std::string> notes; };
    std::mutex mu;
    std::map<std::string, std::shared_ptr<const Entry>> map;
};
RigFileCache& rigFileCache()
{
    static RigFileCache c;
    return c;
}
std::string fileStamp(const std::string& path)
{
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    if (ec) return path + "|?";
    const auto t = std::filesystem::last_write_time(path, ec);
    return path + "|" + std::to_string(size) + "|" + std::to_string(ec ? 0LL : (long long)t.time_since_epoch().count());
}
} // namespace

bool readRigFile(const std::string& file, const std::vector<ModAttach>& attach, ImportModel& im,
                 std::string& err, std::vector<std::string>* notes)
{
    std::string key = fileStamp(file);
    for (const ModAttach& at : attach) key += "\n" + at.first + "=" + fileStamp(at.second) + "*" + std::to_string(at.frames);
    RigFileCache& c = rigFileCache();
    std::shared_ptr<const RigFileCache::Entry> e;
    {
        std::lock_guard<std::mutex> lk(c.mu);
        if (auto it = c.map.find(key); it != c.map.end()) e = it->second;
    }
    if (!e) {
        auto fresh = std::make_shared<RigFileCache::Entry>();
        fresh->ok = readRigFileNow(file, attach, fresh->im, fresh->err, &fresh->notes);
        std::lock_guard<std::mutex> lk(c.mu);
        e = c.map.emplace(key, std::move(fresh)).first->second;   // (two readers at once: the first one's kept)
    }
    if (!e->ok) {
        err = e->err;
        return false;
    }
    im = e->im;
    if (im.skin) im.skin = std::make_shared<ImportSkin>(*im.skin);   // (the caller's own skin: never the cache's, changed)
    if (notes) notes->insert(notes->end(), e->notes.begin(), e->notes.end());
    return true;
}

void forgetRigFiles()
{
    std::lock_guard<std::mutex> lk(rigFileCache().mu);
    rigFileCache().map.clear();
}

namespace {
std::mutex gWarmMu;
std::vector<RigFileJob> gWarm;
} // namespace

void setRigWarmList(std::vector<RigFileJob> jobs)
{
    std::set<std::string> keep;
    for (const RigFileJob& j : jobs) keep.insert(j.file);
    {
        RigFileCache& c = rigFileCache();
        std::lock_guard<std::mutex> lk(c.mu);
        for (auto it = c.map.begin(); it != c.map.end();)
            it = keep.count(it->first.substr(0, it->first.find('|'))) ? std::next(it) : c.map.erase(it);
    }
    std::lock_guard<std::mutex> lk(gWarmMu);
    gWarm = std::move(jobs);
}

void warmRigFiles()
{
    std::vector<RigFileJob> jobs;
    {
        std::lock_guard<std::mutex> lk(gWarmMu);
        jobs = gWarm;
    }
    util::parallelFor(jobs.size(), util::loadThreads(true), [&](size_t i) {   // (perf: one file a thread; the cache has its lock)
        ImportModel im;
        std::string err;
        readRigFile(jobs[i].file, jobs[i].attach, im, err);   // (a failure is said where the file is used)
    });
}

namespace {
bool readRigFileNow(const std::string& file, const std::vector<ModAttach>& attach, ImportModel& im,
                    std::string& err, std::vector<std::string>* notes)
{
    if (!readGltf(file, im, err, true)) return false;
    if (attach.empty() || !im.skin) return true;
    auto sk = std::make_shared<ImportSkin>(*im.skin);
    for (const ModAttach& at : attach) {
        const std::string& key = at.first;
        // fxanim: attach_frames.<bone> = N: the file a pattern (frameFile), its N files in turn
        const std::string stem = lower(std::filesystem::path(at.second).stem().string());
        const bool held = stem == "gun" || stem == "grip";
        const int frames = at.frames > 1 && !frameFile(at.second, 0).empty() ? at.frames : 1;
        // the bone: its name, else the number its name starts with ("07" -> "07_node")
        int j = -1;
        const bool num = !key.empty() && key.find_first_not_of("0123456789") == std::string::npos;
        for (size_t i = 0; i < sk->joints.size() && j < 0; ++i) {
            const std::string nm = lower(sk->joints[i].name);
            if (nm == key) j = int(i);
            else if (num) {
                size_t k = 0;
                while (k < nm.size() && std::isdigit(static_cast<unsigned char>(nm[k]))) ++k;
                if (k > 0 && std::atoi(nm.substr(0, k).c_str()) == std::atoi(key.c_str())) j = int(i);
            }
        }
        size_t trisBefore = 0;
        for (int f = 0; f < frames; ++f) {
        const std::string path = frames > 1 ? frameFile(at.second, f) : at.second;
        ImportModel a;
        std::string e2;
        if (j < 0 || !readGltf(path, a, e2)) {
            if (notes) notes->push_back(std::string(1, kLogProblem) + "; attach." + key + " = " + path + ": " + (j < 0 ? std::string("no such bone") : e2) + " (left out)");
            continue;
        }
        if (f == 0) trisBefore = im.tris.size();
        const float* m = sk->joints[size_t(j)].rest;   // (column-major: the bone's rest in the file's space)
        const int m0 = int(im.mats.size());
        im.mats.insert(im.mats.end(), a.mats.begin(), a.mats.end());
        for (ImportModel::Tri t : a.tris) {
            if (t.mat >= 0) t.mat += m0;
            for (int c = 0; c < 3; ++c) {
                const float p[3] = {t.p[c][0], t.p[c][1], t.p[c][2]}, n[3] = {t.n[c][0], t.n[c][1], t.n[c][2]};
                for (int r = 0; r < 3; ++r) {
                    t.p[c][r] = m[r] * p[0] + m[4 + r] * p[1] + m[8 + r] * p[2] + m[12 + r];
                    t.n[c][r] = m[r] * n[0] + m[4 + r] * n[1] + m[8 + r] * n[2];
                }
            }
            im.tris.push_back(t);
            for (int c = 0; c < 3; ++c) sk->corners.push_back(ImportSkin::Corner{{uint16_t(j), 0, 0, 0}, {1, 0, 0, 0}});
            sk->triNode.push_back(held ? stem : "attach." + key);   // (a held gun, as the mesh node `gun`)
            if (frames > 1 || !sk->triLoop.empty()) {
                sk->triLoop.resize(im.tris.size() - 1, 0);
                sk->triLoop.push_back(frames > 1 ? uint32_t(frames) << 16 | uint32_t(f) : 0);
            }
        }
        if (notes && frames == 1) notes->push_back("; attach." + key + ": " + std::to_string(a.tris.size()) + " triangles on " + sk->joints[size_t(j)].name);
        if (notes && frames > 1 && f == frames - 1)
            notes->push_back("; attach." + key + ": a loop of " + std::to_string(frames) + " models, " + std::to_string(im.tris.size() - trisBefore) +
                             " triangles in all on " + sk->joints[size_t(j)].name + " (one drawn a frame: the game's frame counter mod " + std::to_string(frames) + ")");
        }
    }
    if (!sk->triLoop.empty()) sk->triLoop.resize(im.tris.size(), 0);
    im.skin = sk;
    return true;
}
} // namespace

namespace {
bool loadRigNow(const std::string& file, const RigOptions& opt, float fz, RigModel& out, std::string& err);
}

// menulag (2026-12-22): a rig built once per process for its file, options and facing (every view built every rig again:
// ~0.6 s of the menu's frames a view with the HOTD2 pack); a copy handed out
bool loadRig(const std::string& file, const RigOptions& opt, float fz, RigModel& out, std::string& err)
{
    std::ostringstream k;
    k.precision(9);
    k << fileStamp(file) << '|' << fz << '|' << opt.scale << '|' << opt.rotation[0] << ',' << opt.rotation[1] << ',' << opt.rotation[2]
      << '|' << opt.fold << opt.blend;
    for (const auto& [a, b] : opt.joints) k << "|j" << a << '=' << b;
    for (const auto& [a, b] : opt.variants) k << "|v" << a << '=' << b;
    for (const auto& [a, b] : opt.roll) k << "|r" << a << '=' << b;
    for (const ModAttach& at : opt.attach) k << "|a" << at.first << '=' << fileStamp(at.second) << '*' << at.frames;
    struct Built { bool ok = false; std::string err; RigModel m; };
    static std::mutex mu;
    static std::map<std::string, std::shared_ptr<const Built>> cache;
    std::shared_ptr<const Built> e;
    {
        std::lock_guard<std::mutex> lk(mu);
        if (auto it = cache.find(k.str()); it != cache.end()) e = it->second;
    }
    if (!e) {
        auto fresh = std::make_shared<Built>();
        fresh->ok = loadRigNow(file, opt, fz, fresh->m, fresh->err);
        std::lock_guard<std::mutex> lk(mu);
        e = cache.emplace(k.str(), std::move(fresh)).first->second;
    }
    if (!e->ok) {
        err = e->err;
        return false;
    }
    out = e->m;
    return true;
}

namespace {
bool loadRigNow(const std::string& file, const RigOptions& opt, float fz, RigModel& out, std::string& err)
{
    ImportModel im;
    std::vector<std::string> notes;
    if (!readRigFile(file, opt.attach, im, err, &notes)) return false;   // (rigfix: its attach.<bone> models too)
    if (!buildRig(im, opt, fz, out, err)) { err = file + ": " + err; return false; }
    out.log.insert(out.log.end(), notes.begin(), notes.end());
    out.file = file;
    return true;
}
} // namespace

// ---- the retarget ----
bool personRightHand(int type)
{
    return type == 2 || type == 13 || type == 15 || type == 34 || type == 60 || type == 67 || type == 78 || (type >= 17 && type <= 27 && type != 18 && type != 24) || type == 49;
}

float ownHeight(const RigModel& rig, const Fit& fit)
{
    return rig.ownSize && !fit.nodeMode && rig.userScale == 1 && fit.k > 1.0f ? 1.0f / fit.k : 1.0f;
}

namespace {
// the rig's hand lies along its forearm at rest (false: built off it, as HOTD1's people's right hands; or no hand); off: how its
// middle lies beside the arm's line
bool handAlongArm(const RigModel& rig, int hand, int forearm, V3& off)
{
    const int h = rig.boneOfRole[size_t(hand)], f = rig.boneOfRole[size_t(forearm)];
    if (h < 0 || f < 0 || rig.corners.size() < rig.bind.size()) return false;
    V3 at{0, 0, 0};
    int n = 0;
    for (size_t i = 0; i < rig.bind.size(); ++i)
        if (rig.corners[i].w[0] > 0.5f && int(rig.corners[i].j[0]) == h) at = add(at, rig.bind[i]), ++n;
    if (n == 0) return false;
    const V3 way = sub(scl(at, 1.0f / float(n)), rig.bones[size_t(h)].rest), arm = sub(rig.bones[size_t(h)].rest, rig.bones[size_t(f)].rest);
    off = sub(way, scl(arm, dot(way, arm) / std::max(dot(arm, arm), 1e-9f)));
    return dot(way, arm) > 0.7071f * len(way) * len(arm);
}
}   // namespace

Fit fitRig(const RigModel& rig, const GameRig& game)
{
    Fit f;
    // the rig's space laid on the standing body's axes (B), then each bone's rest direction turned onto its part's
    const M3 cr = creatureToRig(game);
    f.B = {cr[0], cr[3], cr[6], cr[1], cr[4], cr[7], cr[2], cr[5], cr[8]};
    const size_t n = rig.bones.size();
    auto rb = [&](int r) { return rig.boneOfRole[size_t(r)]; };
    auto rp = [&](int r) { return rig.bones[size_t(rb(r))].rest; };
    // rigfix (2026-12-20, "the Magician lies flat"): a rest that is the HOTD skeletons' own angles-0 pose (the HOTD2
    // bosses' files: every part along its +x, the head the same way as the shins, not a body shape) is laid on the game
    // type's own angles-0 rest (every part unturned) instead of its standing frame: the rig's axes onto the game rest's by
    // the chest -> head way and the thighs' left -> right way, each bone's way onto its part's rest way
    {
        const int sh = rb(kThighL) >= 0 && rb(kShinL) >= 0 ? kThighL : kThighR;
        if (rb(kChest) >= 0 && rb(kHead) >= 0 && rb(sh) >= 0 && rb(sh + 1) >= 0) {
            const V3 up = sub(rp(kHead), rp(kChest)), leg = sub(rp(sh + 1), rp(sh));
            f.fromRest = len(up) > 1e-6f && len(leg) > 1e-6f && dot(up, leg) / (len(up) * len(leg)) > 0.5f;
        }
    }
    auto refPos = [&](int node) { return f.fromRest ? game.restPos[size_t(node)] : game.standPos[size_t(node)]; };
    auto refDir = [&](int r, int nx) -> V3 {
        if (!f.fromRest) return game.dir[size_t(r)];
        const int a = game.nodeOfRole[size_t(r)], b = nx >= 0 ? game.nodeOfRole[size_t(nx)] : -1;
        return a >= 0 && b >= 0 ? sub(game.restPos[size_t(b)], game.restPos[size_t(a)]) : V3{0, 0, 0};
    };
    if (f.fromRest) {
        // B from two ways in both rests: up (chest -> head) and across (thigh_l -> thigh_r, else the upper arms)
        auto frame = [](V3 u, V3 a) {   // columns: across (made square to up), up, their cross
            u = scl(u, 1 / std::max(len(u), 1e-9f));
            a = sub(a, scl(u, dot(a, u)));
            a = scl(a, 1 / std::max(len(a), 1e-9f));
            const V3 c = cross(a, u);
            return M3{a[0], u[0], c[0], a[1], u[1], c[1], a[2], u[2], c[2]};
        };
        const int al = rb(kThighL) >= 0 && rb(kThighR) >= 0 ? kThighL : kUpperArmL, ar = al == kThighL ? kThighR : kUpperArmR;
        const int gc = game.nodeOfRole[kChest], gh = game.nodeOfRole[kHead], gl = game.nodeOfRole[size_t(al)], gr = game.nodeOfRole[size_t(ar)];
        if (rb(al) >= 0 && rb(ar) >= 0 && gc >= 0 && gh >= 0 && gl >= 0 && gr >= 0) {
            const M3 fr = frame(sub(rp(kHead), rp(kChest)), sub(rp(ar), rp(al)));
            const M3 fg = frame(sub(refPos(gh), refPos(gc)), sub(refPos(gr), refPos(gl)));
            const M3 frT{fr[0], fr[3], fr[6], fr[1], fr[4], fr[7], fr[2], fr[5], fr[8]};
            f.B = mul(fg, frT);
        } else {
            f.fromRest = false;
        }
    }
    for (M3& a : f.align) a = f.B;
    std::array<bool, kRoles> set{};
    for (int r = 0; r < kRoles; ++r) {
        int nx = nextRole(r);
        if (r == kChest && rb(kHead) < 0) nx = kNeck;
        const V3 gd = refDir(r, nx);
        if (nx == kNoRole || rb(r) < 0 || rb(nx) < 0 || len(gd) < 1e-6f) continue;
        f.align[size_t(r)] = mul(arcRotation(mv(f.B, sub(rp(nx), rp(r))), gd), f.B);
        set[size_t(r)] = true;
    }
    // the hips: their way down to the knees (the shins' middle), so a rig whose rest is not standing lies right too
    {
        const int kl = rb(kShinL), kr = rb(kShinR), gl = game.nodeOfRole[kShinL], gr = game.nodeOfRole[kShinR], gh = game.nodeOfRole[kHips];
        if (rb(kHips) >= 0 && kl >= 0 && kr >= 0 && gl >= 0 && gr >= 0 && gh >= 0) {
            const V3 rd = sub(scl(add(rig.bones[size_t(kl)].rest, rig.bones[size_t(kr)].rest), 0.5f), rp(kHips));
            const V3 gd = sub(scl(add(refPos(gl), refPos(gr)), 0.5f), refPos(gh));
            if (len(rd) > 1e-6f && len(gd) > 1e-6f) f.align[kHips] = mul(arcRotation(mv(f.B, rd), gd), f.B);
        }
    }
    // rigfix (bone roll). fold = on: a limb bent in both rests (the rig's and the game's reference, 15 degrees or more)
    // is rolled about the game part's way so it bends in the game limb's plane (the elbow / knee folds the game's way);
    // then the mod.ini's roll.<bone> = <degrees> about the bone's own rest way
    auto turnAbout = [](V3 ax, float rad) {
        ax = scl(ax, 1 / std::max(len(ax), 1e-9f));
        const float c = std::cos(rad), s = std::sin(rad), t = 1 - c, x = ax[0], y = ax[1], z = ax[2];
        return M3{t * x * x + c, t * x * y - s * z, t * x * z + s * y, t * x * y + s * z, t * y * y + c, t * y * z - s * x,
                  t * x * z - s * y, t * y * z + s * x, t * z * z + c};
    };
    if (rig.fold)
        for (int base : {int(kUpperArmL), int(kUpperArmR), int(kThighL), int(kThighR)}) {
            const int a = rb(base), b = rb(base + 1), c = rb(base + 2);
            const int ga = game.nodeOfRole[size_t(base)], gb = game.nodeOfRole[size_t(base + 1)], gc = game.nodeOfRole[size_t(base + 2)];
            if (a < 0 || b < 0 || c < 0 || ga < 0 || gb < 0 || gc < 0 || !set[size_t(base)] || !set[size_t(base + 1)]) continue;
            const V3 ru = sub(rp(base + 1), rp(base)), rv = sub(rp(base + 2), rp(base + 1));
            const V3 gu = sub(game.standPos[size_t(gb)], game.standPos[size_t(ga)]), gv = sub(game.standPos[size_t(gc)], game.standPos[size_t(gb)]);
            const V3 nr = cross(ru, rv), ng = cross(gu, gv);
            const float sinMin = 0.2588f;   // (15 degrees)
            if (len(nr) < sinMin * len(ru) * len(rv) || len(ng) < sinMin * len(gu) * len(gv)) continue;
            for (int r : {base, base + 1}) {
                const V3 ax = scl(game.dir[size_t(r)], 1 / len(game.dir[size_t(r)]));
                V3 p = mv(f.align[size_t(r)], nr), q = ng;
                p = sub(p, scl(ax, dot(p, ax))), q = sub(q, scl(ax, dot(q, ax)));
                if (len(p) < 1e-6f || len(q) < 1e-6f) continue;
                const float th = std::atan2(dot(cross(p, q), ax), dot(p, q));
                f.align[size_t(r)] = mul(turnAbout(ax, th), f.align[size_t(r)]);
            }
        }
    for (int r = 0; r < kRoles; ++r) {
        const int b = rb(r), nx = nextRole(r);
        if (b < 0 || size_t(b) >= rig.roll.size() || rig.roll[size_t(b)] == 0 || nx == kNoRole || rb(nx) < 0) continue;
        f.align[size_t(r)] = mul(f.align[size_t(r)], turnAbout(sub(rp(nx), rp(r)), rig.roll[size_t(b)] * 0.01745329f));
    }
    // the ends take their limb's: the hands the forearms', the feet the shins' (no toes), the toes the feet's, the head the chest's
    const std::pair<int, int> inherit[] = {{kHandL, kForearmL}, {kHandR, kForearmR}, {kForearmL, kUpperArmL}, {kForearmR, kUpperArmR},
                                           {kFootL, kShinL}, {kFootR, kShinR}, {kToeL, kFootL}, {kToeR, kFootR}, {kHead, kChest}};
    for (const auto& [r, from] : inherit)
        if (!set[size_t(r)] && set[size_t(from)]) f.align[size_t(r)] = f.align[size_t(from)], set[size_t(r)] = true;
    // (on the game's angles-0 rest nothing takes off the quarter turn of a person's right hand: the HOTD2 and recap Magicians' and
    // the Emperor's stood out from the wrist. As Runtime::actorPartFix for HOTD1's creatures)
    // And his left hand, built the other way round than his right one (the same axes on both arms): half a turn about the arm
    if (V3 r{}, l{}; f.fromRest && personRightHand(game.type) && handAlongArm(rig, kHandR, kForearmR, r)) {
        f.align[kHandR] = mul(M3{0, 0, -1, -1, 0, 0, 0, 1, 0}, f.align[kHandR]);
        if (handAlongArm(rig, kHandL, kForearmL, l) && dot(l, r) < 0) f.align[kHandL] = mul(M3{1, 0, 0, 0, -1, 0, 0, 0, -1}, f.align[kHandL]);
    }
    // the size: the legs, else hips to head
    float rigLeg = 0;
    for (int s = 0; s < 2 && rigLeg <= 0; ++s) {
        const int th = s ? kThighR : kThighL;
        if (rb(th) >= 0 && rb(th + 1) >= 0 && rb(th + 2) >= 0) rigLeg = len(sub(rp(th + 1), rp(th))) + len(sub(rp(th + 2), rp(th + 1)));
    }
    f.k = 1;
    if (rigLeg > 1e-6f && game.legLength > 0) f.k = game.legLength / rigLeg;
    else if (rb(kHips) >= 0 && rb(kHead) >= 0 && game.nodeOfRole[kHips] >= 0 && game.nodeOfRole[kHead] >= 0) {
        const float gl = len(sub(game.restPos[size_t(game.nodeOfRole[kHead])], game.restPos[size_t(game.nodeOfRole[kHips])]));
        const float rl = len(sub(rp(kHead), rp(kHips)));
        if (rl > 1e-6f) f.k = gl / rl;
    }
    f.k *= rig.userScale;
    // the spine's and the neck's bones: their share of the way
    f.spineShare.assign(n, -1.0f);
    f.neckShare.assign(n, -1.0f);
    auto share = [&](int from, int to, std::vector<float>& out) {
        if (from < 0 || to < 0) return;
        std::vector<int> path;
        int p = rig.bones[size_t(to)].parent;
        for (int d = 0; p >= 0 && p != from && d < 4096; p = rig.bones[size_t(p)].parent, ++d) path.push_back(p);
        if (p != from) return;   // (not above it)
        std::reverse(path.begin(), path.end());
        for (size_t i = 0; i < path.size(); ++i) out[size_t(path[i])] = float(i + 1) / float(path.size() + 1);
    };
    share(rb(kHips), rb(kChest), f.spineShare);
    share(rb(kChest), rb(kHead), f.neckShare);
    // the hips' ancestors and the other roots are placed rigidly from the hips. The bones beside the hips (the chest
    // hung from the root, as in the game's own skeletons and many ripped rigs) are NOT: they follow their own parents
    // and their roles' parts like every other bone (rigfix, 2026-12-20: they used to ride the hips, the upper body never
    // moved)
    f.aboveHips.assign(n, 0);
    const int h = rb(kHips);
    for (int p = h, d = 0; p >= 0 && d < 4096; p = rig.bones[size_t(p)].parent, ++d) f.aboveHips[size_t(p)] = 1;
    for (size_t i = 0; i < n; ++i)
        if (rig.bones[i].parent < 0) f.aboveHips[i] = 1;
    return f;
}

bool poseRig(const RigModel& rig, const Fit& fit, const GameRig& game, const GamePose& pose, std::vector<float>& mats)
{
    const int h = rig.boneOfRole[kHips];
    if (h < 0 || !pose.have[kHips]) return false;
    std::array<M3, kRoles> drv;
    for (int r = 0; r < kRoles; ++r)
        if (pose.have[size_t(r)]) {
            // the part's turn from its standing (reference) rotation, then the bone's alignment
            const int nd = game.nodeOfRole[size_t(r)];
            const M3 s = !fit.fromRest && nd >= 0 && size_t(nd) < game.standRot.size() ? game.standRot[size_t(nd)] : ident();   // (rigfix: an angles-0 rest: the game's rest)
            const M3 sT{s[0], s[3], s[6], s[1], s[4], s[7], s[2], s[5], s[8]};
            drv[size_t(r)] = mul(mul(pose.rot[size_t(r)], sT), fit.align[size_t(r)]);
        }
    const float k = fit.k * pose.scale;
    const size_t n = rig.bones.size();
    std::vector<M3> R(n);
    std::vector<V3> P(n);
    R[size_t(h)] = drv[kHips];
    P[size_t(h)] = pose.pos[kHips];
    const V3 hr = rig.bones[size_t(h)].rest;
    // rigfix (Big Head): a part drawn larger than the hips (the Big Head mod scales the head about its joint): that
    // bone and the ones below it scaled the same, about the bone
    std::vector<float> S(n, 1.0f);
    for (int b : rig.order) {
        if (b == h) continue;
        const RigBone& bn = rig.bones[size_t(b)];
        if (fit.aboveHips[size_t(b)] || bn.parent < 0) {
            R[size_t(b)] = R[size_t(h)];
            P[size_t(b)] = add(P[size_t(h)], scl(mv(R[size_t(h)], sub(bn.rest, hr)), k));
            continue;
        }
        const size_t p = size_t(bn.parent);
        const int r = bn.role;
        S[size_t(b)] = S[p];
        if (driven(r) && pose.have[size_t(r)] && pose.partScale[size_t(r)] > 0 && pose.partScale[kHips] > 0) {
            const float q = pose.partScale[size_t(r)] / pose.partScale[kHips];
            if (std::abs(q - 1) > 0.02f) S[size_t(b)] = q;
        }
        P[size_t(b)] = add(P[p], scl(mv(R[p], sub(bn.rest, rig.bones[p].rest)), k * S[p]));
        // a driven bone hung beside the hips (the chest from the root): its place from the hips along the game's own
        // hips -> part way (the game moves that part from the root, not with the hips' turn), the rig's own length.
        // rigeng2 (WAIST.md): not the chest: it keeps its bind place on the hips (turned with them), so the waist band
        // between them only bends (HOTD1's chest joint, off the rig's bind way, sheared the band even unbent)
        static const bool chestGameWay = std::getenv("HOTD_RIG_CHEST_GAME_WAY") != nullptr;   // (testing: as before)
        if (fit.aboveHips[p] && b != h && driven(r) && pose.have[size_t(r)] && (r != kChest || chestGameWay)) {
            const V3 d = sub(pose.pos[size_t(r)], pose.pos[kHips]);
            const float ld = len(d), lr = len(sub(bn.rest, hr));
            if (ld > 1e-6f) P[size_t(b)] = add(P[size_t(h)], scl(d, lr * k / ld));
        }
        // rigfix (wounds): a part the game threw (a severed head's falling piece): its bone where the piece is
        if (driven(r) && pose.piece[size_t(r)] && pose.have[size_t(r)]) {
            P[size_t(b)] = pose.pos[size_t(r)];
            R[size_t(b)] = drv[size_t(r)];
            continue;
        }
        if (driven(r) && pose.have[size_t(r)]) R[size_t(b)] = drv[size_t(r)];
        else if (fit.spineShare[size_t(b)] >= 0 && pose.have[kChest]) R[size_t(b)] = slerp(drv[kHips], drv[kChest], fit.spineShare[size_t(b)]);
        else if (fit.neckShare[size_t(b)] >= 0 && pose.have[kChest] && pose.have[kHead]) R[size_t(b)] = slerp(drv[kChest], drv[kHead], fit.neckShare[size_t(b)]);
        else R[size_t(b)] = R[p];
    }
    mats.resize(n * 12);
    for (size_t b = 0; b < n; ++b) {
        float* m = &mats[b * 12];
        for (int i = 0; i < 9; ++i) m[i] = R[b][size_t(i)] * k * S[b];
        const V3& rest = rig.bones[b].rest;
        for (int i = 0; i < 3; ++i) m[9 + i] = P[b][size_t(i)] - (m[i * 3] * rest[0] + m[i * 3 + 1] * rest[1] + m[i * 3 + 2] * rest[2]);
    }
    return true;
}

float torsoScale(const RigModel& rig, const GameRig& game)
{
    auto gp = [&](int r) -> const V3* {
        const int nd = game.nodeOfRole[size_t(r)];
        return nd >= 0 && size_t(nd) < game.standPos.size() ? &game.standPos[size_t(nd)] : nullptr;
    };
    auto rp = [&](int r) -> const V3* {
        const int b = rig.boneOfRole[size_t(r)];
        return b >= 0 ? &rig.bones[size_t(b)].rest : nullptr;
    };
    auto leg = [&](auto at) {
        for (int th : {kThighL, kThighR})
            if (at(th) && at(th + 1) && at(th + 2)) return len(sub(*at(th + 1), *at(th))) + len(sub(*at(th + 2), *at(th + 1)));
        return 0.0f;
    };
    if (!gp(kHips) || !gp(kHead) || !rp(kHips) || !rp(kHead)) return 1;
    const float gl = leg(gp), rl = leg(rp), gt = len(sub(*gp(kHead), *gp(kHips))), rt = len(sub(*rp(kHead), *rp(kHips)));
    if (gl < 1e-6f || rl < 1e-6f || gt < 1e-6f || rt < 1e-6f) return 1;
    return (gt / gl) / (rt / rl);
}

// ---- rigfix (item 6): node by node (the bosses, the creatures that are not human-bodied) ----
Fit fitNodes(const RigModel& rig, const GameRig& game, const std::map<std::string, int>& overrides)
{
    Fit f;
    const size_t n = rig.bones.size(), gn = game.restPos.size();
    f.nodeOfBone.assign(n, -1);
    // the bone's node: mod.ini node.<bone>, else its name's leading number ("07_node", "12_R_foot"), else its order
    std::vector<int> byNum(n, -1);
    bool numbered = false;   // (any bone numbered: the numbers decide; the others match nothing)
    for (size_t i = 0; i < n; ++i) {
        const std::string& nm = rig.bones[i].name;
        size_t k = 0;
        while (k < nm.size() && std::isdigit(static_cast<unsigned char>(nm[k]))) ++k;
        if (k == 0 || k > 4) continue;
        byNum[i] = std::atoi(nm.substr(0, k).c_str());
        numbered = true;
    }
    for (size_t i = 0; i < n; ++i) {
        int node = numbered ? byNum[i] : n == gn ? int(i) : -1;
        if (auto o = overrides.find(lower(rig.bones[i].name)); o != overrides.end()) node = o->second;
        f.nodeOfBone[i] = node >= 0 && size_t(node) < gn ? node : -1;
    }
    // B: the rig's rest onto the game's angles-0 rest by the two longest, most different parent -> child ways that both
    // have; k: the summed lengths of those ways
    std::vector<std::pair<V3, V3>> ways;   // (rig, game)
    float lr = 0, lg = 0;
    for (size_t i = 0; i < n; ++i) {
        const int p = rig.bones[i].parent, a = f.nodeOfBone[i], b = p >= 0 ? f.nodeOfBone[size_t(p)] : -1;
        if (a < 0 || b < 0) continue;
        const V3 r = sub(rig.bones[i].rest, rig.bones[size_t(p)].rest), g = sub(game.restPos[size_t(a)], game.restPos[size_t(b)]);
        if (len(r) < 1e-5f || len(g) < 1e-5f) continue;
        ways.push_back({r, g});
        lr += len(r), lg += len(g);
    }
    if (ways.size() < 2 || lr <= 0) return f;
    size_t i0 = 0;
    for (size_t i = 1; i < ways.size(); ++i)
        if (len(ways[i].first) > len(ways[i0].first)) i0 = i;
    size_t i1 = i0;
    float best = 0;
    for (size_t i = 0; i < ways.size(); ++i) {
        const V3 a = ways[i0].first, b = ways[i].first;
        const float s = len(cross(a, b)) / (len(a) * len(b)) * len(b);
        if (s > best) best = s, i1 = i;
    }
    if (i1 == i0) return f;
    auto frame = [](V3 u, V3 a) {
        u = scl(u, 1 / std::max(len(u), 1e-9f));
        a = sub(a, scl(u, dot(a, u)));
        a = scl(a, 1 / std::max(len(a), 1e-9f));
        const V3 c = cross(a, u);
        return M3{a[0], u[0], c[0], a[1], u[1], c[1], a[2], u[2], c[2]};
    };
    const M3 fr = frame(ways[i0].first, ways[i1].first), fg = frame(ways[i0].second, ways[i1].second);
    const M3 frT{fr[0], fr[3], fr[6], fr[1], fr[4], fr[7], fr[2], fr[5], fr[8]};
    f.B = mul(fg, frT);
    for (M3& a : f.align) a = f.B;
    f.k = lg / lr * rig.userScale;
    f.nodeMode = f.fromRest = true;
    f.aboveHips.assign(n, 0);
    f.spineShare.assign(n, -1.0f);
    f.neckShare.assign(n, -1.0f);
    return f;
}

bool poseNodes(const RigModel& rig, const Fit& fit, const GamePose& pose, std::vector<float>& mats)
{
    const size_t n = rig.bones.size();
    if (!fit.nodeMode || fit.nodeOfBone.size() != n) return false;
    auto have = [&](int node) { return node >= 0 && size_t(node) < pose.haveN.size() && pose.haveN[size_t(node)]; };
    std::vector<M3> R(n);
    std::vector<V3> P(n);
    std::vector<char> done(n, 0);
    // the matched bones first: their node's turn (from the unturned rest) and place
    int first = -1;
    for (size_t b = 0; b < n; ++b) {
        const int nd = fit.nodeOfBone[b];
        if (!have(nd)) continue;
        R[b] = mul(pose.rotN[size_t(nd)], fit.B);
        P[b] = pose.posN[size_t(nd)];
        done[b] = 1;
        if (first < 0) first = int(b);
    }
    if (first < 0) return false;
    // rigfix (Big Head): the body's scale is its parts' middle one; a part drawn 2 % or more larger or smaller (the Big
    // Head mod's head) scales its bone and the unmatched ones below it, about the bone
    float base = pose.scale;
    std::vector<float> S(n, 1.0f);
    if (pose.scaleN.size() == pose.haveN.size() && !pose.scaleN.empty()) {
        std::vector<float> v;
        for (size_t i = 0; i < pose.scaleN.size(); ++i)
            if (pose.haveN[i]) v.push_back(pose.scaleN[i]);
        if (!v.empty()) {
            std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(v.size() / 2), v.end());
            base = v[v.size() / 2];
        }
        for (size_t b = 0; b < n; ++b)
            if (const int nd = fit.nodeOfBone[b]; have(nd) && base > 0) {
                const float q = pose.scaleN[size_t(nd)] / base;
                if (std::abs(q - 1) > 0.02f) S[b] = q;
            }
    }
    const float k = fit.k * base;
    // the others from their parents (a root from the first matched bone)
    for (int b : rig.order) {
        if (done[size_t(b)]) continue;
        const int p = rig.bones[size_t(b)].parent;
        if (p >= 0 && done[size_t(p)]) {
            R[size_t(b)] = R[size_t(p)];
            S[size_t(b)] = S[size_t(p)];
            P[size_t(b)] = add(P[size_t(p)], scl(mv(R[size_t(p)], sub(rig.bones[size_t(b)].rest, rig.bones[size_t(p)].rest)), k * S[size_t(p)]));
        } else {
            R[size_t(b)] = R[size_t(first)];
            P[size_t(b)] = add(P[size_t(first)], scl(mv(R[size_t(first)], sub(rig.bones[size_t(b)].rest, rig.bones[size_t(first)].rest)), k));
        }
        done[size_t(b)] = 1;
    }
    mats.resize(n * 12);
    for (size_t b = 0; b < n; ++b) {
        float* m = &mats[b * 12];
        for (int i = 0; i < 9; ++i) m[i] = R[b][size_t(i)] * k * S[b];
        const V3& rest = rig.bones[b].rest;
        for (int i = 0; i < 3; ++i) m[9 + i] = P[b][size_t(i)] - (m[i * 3] * rest[0] + m[i * 3 + 1] * rest[1] + m[i * 3 + 2] * rest[2]);
    }
    return true;
}

// ---- step 2: the rig's own clips (the sampling: assets/clip_pose, shared with the scene player and the Gallery) ----
namespace {
M3 inverse3(const M3& C)
{
    const float d = det(C);
    return M3{(C[4] * C[8] - C[5] * C[7]) / d, (C[2] * C[7] - C[1] * C[8]) / d, (C[1] * C[5] - C[2] * C[4]) / d,
              (C[5] * C[6] - C[3] * C[8]) / d, (C[0] * C[8] - C[2] * C[6]) / d, (C[2] * C[3] - C[0] * C[5]) / d,
              (C[3] * C[7] - C[4] * C[6]) / d, (C[1] * C[6] - C[0] * C[7]) / d, (C[0] * C[4] - C[1] * C[3]) / d};
}
} // namespace

V3 clipHips(const RigModel& rig, const ImportSkin::Clip* clip, float time)
{
    const int h = rig.boneOfRole[kHips];
    if (!rig.skin || h < 0 || size_t(h) >= rig.skin->joints.size()) return V3{0, 0, 0};
    std::vector<clip::M4> s, w;
    clip::skinMatrices(*rig.skin, clip, time, rig.order, s, &w);
    return mv(rig.conv, V3{w[size_t(h)][12], w[size_t(h)][13], w[size_t(h)][14]});
}

V3 clipFacing(const RigModel& rig, const ImportSkin::Clip* clip, float time)
{
    const int h = rig.boneOfRole[kHips];
    if (!rig.skin || h < 0 || size_t(h) >= rig.skin->joints.size()) return V3{0, 0, 1};
    std::vector<clip::M4> s;
    clip::skinMatrices(*rig.skin, clip, time, rig.order, s);
    const clip::M4& m = s[size_t(h)];   // (the hips' turn from their rest: world now x inverse(rest world))
    const M3 sl{m[0], m[4], m[8], m[1], m[5], m[9], m[2], m[6], m[10]};
    const M3 g = mul(rig.conv, mul(orthonormal(sl.data()), inverse3(rig.conv)));
    return V3{g[2], g[5], g[8]};   // (+z turned)
}

M3 clipBody(const RigModel& rig, const Fit& fit, const ImportSkin::Clip& clip)
{
    auto heading = [](const V3& f) { return std::hypot(f[0], f[2]) > 1e-4f ? std::atan2(f[0], f[2]) : 0.0f; };
    const float yaw = heading(V3{fit.B[2], fit.B[5], fit.B[8]}) - heading(clipFacing(rig, &clip, 0.0f));
    const float c = std::cos(yaw), s = std::sin(yaw);
    return M3{c, 0, s, 0, 1, 0, -s, 0, c};
}

std::vector<ImportSkin::Corner> legFollowCorners(const RigModel& rig)
{
    std::vector<ImportSkin::Corner> out = rig.corners;
    const int h = rig.boneOfRole[kHips], tl = rig.boneOfRole[kThighL], tr = rig.boneOfRole[kThighR];
    const int sl = rig.boneOfRole[kShinL], sr = rig.boneOfRole[kShinR];
    if (h < 0 || tl < 0 || tr < 0 || sl < 0 || sr < 0 || out.size() != rig.bind.size()) return out;
    const V3 &a = rig.bones[size_t(tl)].rest, &b = rig.bones[size_t(tr)].rest;
    const float top = (a[1] + b[1]) / 2, knee = (rig.bones[size_t(sl)].rest[1] + rig.bones[size_t(sr)].rest[1]) / 2;
    if (top - knee < 1e-4f || std::abs(a[0] - b[0]) < 1e-4f) return out;
    for (size_t c = 0; c < out.size(); ++c) {
        ImportSkin::Corner& w = out[c];
        int only = -1;
        for (int k = 0; k < 4; ++k)
            if (w.w[k] > 0) only = only < 0 && w.w[k] >= 0.999f ? int(w.j[k]) : -2;
        const V3& p = rig.bind[c];
        if (only != h || p[1] >= top) continue;
        const float t = std::clamp((top - p[1]) / (top - knee), 0.0f, 1.0f);
        const float toL = std::clamp((p[0] - b[0]) / (a[0] - b[0]), 0.0f, 1.0f);   // (the share of the left thigh, by the side)
        w = ImportSkin::Corner{{uint16_t(h), uint16_t(tl), uint16_t(tr), 0}, {1 - t, t * toL, t * (1 - toL), 0}};
    }
    return out;
}

void poseClip(const RigModel& rig, const ImportSkin::Clip& clip, float time, const M3& bodyRot, const V3& hipsPos, float k,
              std::vector<float>& mats)
{
    const size_t n = rig.bones.size();
    std::vector<clip::M4> S, Wt;
    clip::skinMatrices(*rig.skin, &clip, time, rig.order, S, &Wt);
    // into the game: C S C^-1 (the skinning matrix in game space), turned, sized, the hips put at the game's
    const M3& C = rig.conv;
    const M3 Ci = inverse3(C);
    const int h = rig.boneOfRole[kHips];
    const V3 hp = h >= 0 ? mv(C, V3{Wt[size_t(h)][12], Wt[size_t(h)][13], Wt[size_t(h)][14]}) : V3{0, 0, 0};
    const V3 off = sub(hipsPos, scl(mv(bodyRot, hp), k));
    mats.resize(n * 12);
    for (size_t b = 0; b < n; ++b) {
        const clip::M4& s = S[b];
        M3 sl{s[0], s[4], s[8], s[1], s[5], s[9], s[2], s[6], s[10]};
        const M3 lin = mul(bodyRot, mul(C, mul(sl, Ci)));
        const V3 t = add(scl(mv(bodyRot, mv(C, V3{s[12], s[13], s[14]})), k), off);
        float* m = &mats[b * 12];
        for (int i = 0; i < 9; ++i) m[i] = lin[size_t(i)] * k;
        for (int i = 0; i < 3; ++i) m[9 + i] = t[size_t(i)];
    }
}

int regionParent(const RigModel& rig, int role)
{
    const int b = role >= 0 && role < kRoles ? rig.boneOfRole[size_t(role)] : -1;
    if (b < 0 || rig.boneRegion.size() != rig.bones.size()) return kNoRole;
    const int p = rig.bones[size_t(b)].parent;
    return p >= 0 ? rig.boneRegion[size_t(p)] : kNoRole;
}

namespace {
// the gone role nearest the root at or above a region (kNoRole: none of them gone)
int cutOf(const RigModel& rig, const GamePose& pose, int r)
{
    int cut = kNoRole;
    for (int d = 0; r >= 0 && r < kRoles && d < kRoles; r = regionParent(rig, r), ++d)
        if (pose.gone[size_t(r)]) cut = r;
    return cut;
}
} // namespace

int damageStage(unsigned have, int step, bool isShort)
{
    if (step == 0 && (have & (1u << kStageEmpty))) return kStageEmpty;
    if (isShort && (have & (1u << kStageShort))) return kStageShort;
    const int want = isShort || step >= kStageShort ? kStageShort - 1 : step < 1 ? 1 : step;
    for (int s = want; s >= 1; --s)
        if (have & (1u << s)) return s;
    return 0;
}

void hideLoopFrames(const RigModel& rig, uint64_t counter, std::vector<char>& shown)
{
    if (rig.triLoop.empty()) return;
    shown.resize(rig.triLoop.size(), 1);
    for (size_t t = 0; t < rig.triLoop.size(); ++t)
        if (const uint32_t l = rig.triLoop[t]; l != 0 && int(l & 0xFFFF) != animFrameOf(counter, int(l >> 16))) shown[t] = 0;
}

std::vector<char> shownTriangles(const RigModel& rig, const GamePose& pose)
{
    const size_t nt = rig.triRegion.size();
    std::vector<char> s(nt, 1);
    std::array<int, kRoles> stage{};
    for (int r = 0; r < kRoles; ++r)
        stage[size_t(r)] = damageStage(rig.stages[size_t(r)], pose.woundStep[size_t(r)], pose.woundShort[size_t(r)]);
    // (a chest's third stage is what is left of one blown apart: under a head still on it would hang in the air. The game
    // takes the head and both arms off at its last chest step: Bentley's HOTD2 body had his arms in the air beside it, 2026-12-30)
    if (stage[kChest] == 3 && (!pose.gone[kHead] || (rig.armLoose[0] && !pose.gone[kUpperArmL]) || (rig.armLoose[1] && !pose.gone[kUpperArmR]))) stage[kChest] = damageStage(rig.stages[kChest], 2, false);
    for (size_t t = 0; t < nt; ++t) {
        const int v = t < rig.triVariant.size() ? rig.triVariant[t] : -1;
        if (v >= 0) {
            const int r = v / 2;
            const int cut = cutOf(rig, pose, r);
            if (v & 1) {
                const int p = regionParent(rig, r);
                // (a part torn short has no stump of the part beyond it: it would hang in the air)
                const bool beyondShort = p != kNoRole && pose.wounded[size_t(p)] && stage[size_t(p)] == kStageShort;
                // (nor on a chest blown apart, which no longer reaches it: the neck's hair and chin and the arms' ends
                // floated over it, user 12-28)
                const bool blownOff = p == kChest && pose.wounded[kChest] && stage[kChest] == 3;
                // (nor one that does not reach its parent as it is drawn now: rig_loose.h)
                const int look = p != kNoRole && pose.wounded[size_t(p)] ? stage[size_t(p)] : 0;
                const bool loose = t < rig.triLoose.size() && ((rig.triLoose[t] >> look) & 1u) != 0;
                s[t] = pose.gone[size_t(r)] && !beyondShort && !blownOff && !loose && cutOf(rig, pose, p) == kNoRole;
            } else {
                // (a thrown part's falling piece shows the wound it had)
                const bool shownPart = cut == kNoRole ? pose.wounded[size_t(r)] : pose.piece[size_t(cut)] && pose.woundStep[size_t(r)] > 0;
                s[t] = shownPart && t < rig.triStage.size() && rig.triStage[t] == stage[size_t(r)];
            }
            continue;
        }
        const int r = rig.triRegion[t];
        if (r == kNoRole) continue;
        const int c = cutOf(rig, pose, r);
        if (c != kNoRole) s[t] = pose.piece[size_t(c)] && !(pose.woundStep[size_t(r)] > 0 && stage[size_t(r)]);
        else if (pose.wounded[size_t(r)] && stage[size_t(r)]) s[t] = 0;
    }
    // h2car (held gun): hidden while its part is drawn with the game's empty hand (HOTD1's drivers)
    if (!rig.triHeld.empty() && rig.heldRole != kNoRole && pose.emptyHand)
        for (size_t t = 0; t < nt && t < rig.triHeld.size(); ++t)
            if (rig.triHeld[t]) s[t] = 0;
    if (!rig.triBare.empty() && !pose.emptyHand)
        for (size_t t = 0; t < nt && t < rig.triBare.size(); ++t)
            if (rig.triBare[t]) s[t] = 0;
    return s;
}

void skinRig(const RigModel& rig, const std::vector<float>& mats, std::vector<float>& out, const std::vector<char>* shown, const GamePose* pose,
             std::vector<float>* normals, bool skipHidden)
{
    const size_t n = rig.bind.size(), nb = mats.size() / 12;
    out.resize(n * 3);
    // smooth: each bone's normal matrix, its inverse transpose with the size taken out (the cofactors over |det|^(2/3):
    // a turn times a size s gives the turn itself), so the normals blend by the same weights as the places
    const bool withN = normals && rig.bindN.size() == n;
    if (normals) normals->resize(withN ? n * 3 : 0);
    thread_local std::vector<float> nm;
    if (withN) {
        nm.resize(nb * 9);
        for (size_t b = 0; b < nb; ++b) {
            const float* a = &mats[b * 12];
            float* c = &nm[b * 9];
            c[0] = a[4] * a[8] - a[5] * a[7], c[1] = a[5] * a[6] - a[3] * a[8], c[2] = a[3] * a[7] - a[4] * a[6];
            c[3] = a[2] * a[7] - a[1] * a[8], c[4] = a[0] * a[8] - a[2] * a[6], c[5] = a[1] * a[6] - a[0] * a[7];
            c[6] = a[1] * a[5] - a[2] * a[4], c[7] = a[2] * a[3] - a[0] * a[5], c[8] = a[0] * a[4] - a[1] * a[3];
            const float d = a[0] * c[0] + a[1] * c[1] + a[2] * c[2];
            const float k = std::fabs(d) > 1e-20f ? (d < 0 ? -1.0f : 1.0f) / std::cbrt(d * d) : 0.0f;
            for (int i = 0; i < 9; ++i) c[i] *= k;
        }
    }
    // a corner's normal: the weighted bones' turns of its rest normal (w / sum; skip: a cut bone left out), unit length
    auto skinNormal = [&](size_t c, const ImportSkin::Corner& w, float sum, const std::vector<char>* skip) {
        const V3& v = rig.bindN[c];
        float o[3] = {0, 0, 0};
        for (int k = 0; k < 4; ++k) {
            if (w.w[k] <= 0 || w.j[k] >= nb || (skip && (*skip)[w.j[k]])) continue;
            const float* m = &nm[size_t(w.j[k]) * 9];
            for (int i = 0; i < 3; ++i) o[i] += w.w[k] / sum * (m[i * 3] * v[0] + m[i * 3 + 1] * v[1] + m[i * 3 + 2] * v[2]);
        }
        const float l = std::sqrt(o[0] * o[0] + o[1] * o[1] + o[2] * o[2]);
        for (int i = 0; i < 3; ++i) (*normals)[c * 3 + size_t(i)] = l > 0 ? o[i] / l : 0.0f;
    };
    // rigeng2 (WAIST.md: the waist band stretched past 1.5 x under HOTD1's bends): a corner on more than one bone is skinned
    // by dual quaternions (each bone's turn and place blended as one rigid motion, its size blended apart): a bend keeps
    // the band's length instead of folding its inside and stretching its outside. A corner on one bone: as before
    thread_local std::vector<float> dq;   // per bone: rotation (x, y, z, w), dual part (x, y, z, w), size; size 0: mirrored (linear blend)
    static const bool useDq = !std::getenv("HOTD_RIG_LINEAR_SKIN");   // (testing: the linear blend everywhere, the mutant / before)
    auto prepareDq = [&] {
        dq.assign(nb * 9, 0.0f);
        for (size_t b = 0; b < nb; ++b) {
            const float* a = &mats[b * 12];
            float* d = &dq[b * 9];
            const float det = a[0] * (a[4] * a[8] - a[5] * a[7]) - a[1] * (a[3] * a[8] - a[5] * a[6]) + a[2] * (a[3] * a[7] - a[4] * a[6]);
            if (!(det > 1e-20f)) continue;
            const float s = std::cbrt(det);
            M3 r;
            for (int i = 0; i < 9; ++i) r[size_t(i)] = a[i] / s;
            const std::array<float, 4> q = quatOf(orthonormal(r.data()));
            const float tx = a[9], ty = a[10], tz = a[11];
            d[0] = q[0], d[1] = q[1], d[2] = q[2], d[3] = q[3];
            // dual = 0.5 * (t, 0) * q
            d[4] = 0.5f * (tx * q[3] + ty * q[2] - tz * q[1]);
            d[5] = 0.5f * (-tx * q[2] + ty * q[3] + tz * q[0]);
            d[6] = 0.5f * (tx * q[1] - ty * q[0] + tz * q[3]);
            d[7] = -0.5f * (tx * q[0] + ty * q[1] + tz * q[2]);
            d[8] = s;
        }
    };
    // a corner on 2+ bones by the blended dual quaternion into dqOut / dqN (false: one bone, or a mirrored bone among
    // them: the linear blend)
    thread_local std::vector<float> dqOut, dqN;
    thread_local std::vector<char> dqHas;
    auto skinDq = [&](size_t c, const V3& v, const ImportSkin::Corner& w) {
        int lead = -1, nOn = 0;
        for (int k = 0; k < 4; ++k) {
            if (w.w[k] <= 0 || w.j[k] >= nb) continue;
            if (dq[size_t(w.j[k]) * 9 + 8] <= 0) return false;

            ++nOn;
            if (lead < 0 || w.w[k] > w.w[lead]) lead = k;
        }
        if (nOn < 2) return false;
        const float* q0 = &dq[size_t(w.j[lead]) * 9];
        float b[8] = {0, 0, 0, 0, 0, 0, 0, 0}, s = 0, sum = 0;
        for (int k = 0; k < 4; ++k) {
            if (w.w[k] <= 0 || w.j[k] >= nb) continue;
            const float* d = &dq[size_t(w.j[k]) * 9];
            const float sg = d[0] * q0[0] + d[1] * q0[1] + d[2] * q0[2] + d[3] * q0[3] < 0 ? -w.w[k] : w.w[k];
            for (int i = 0; i < 8; ++i) b[i] += sg * d[i];
            s += w.w[k] * d[8], sum += w.w[k];
        }
        const float l = std::sqrt(b[0] * b[0] + b[1] * b[1] + b[2] * b[2] + b[3] * b[3]);
        if (l < 1e-8f || sum <= 0) return false;
        for (float& x : b) x /= l;
        s /= sum;
        const float x = b[0], y = b[1], z = b[2], qw = b[3];
        const float R[9] = {1 - 2 * (y * y + z * z), 2 * (x * y - z * qw), 2 * (x * z + y * qw),
                            2 * (x * y + z * qw), 1 - 2 * (x * x + z * z), 2 * (y * z - x * qw),
                            2 * (x * z - y * qw), 2 * (y * z + x * qw), 1 - 2 * (x * x + y * y)};
        // translation = 2 * dual * conj(real)
        const float ex = b[4], ey = b[5], ez = b[6], ew = b[7];
        const float t[3] = {2 * (-ew * x + ex * qw - ey * z + ez * y), 2 * (-ew * y + ey * qw - ez * x + ex * z), 2 * (-ew * z + ez * qw - ex * y + ey * x)};
        for (int i = 0; i < 3; ++i) dqOut[c * 3 + size_t(i)] = s * (R[i * 3] * v[0] + R[i * 3 + 1] * v[1] + R[i * 3 + 2] * v[2]) + t[i];
        if (withN) {
            const V3& nv = rig.bindN[c];
            for (int i = 0; i < 3; ++i) dqN[c * 3 + size_t(i)] = R[i * 3] * nv[0] + R[i * 3 + 1] * nv[1] + R[i * 3 + 2] * nv[2];
        }
        dqHas[c] = 1;
        return true;
    };
    // rigfix (wounds): the bones of a cut-off region (their weights left out of the body's own triangles)
    std::vector<char> cutBone;
    if (shown && pose && rig.boneRegion.size() == rig.bones.size()) {
        cutBone.assign(rig.bones.size(), 0);
        for (size_t b = 0; b < rig.bones.size(); ++b) cutBone[b] = cutOf(rig, *pose, rig.boneRegion[b]) != kNoRole;
    }
    for (size_t c = 0; c < n; ++c) {
        const size_t t = c / 3;
        if (skipHidden && shown && t < shown->size() && !(*shown)[t]) {
            for (int i = 0; i < 3; ++i) out[c * 3 + size_t(i)] = 0;
            if (withN)
                for (int i = 0; i < 3; ++i) (*normals)[c * 3 + size_t(i)] = 0;
            continue;
        }
        if (shown && t < shown->size() && !(*shown)[t] && c % 3) {   // (hidden: on its first corner)
            for (int i = 0; i < 3; ++i) out[c * 3 + size_t(i)] = out[t * 9 + size_t(i)];
            if (withN)
                for (int i = 0; i < 3; ++i) (*normals)[c * 3 + size_t(i)] = (*normals)[t * 9 + size_t(i)];
            continue;
        }
        const V3& v = rig.bind[c];
        const ImportSkin::Corner& w = rig.corners[c];
        // a body triangle beside a cut: its corners leave the cut bones (renormalised; all on them: kept as they are)
        bool drop = false;
        if (!cutBone.empty() && (t >= rig.triRegion.size() || rig.triVariant[t] < 0) &&
            (t >= rig.triRegion.size() || cutOf(rig, *pose, rig.triRegion[t]) == kNoRole)) {
            float keep = 0;
            for (int k = 0; k < 4; ++k)
                if (w.w[k] > 0 && w.j[k] < nb && !cutBone[w.j[k]]) keep += w.w[k];
            drop = keep > 1e-4f && keep < 0.9999f;
            if (drop) {
                float o[3] = {0, 0, 0};
                for (int k = 0; k < 4; ++k) {
                    if (w.w[k] <= 0 || w.j[k] >= nb || cutBone[w.j[k]]) continue;
                    const float* m = &mats[size_t(w.j[k]) * 12];
                    for (int i = 0; i < 3; ++i) o[i] += w.w[k] / keep * (m[i * 3] * v[0] + m[i * 3 + 1] * v[1] + m[i * 3 + 2] * v[2] + m[9 + i]);
                }
                out[c * 3] = o[0], out[c * 3 + 1] = o[1], out[c * 3 + 2] = o[2];
                if (withN) skinNormal(c, w, keep, &cutBone);
                continue;
            }
        }
        float o[3] = {0, 0, 0};
        for (int k = 0; k < 4; ++k) {
            if (w.w[k] <= 0 || w.j[k] >= nb) continue;
            const float* m = &mats[size_t(w.j[k]) * 12];
            for (int i = 0; i < 3; ++i) o[i] += w.w[k] * (m[i * 3] * v[0] + m[i * 3 + 1] * v[1] + m[i * 3 + 2] * v[2] + m[9 + i]);
        }
        out[c * 3] = o[0], out[c * 3 + 1] = o[1], out[c * 3 + 2] = o[2];
        if (withN) skinNormal(c, w, 1.0f, nullptr);
    }
    // rigeng2: the blend bands by dual quaternions when that stretches them less this frame (the worst edge against the
    // bind, max(s, 1/s)): a bend keeps the band's length, but on some poses the linear blend's pinch is the lesser
    // stretch (rig_audit: dual quaternions alone made 754 of 20134 motion rows worse). Bodies without a band: nothing
    if (!useDq || rig.bandTris.empty() || std::find(cutBone.begin(), cutBone.end(), char(1)) != cutBone.end()) return;   // (a cut: as above)
    float k = 0;   // (the body's size: a band bone's)
    for (int q = 0; q < 4 && k <= 0; ++q) {
        const ImportSkin::Corner& w = rig.corners[size_t(rig.bandTris[0]) * 3];
        if (w.w[q] <= 0 || w.j[q] >= nb) continue;
        const float* a = &mats[size_t(w.j[q]) * 12];
        const float det = a[0] * (a[4] * a[8] - a[5] * a[7]) - a[1] * (a[3] * a[8] - a[5] * a[6]) + a[2] * (a[3] * a[7] - a[4] * a[6]);
        if (det > 1e-20f) k = std::cbrt(det);
    }
    if (k <= 0) return;
    dqHas.assign(n, 0);
    auto worst = [&](const std::vector<float>& pos, bool useDqPos) {
        float wst = 1;
        for (uint32_t t : rig.bandTris) {
            if (shown && t < shown->size() && !(*shown)[t]) continue;
            for (int e = 0; e < 3; ++e) {
                const size_t i = size_t(t) * 3 + size_t(e), j = size_t(t) * 3 + size_t((e + 1) % 3);
                const float* pi = useDqPos && dqHas[i] ? &dqOut[i * 3] : &pos[i * 3];
                const float* pj = useDqPos && dqHas[j] ? &dqOut[j * 3] : &pos[j * 3];
                const V3& bi = rig.bind[i];
                const V3& bj = rig.bind[j];
                const float lb = std::sqrt((bi[0] - bj[0]) * (bi[0] - bj[0]) + (bi[1] - bj[1]) * (bi[1] - bj[1]) + (bi[2] - bj[2]) * (bi[2] - bj[2])) * k;
                if (lb < 1e-4f) continue;
                const float l = std::sqrt((pi[0] - pj[0]) * (pi[0] - pj[0]) + (pi[1] - pj[1]) * (pi[1] - pj[1]) + (pi[2] - pj[2]) * (pi[2] - pj[2])) / lb;
                wst = std::max(wst, std::max(l, l > 1e-6f ? 1 / l : 1e6f));
            }
        }
        return wst;
    };
    // (the linear blend's band within 1.5 x: kept, no second skinning: most frames)
    const float lin = worst(out, false);
    if (lin <= 1.5f) return;
    prepareDq();
    dqOut.assign(n * 3, 0.0f);
    if (withN) dqN.assign(n * 3, 0.0f);
    for (uint32_t t : rig.bandTris)
        for (size_t c = size_t(t) * 3; c < size_t(t) * 3 + 3; ++c)
            if (!dqHas[c] && !(shown && t < shown->size() && !(*shown)[t])) skinDq(c, rig.bind[c], rig.corners[c]);
    if (worst(out, true) >= lin) return;
    for (size_t c = 0; c < n; ++c) {
        if (!dqHas[c]) continue;
        for (int i = 0; i < 3; ++i) out[c * 3 + size_t(i)] = dqOut[c * 3 + size_t(i)];
        if (withN)
            for (int i = 0; i < 3; ++i) (*normals)[c * 3 + size_t(i)] = dqN[c * 3 + size_t(i)];
    }
}

} // namespace hotd::rig

// ---- the audit (rigfix, 2026-12-20): every motion of the family, every frame, posed and skinned ----
namespace hotd::rig {

GamePose gamePoseOf(const GameRig& g, const std::vector<Xform>& pose)
{
    GamePose p;
    for (int r = 0; r < kRoles; ++r) {
        const int n = g.nodeOfRole[size_t(r)];
        if (n < 0 || size_t(n) >= pose.size()) continue;
        float s = 1;
        p.rot[size_t(r)] = orthonormal(pose[size_t(n)].rot, &s);
        p.pos[size_t(r)] = {pose[size_t(n)].pos[0], pose[size_t(n)].pos[1], pose[size_t(n)].pos[2]};
        p.have[size_t(r)] = true;
        if (r == kHips) p.scale = s;
    }
    return p;
}

Audit auditRig(const RigModel& rig, const Fit& fit, const GameRig& game, const CreatureAnimations& anim, int type)
{
    Audit a;
    const Skeleton& sk = anim.skeleton(type);
    std::vector<Xform> xf;
    std::vector<float> mats, out;
    // the bind edges (unscaled; k applied below)
    const size_t nt = rig.bind.size() / 3;
    std::vector<int> triBone(nt, -1);
    for (size_t t = 0; t < nt; ++t) {
        const ImportSkin::Corner& c = rig.corners[t * 3];
        int b = 0;
        for (int k = 1; k < 4; ++k)
            if (c.w[k] > c.w[b]) b = k;
        triBone[t] = c.j[b];
    }
    a.boneWorst.assign(rig.bones.size(), Audit::Worst{});
    // rigqa: the triangles of the file's own blend band (not all its corners rigidly on one bone in the file: a corner
    // spread over several bones, or corners on different bones)
    std::vector<char> ownBand(nt, 0);
    if (rig.fileBone.size() == rig.bind.size())
        for (size_t t = 0; t < nt; ++t) {
            const int b0 = rig.fileBone[t * 3];
            ownBand[t] = b0 < 0 || rig.fileBone[t * 3 + 1] != b0 || rig.fileBone[t * 3 + 2] != b0;
        }
    // the standing frame's chest turn against the hips (the waist turn's zero)
    M3 standWaist = ident();
    if (const int hn = game.nodeOfRole[kHips], cn = game.nodeOfRole[kChest];
        hn >= 0 && cn >= 0 && size_t(hn) < game.standRot.size() && size_t(cn) < game.standRot.size()) {
        const M3& hr = game.standRot[size_t(hn)];
        standWaist = mul(M3{hr[0], hr[3], hr[6], hr[1], hr[4], hr[7], hr[2], hr[5], hr[8]}, game.standRot[size_t(cn)]);
    }
    // rigqa: the face (the jaw drift's corners): the file's head-region corners in front of the head joint
    std::vector<size_t> face;
    const int hb = rig.boneOfRole[kHead], cbn = rig.boneOfRole[kChest];
    if (hb >= 0 && cbn >= 0 && rig.fileBone.size() == rig.bind.size()) {
        const V3 pivot = rig.bones[size_t(hb)].rest;
        V3 up = sub(pivot, rig.bones[size_t(cbn)].rest);
        if (len(up) > 1e-6f) {
            up = scl(up, 1 / len(up));
            V3 e1, e2;
            bandAxisLateral(scl(up, -1), game.forwardZ, e1, e2);
            float lo = 1e30f, hi = -1e30f;
            std::vector<std::pair<size_t, float>> head;
            for (size_t c = 0; c < rig.bind.size(); ++c) {
                const int fb = rig.fileBone[c];
                if (fb < 0 || size_t(fb) >= rig.boneRegion.size() || rig.boneRegion[size_t(fb)] != kHead) continue;
                if (c / 3 < rig.triVariant.size() && rig.triVariant[c / 3] >= 0) continue;
                const V3 o = sub(rig.bind[c], pivot);
                const float h = dot(o, up);
                lo = std::min(lo, h), hi = std::max(hi, h);
                head.push_back({c, dot(o, e1)});
            }
            a.headHeight = hi > lo ? hi - lo : 0;
            for (const auto& [c, front] : head)
                if (front > kFaceFront * a.headHeight) face.push_back(c);
            a.faceCorners = face.size();
        }
    }
    std::array<float, 4> headSum{0, 0, 0, 1e-6f}, chestSum{0, 0, 0, 1e-6f}, rigHeadSum{0, 0, 0, 0};
    const char* own = ownMotionPrefix(type);
    // one frame of the family's (xf: its nodes, creature space): the angles, the stretch, the jaw, HOTD1's own stretch
    auto frame = [&](int m, int f, Audit::MotionRow& row) {
        if (xf.size() != sk.nodes.size()) return;
        GamePose p = gamePoseOf(game, xf);
        if (fit.nodeMode) {
            p.rotN.assign(xf.size(), M3{}), p.posN.assign(xf.size(), V3{}), p.haveN.assign(xf.size(), 1), p.scaleN.assign(xf.size(), 1.0f);
            for (size_t n = 0; n < xf.size(); ++n) {
                float s = 1;
                p.rotN[n] = orthonormal(xf[n].rot, &s);
                p.scaleN[n] = s;
                p.posN[n] = {xf[n].pos[0], xf[n].pos[1], xf[n].pos[2]};
            }
            if (!p.have[kHips]) {
                std::vector<float> v(p.scaleN);
                std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(v.size() / 2), v.end());
                p.scale = v[v.size() / 2];
            }
        }
        if (fit.nodeMode ? !poseNodes(rig, fit, p, mats) : !poseRig(rig, fit, game, p, mats)) return;
        ++a.frames;
        ++row.frames;
        // the head's turn from the chest, the chest's from the hips: summed (the mean's way) as quaternions
        for (int w = 0; w < 2 && m >= 0; ++w) {
            const int r = w ? kChest : kHead, par = w ? kHips : kChest;
            if (!p.have[size_t(r)] || !p.have[size_t(par)]) continue;
            const M3& pr = p.rot[size_t(par)];
            const M3 prT{pr[0], pr[3], pr[6], pr[1], pr[4], pr[7], pr[2], pr[5], pr[8]};
            std::array<float, 4> q = quatOf(mul(prT, p.rot[size_t(r)]));
            std::array<float, 4>& s = w ? chestSum : headSum;
            if (q[0] * s[0] + q[1] * s[1] + q[2] * s[2] + q[3] * s[3] < 0) for (float& v : q) v = -v;
            for (int i = 0; i < 4; ++i) s[size_t(i)] += q[size_t(i)];
        }
        // rigqa: the rig's head turned on its chest (the bones' turns, the size taken out), summed over the type's own
        // motions (rig.h ownMotionPrefix; all of the family's when it has none)
        if (const int hb2 = rig.boneOfRole[kHead], cb2 = rig.boneOfRole[kChest];
            m >= 0 && hb2 >= 0 && cb2 >= 0 && (!own || anim.motionName(m).rfind(own, 0) == 0)) {
            float hq[9], cq[9];
            for (int i = 0; i < 9; ++i) hq[i] = mats[size_t(hb2) * 12 + size_t(i)], cq[i] = mats[size_t(cb2) * 12 + size_t(i)];
            const M3 hr = orthonormal(hq), cr = orthonormal(cq);
            std::array<float, 4> q = quatOf(mul(M3{cr[0], cr[3], cr[6], cr[1], cr[4], cr[7], cr[2], cr[5], cr[8]}, hr));
            if (q[0] * rigHeadSum[0] + q[1] * rigHeadSum[1] + q[2] * rigHeadSum[2] + q[3] * rigHeadSum[3] < 0) for (float& v : q) v = -v;
            for (int i = 0; i < 4; ++i) rigHeadSum[size_t(i)] += q[size_t(i)];
        }
        auto place = [&](int b, const V3& rr) {
            const float* q = &mats[size_t(b) * 12];
            return V3{q[0] * rr[0] + q[1] * rr[1] + q[2] * rr[2] + q[9], q[3] * rr[0] + q[4] * rr[1] + q[5] * rr[2] + q[10],
                      q[6] * rr[0] + q[7] * rr[1] + q[8] * rr[2] + q[11]};
        };
        // per role: the rig bone's way to its next role against the game part's
        for (int r = 0; r < kRoles; ++r) {
            const int nx = nextRole(r);
            const int b0 = rig.boneOfRole[size_t(r)], b1 = nx != kNoRole ? rig.boneOfRole[size_t(nx)] : -1;
            const int g0 = game.nodeOfRole[size_t(r)], g1 = nx != kNoRole ? game.nodeOfRole[size_t(nx)] : -1;
            if (b0 < 0 || b1 < 0 || g0 < 0 || g1 < 0) continue;
            const V3 rd = sub(place(b1, rig.bones[size_t(b1)].rest), place(b0, rig.bones[size_t(b0)].rest));
            const V3 gd = sub(V3{xf[size_t(g1)].pos[0], xf[size_t(g1)].pos[1], xf[size_t(g1)].pos[2]},
                              V3{xf[size_t(g0)].pos[0], xf[size_t(g0)].pos[1], xf[size_t(g0)].pos[2]});
            if (len(rd) < 1e-6f || len(gd) < 1e-6f) continue;
            const float deg = std::acos(std::clamp(dot(rd, gd) / (len(rd) * len(gd)), -1.0f, 1.0f)) * 57.29578f;
            Audit::Worst& w = a.roleWorst[size_t(r)];
            if (deg > w.value) w = {deg, m, f};
        }
        // the triangles: the longest edge's stretch against the bind (x k)
        skinRig(rig, mats, out);
        const float k = fit.k * p.scale;
        for (size_t t = 0; t < nt; ++t) {
            float worst = 1;
            for (int e = 0; e < 3; ++e) {
                const size_t i = t * 3 + size_t(e), j = t * 3 + size_t((e + 1) % 3);
                const float lb = len(sub(rig.bind[i], rig.bind[j])) * k;
                if (lb < 1e-4f) continue;
                const V3 pi{out[i * 3], out[i * 3 + 1], out[i * 3 + 2]}, pj{out[j * 3], out[j * 3 + 1], out[j * 3 + 2]};
                const float s = len(sub(pi, pj)) / lb;
                worst = std::max(worst, std::max(s, s > 1e-6f ? 1 / s : 1e6f));
            }
            if (worst > 1.5f) ++a.stretchedTris, ++row.over;
            Audit::Worst& w = a.boneWorst[size_t(triBone[t])];
            if (worst > w.value) w = {worst, m, f};
            if (worst > a.triWorst.value) a.triWorst = {worst, m, f}, a.triWorstBone = triBone[t];
            if (worst > row.stretch) row.stretch = worst, row.stretchFrame = f;
            if (ownBand[t]) {
                if (worst > row.stretchOwn) {
                    row.stretchOwn = worst;
                    if (p.have[kHips] && p.have[kChest]) {   // (HOTD1's waist turn in this frame, from the standing one's)
                        const M3& hr = p.rot[kHips];
                        const M3 waist = mul(M3{hr[0], hr[3], hr[6], hr[1], hr[4], hr[7], hr[2], hr[5], hr[8]}, p.rot[kChest]);
                        const M3 d = mul(M3{standWaist[0], standWaist[3], standWaist[6], standWaist[1], standWaist[4], standWaist[7],
                                            standWaist[2], standWaist[5], standWaist[8]}, waist);
                        row.waistDeg = std::acos(std::clamp((d[0] + d[4] + d[8] - 1) / 2, -1.0f, 1.0f)) * 57.29578f;
                    }
                }
                if (worst > a.ownWorst.value) a.ownWorst = {worst, m, f}, a.ownWorstWaistDeg = row.waistDeg;
            } else {
                row.stretchRigid = std::max(row.stretchRigid, worst);
                if (worst > a.rigidWorst.value) a.rigidWorst = {worst, m, f};
            }
        }
        a.triTests += nt;
        row.tests += nt;
        // rigqa: the jaw (the face's corners against the rigid head: their own bone's place)
        if (a.headHeight > 0 && k > 0)
            for (size_t c : face) {
                const V3 rigid = place(rig.fileBone[c], rig.bind[c]);
                const float d = len(sub(V3{out[c * 3], out[c * 3 + 1], out[c * 3 + 2]}, rigid)) / (a.headHeight * k);
                if (d > row.jaw) row.jaw = d, row.jawFrame = f;
                if (d > a.jawWorst.value) a.jawWorst = {d, m, f};
            }
        // rigqa: HOTD1's own body: each drawn part's axes against the hips' scale
        if (p.scale > 0)
            for (size_t n = 0; n < sk.nodes.size(); ++n) {
                if (!sk.nodes[n].model) continue;
                const float* r = xf[n].rot;
                for (int ax = 0; ax < 3; ++ax) {
                    const float l = std::sqrt(r[ax] * r[ax] + r[3 + ax] * r[3 + ax] + r[6 + ax] * r[6 + ax]) / p.scale;
                    const float s = std::max(l, l > 1e-6f ? 1 / l : 1e6f);
                    if (s > row.hotd1) row.hotd1 = s;
                    if (s > a.hotd1Worst.value) a.hotd1Worst = {s, m, f};
                }
            }
    };
    for (int m = 0; m < anim.motionCount(); ++m) {
        if (anim.motionJoints(m) != sk.joints || anim.motionFrames(m) <= 0) continue;
        ++a.motions;
        Audit::MotionRow row;
        row.motion = m;
        for (int f = 1; f <= anim.motionFrames(m); ++f) {
            anim.pose(type, m, f, xf);
            frame(m, f, row);
        }
        a.perMotion.push_back(row);
    }
    // rigqa: the run-time look-at (body_look_at: the head turned up to 45 degrees each way, nodding): the standing frame
    // with the head part turned about its joint
    if (game.standMotion >= 0 && game.nodeOfRole[kHead] >= 0)
        for (int look : {kLookYawL, kLookYawR, kLookPitchU, kLookPitchD}) {
            anim.pose(type, game.standMotion, 1, xf);
            const size_t hn = size_t(game.nodeOfRole[kHead]);
            if (hn >= xf.size()) continue;
            const bool yaw = look == kLookYawL || look == kLookYawR;
            const float deg = yaw ? (look == kLookYawL ? 45.0f : -45.0f) : (look == kLookPitchU ? 25.0f : -25.0f);
            const M3 turn = slerp(ident(), arcRotation(yaw ? game.fwd : game.up, yaw ? game.right : game.fwd), deg / 90.0f);
            M3 r;
            std::copy(xf[hn].rot, xf[hn].rot + 9, r.begin());
            const M3 t = mul(turn, r);
            std::copy(t.begin(), t.end(), xf[hn].rot);
            Audit::MotionRow row;
            row.motion = look;
            frame(look, 1, row);
            a.perMotion.push_back(row);
        }
    if (const float l = std::sqrt(rigHeadSum[0] * rigHeadSum[0] + rigHeadSum[1] * rigHeadSum[1] + rigHeadSum[2] * rigHeadSum[2] +
                                  rigHeadSum[3] * rigHeadSum[3]); fit.fromRest || fit.nodeMode)
        a.headOwnMeanDeg = -1;   // (an angles-0 rest laid on the game's: the head takes HOTD1's own angles, no reference turn)
    else if (l > 0)
        a.headOwnMeanDeg = 2 * std::acos(std::min(1.0f, std::abs(rigHeadSum[3]) / l)) * 57.29578f;
    // the reference frame's turns against the means
    for (int w = 0; w < 2; ++w) {
        const int r = w ? kChest : kHead, par = w ? kHips : kChest;
        const int n = game.nodeOfRole[size_t(r)], pn = game.nodeOfRole[size_t(par)];
        if (n < 0 || pn < 0) continue;
        const M3& pr = game.standRot[size_t(pn)];
        const M3 prT{pr[0], pr[3], pr[6], pr[1], pr[4], pr[7], pr[2], pr[5], pr[8]};
        const std::array<float, 4> q = quatOf(mul(prT, game.standRot[size_t(n)]));
        const std::array<float, 4>& s = w ? chestSum : headSum;
        const float ls = std::sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2] + s[3] * s[3]);
        const float d = std::abs(q[0] * s[0] + q[1] * s[1] + q[2] * s[2] + q[3] * s[3]) / std::max(ls, 1e-9f);
        (w ? a.chestStandDeg : a.headStandDeg) = 2 * std::acos(std::min(1.0f, d)) * 57.29578f;
        // (the stand's and the mean's turns from the game's rest: every joint angle 0)
        (w ? a.chestStandRestDeg : a.headStandRestDeg) = 2 * std::acos(std::min(1.0f, std::abs(q[3]))) * 57.29578f;
        (w ? a.chestMeanRestDeg : a.headMeanRestDeg) = 2 * std::acos(std::min(1.0f, std::abs(s[3]) / std::max(ls, 1e-9f))) * 57.29578f;
    }
    return a;
}

} // namespace hotd::rig
