// Character Maker: a head model built turned in its node (charmaker.h headFix). Dr. Curien's head model is built for his
// own motions (the developers' MO_kyu*, rig::ownMotionPrefix): they hold it on the chest ~97 degrees from what the
// people's motions do, so on any body the maker poses with the players' / women's motions his head lay on its side. The
// fix: the turn from the family's mean head-on-parent to his own motions' mean, applied to the head (and what hangs from
// it) about the head's joint. Measured from the player's own files at load (the arcade program's motion tables)
#include "game/charmaker.h"

#include "assets/arcade_anim.h"
#include "assets/rig.h"

#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <map>
#include <mutex>

namespace hotd::game::charmaker {

namespace {
using Q = std::array<float, 4>;   // (x, y, z, w)

Q quatOf(const float r[9])   // a row-major rotation (orthonormal)
{
    Q q;
    const float t = r[0] + r[4] + r[8];
    if (t > 0) {
        const float s = std::sqrt(t + 1.0f) * 2;
        q = {(r[7] - r[5]) / s, (r[2] - r[6]) / s, (r[3] - r[1]) / s, 0.25f * s};
    } else if (r[0] > r[4] && r[0] > r[8]) {
        const float s = std::sqrt(1.0f + r[0] - r[4] - r[8]) * 2;
        q = {0.25f * s, (r[1] + r[3]) / s, (r[2] + r[6]) / s, (r[7] - r[5]) / s};
    } else if (r[4] > r[8]) {
        const float s = std::sqrt(1.0f + r[4] - r[0] - r[8]) * 2;
        q = {(r[1] + r[3]) / s, 0.25f * s, (r[5] + r[7]) / s, (r[2] - r[6]) / s};
    } else {
        const float s = std::sqrt(1.0f + r[8] - r[0] - r[4]) * 2;
        q = {(r[2] + r[6]) / s, (r[5] + r[7]) / s, 0.25f * s, (r[3] - r[1]) / s};
    }
    return q;
}

std::array<float, 9> matOf(Q q)
{
    const float l = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    for (float& v : q) v /= l > 0 ? l : 1;
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    return {1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w),
            2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w),
            2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)};
}

std::mutex& fixLock()
{
    static std::mutex m;
    return m;
}
bool& fixesDone()
{
    static bool d = false;
    return d;
}
std::map<int, std::array<float, 9>>& owns()
{
    static std::map<int, std::array<float, 9>> o;
    return o;
}
std::map<int, std::array<float, 9>>& fixes()
{
    static std::map<int, std::array<float, 9>> f;
    return f;
}
}   // namespace

int headNode(const CreatureAnimations& anim, int type)
{
    const Skeleton& sk = anim.skeleton(type);
    for (size_t n = 0; n < sk.nodes.size(); ++n)
        if (anim.partClass(type, sk.nodes[n].joint) == 1 && sk.nodes[n].parent >= 0)
            return int(n);   // (the topmost: parents come before their children)
    return -1;
}

bool headTurns(const CreatureAnimations& anim, int type, float own[9], float family[9])
{
    const char* prefix = rig::ownMotionPrefix(type);
    const int h = type >= 0 && type < anim.typeCount() ? headNode(anim, type) : -1;
    if (!prefix || h < 0)
        return false;
    const int p = anim.skeleton(type).nodes[size_t(h)].parent;
    Q sum[2] = {{0, 0, 0, 0}, {0, 0, 0, 0}};
    std::vector<Xform> xf;
    for (int m = 0; m < anim.motionCount(); ++m) {
        if (anim.motionJoints(m) != anim.skeleton(type).joints || anim.motionFrames(m) <= 0)
            continue;
        const int which = anim.motionName(m).rfind(prefix, 0) == 0 ? 0 : 1;
        for (int f = 1; f <= anim.motionFrames(m); ++f) {
            anim.pose(type, m, f, xf);
            if (xf.size() <= size_t(h))
                continue;
            const rig::M3 hr = rig::orthonormal(xf[size_t(h)].rot), pr = rig::orthonormal(xf[size_t(p)].rot);
            float l[9];   // (the head in its parent's frame: pr^T hr)
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j)
                    l[i * 3 + j] = pr[size_t(i)] * hr[size_t(j)] + pr[size_t(3 + i)] * hr[size_t(3 + j)] + pr[size_t(6 + i)] * hr[size_t(6 + j)];
            Q q = quatOf(l);
            Q& s = sum[which];
            if (q[0] * s[0] + q[1] * s[1] + q[2] * s[2] + q[3] * s[3] < 0)
                for (float& v : q) v = -v;
            for (int i = 0; i < 4; ++i) s[size_t(i)] += q[size_t(i)];
        }
    }
    if (sum[0][3] == 0 && sum[0][0] == 0 && sum[0][1] == 0 && sum[0][2] == 0)
        return false;
    const auto a = matOf(sum[0]), b = matOf(sum[1]);
    for (int i = 0; i < 9; ++i) own[i] = a[size_t(i)], family[i] = b[size_t(i)];
    return true;
}

void computeHeadFixes(const CreatureAnimations& anim)
{
    // (once: the same game files give the same turns; the game's view may load on its loader thread)
    std::lock_guard<std::mutex> lock(fixLock());
    if (fixesDone())
        return;
    for (const Body& b : bodies()) {
        float own[9], fam[9];
        if (!headTurns(anim, b.type, own, fam))
            continue;
        std::array<float, 9> c;   // fam^T own: the family's mean turned onto his own
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                c[size_t(i * 3 + j)] = fam[i] * own[j] + fam[3 + i] * own[3 + j] + fam[6 + i] * own[6 + j];
        // only its twist about the head's x (the side-to-side axis: the model is built pitched ~97 degrees back). His
        // own clips also hold the head turned and tilted the way his scenes look (the shocked "gaku" ones 15-20 degrees
        // more than his talk): that part is his acting, not the model's build, and is left to the body's motions
        Q q = quatOf(c.data());
        q = {q[0], 0, 0, q[3]};
        c = matOf(q);
        fixes()[b.type] = c;
        std::array<float, 9> o;   // (the head's mean turn once fixed: fam c; headOffDeg measures against it)
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                o[size_t(i * 3 + j)] = fam[i * 3] * c[size_t(j)] + fam[i * 3 + 1] * c[size_t(3 + j)] + fam[i * 3 + 2] * c[size_t(6 + j)];
        owns()[b.type] = o;
    }
    fixesDone() = true;
}

const float* headFix(int type)
{
    std::lock_guard<std::mutex> lock(fixLock());
    const auto it = fixes().find(type);
    return it == fixes().end() ? nullptr : it->second.data();   // (never changed once made)
}

}   // namespace hotd::game::charmaker


namespace hotd::game::charmaker {
const float* headOwn(int type)
{
    std::lock_guard<std::mutex> lock(fixLock());
    const auto it = owns().find(type);
    return it == owns().end() ? nullptr : it->second.data();
}

float headOffDeg(const float parent[9], const float head[9], int type)
{
    const float* own = headOwn(type);
    if (!own)
        return -1;
    const rig::M3 pr = rig::orthonormal(parent), hr = rig::orthonormal(head);
    float t = 0;   // trace(own^T (pr^T hr))
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            const float l = pr[size_t(i)] * hr[size_t(j)] + pr[size_t(3 + i)] * hr[size_t(3 + j)] + pr[size_t(6 + i)] * hr[size_t(6 + j)];
            t += own[i * 3 + j] * l;
        }
    return std::acos(std::clamp((t - 1) / 2, -1.0f, 1.0f)) * 57.29578f;
}
}   // namespace hotd::game::charmaker
