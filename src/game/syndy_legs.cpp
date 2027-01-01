#include "game/syndy_legs.h"

#include "game/pose_math.h"
#include "game/pose_page.h"

#include <algorithm>
#include <cmath>

namespace hotd::game {

namespace {
constexpr LegCalm kCalm[] = {{560, 51, 63, 87}, {561, 36, 50, 74}};
constexpr int kLegFirst = 10, kLegLast = 17;   // the joints: a hip, knee, ankle and toes a side
constexpr float kLift = 0.6f;                  // how much of the motion's kick the lift keeps

// a to b the short way round, t of it
Turn between(const Turn& a, const Turn& b, float t)
{
    const Turn d = a.back() * b;
    float n[3] = {d.m[2][1] - d.m[1][2], d.m[0][2] - d.m[2][0], d.m[1][0] - d.m[0][1]};
    const float s = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]), c = d.m[0][0] + d.m[1][1] + d.m[2][2] - 1.0f;
    if (s < 1e-6f) return t < 0.5f ? a : b;
    const float angle = std::atan2(s, c) * t, sn = std::sin(angle), cs = std::cos(angle);
    for (float& v : n) v /= s;
    Turn o;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) o.m[i][j] = n[i] * n[j] * (1 - cs) + (i == j ? cs : 0.0f);
    o.m[0][1] -= n[2] * sn, o.m[1][0] += n[2] * sn, o.m[0][2] += n[1] * sn, o.m[2][0] -= n[1] * sn, o.m[1][2] -= n[0] * sn, o.m[2][1] += n[0] * sn;
    return a * o;
}
} // namespace

const LegCalm* legCalm(int motion)
{
    for (const LegCalm& c : kCalm)
        if (c.motion == motion) return &c;
    return nullptr;
}

float legCalmAt(const LegCalm& c, int frame)
{
    const float s = std::clamp(float(frame - c.from) / float(c.to - c.from), 0.0f, 1.0f);
    return 0.5f * s * s * (3 - 2 * s) + 0.5f * (1 - (1 - s) * (1 - s));
}

void calmLegs(PagePose& p, const PagePose& from, const PagePose& top, const PagePose& rest, float t)
{
    for (int j = kLegFirst; j <= kLegLast; ++j) {
        const Turn a = turnOf(from.a + j * 3), z = turnOf(rest.a + j * 3);
        const Turn k = between(between(a, z, 0.5f), turnOf(top.a + j * 3), kLift);
        anglesOf(between(between(a, k, t), between(k, z, t), t), p.a + j * 3);
    }
}

} // namespace hotd::game
