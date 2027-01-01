#include "game/rig_gap.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace hotd::game {

namespace {
using P3 = std::array<float, 3>;
// points on a triangle, about kStep apart
void pointsOf(const float* t, std::vector<P3>& out)
{
    constexpr float kStep = 0.4f;
    float longest = 0;
    for (int i = 0; i < 3; ++i) longest = std::max(longest, std::hypot(t[i * 3] - t[(i + 1) % 3 * 3], t[i * 3 + 1] - t[(i + 1) % 3 * 3 + 1], t[i * 3 + 2] - t[(i + 1) % 3 * 3 + 2]));
    const int n = std::clamp(int(longest / kStep) + 1, 1, 12);
    for (int i = 0; i <= n; ++i)
        for (int j = 0; j <= n - i; ++j) {
            const float u = float(i) / float(n), v = float(j) / float(n), w = 1 - u - v;
            out.push_back({t[0] * w + t[3] * u + t[6] * v, t[1] * w + t[4] * u + t[7] * v, t[2] * w + t[5] * u + t[8] * v});
        }
}
float nearest(const std::vector<P3>& a, const std::vector<P3>& b, float enough)
{
    float best = 1e18f;
    for (const P3& p : a)
        for (const P3& q : b) {
            const float x = p[0] - q[0], y = p[1] - q[1], z = p[2] - q[2];
            if (const float d = x * x + y * y + z * z; d < best) {
                best = d;
                if (best < enough * enough) return std::sqrt(best);
            }
        }
    return std::sqrt(best);
}
} // namespace

std::vector<RigGap> rigGaps(const rig::RigModel& model, const rig::GamePose& pose, const std::vector<float>& pos, const std::vector<char>& shown, float limit)
{
    std::array<std::vector<P3>, rig::kRoles> of;
    std::array<int, rig::kRoles> count{};
    for (size_t t = 0; t < model.triRegion.size() && (t + 1) * 9 <= pos.size(); ++t) {
        if (t < shown.size() && !shown[t]) continue;
        const int v = t < model.triVariant.size() ? model.triVariant[t] : -1, r = v >= 0 ? v / 2 : model.triRegion[t];
        if (r < 0 || r >= rig::kRoles || pose.piece[size_t(r)]) continue;
        pointsOf(&pos[t * 9], of[size_t(r)]), ++count[size_t(r)];
    }
    // the body: the chest or the hips and all that reaches them, part by part
    std::array<bool, rig::kRoles> joined{};
    std::vector<P3> body;
    size_t start = rig::kRoles;
    for (size_t r = 0; r < of.size(); ++r)
        if (!of[r].empty() && (start == of.size() || of[r].size() > of[start].size())) start = r;
    std::vector<RigGap> out;
    if (start == of.size()) return out;
    joined[start] = true, body = of[start];
    for (const int r : {int(rig::kChest), int(rig::kHips)})   // (the waist: one body, whatever is worn over it)
        if (!joined[size_t(r)] && !of[size_t(r)].empty()) joined[size_t(r)] = true, body.insert(body.end(), of[size_t(r)].begin(), of[size_t(r)].end());
    for (bool more = true; more;) {
        more = false;
        for (size_t r = 0; r < of.size(); ++r)
            if (!joined[r] && !of[r].empty() && nearest(of[r], body, limit) <= limit) joined[r] = more = true, body.insert(body.end(), of[r].begin(), of[r].end());
    }
    for (size_t r = 0; r < of.size(); ++r)
        if (!joined[r] && !of[r].empty()) out.push_back({int(r), nearest(of[r], body, 0), count[r]});
    return out;
}

void rigGapTrace(const std::string& name, uint64_t frame, uint32_t body, int type, int motion, const rig::RigModel& model, const rig::GamePose& pose,
                 const std::vector<float>& pos, const std::vector<char>& shown)
{
    static FILE* f = std::getenv("HOTD_RIG_GAP") ? std::fopen(std::getenv("HOTD_RIG_GAP"), "w") : nullptr;
    if (!f) return;
    bool hurt = false;
    for (int r = 0; r < rig::kRoles; ++r) hurt = hurt || pose.wounded[size_t(r)] || pose.gone[size_t(r)];
    if (!hurt) return;
    static uint64_t looked = 0;
    if (frame % 6 != 0) return;
    ++looked;
    for (const RigGap& g : rigGaps(model, pose, pos, shown, kRigGap)) {
        std::string state;
        for (int r = 0; r < rig::kRoles; ++r)
            if (pose.gone[size_t(r)]) state += std::string(" ") + rig::roleName(r) + "=gone";
            else if (pose.wounded[size_t(r)]) state += std::string(" ") + rig::roleName(r) + "=" + std::to_string(int(pose.woundStep[size_t(r)])) + (pose.woundShort[size_t(r)] ? "s" : "");
        std::fprintf(f, "%llu %08x type %d %s motion %d: %s %.2f off, %d triangles;%s\n", (unsigned long long)frame, body, type, name.c_str(), motion, rig::roleName(g.role), g.gap, g.triangles, state.c_str());
    }
    if (looked % 500 == 0) std::fprintf(f, "looked at %llu\n", (unsigned long long)looked), std::fflush(f);
}

} // namespace hotd::game
