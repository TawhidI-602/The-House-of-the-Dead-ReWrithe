// rig_loose.h
#include "assets/rig_loose.h"

#include "assets/rig.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <vector>

namespace hotd::rig {

namespace {

constexpr float kReach = 0.02f;   // of the body's height: nearer than this two pieces touch
constexpr float kShoulder = 0.04f;  // so much farther from its shoulder than the whole chest was: the arm hangs in the air
constexpr float kEnd = 0.5f;       // a stump is the part's end at its joint: nothing of it farther along the part than this share
constexpr int kMostSteps = 24;    // a triangle's edge in so many points at most

float dist2(const V3& a, const V3& b)
{
    const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return x * x + y * y + z * z;
}

// points all over a triangle, no two neighbors farther apart than `step`
template <class F> void pointsOf(const RigModel& rig, size_t t, float step, F&& f)
{
    const V3 &a = rig.bind[t * 3], &b = rig.bind[t * 3 + 1], &c = rig.bind[t * 3 + 2];
    const float longest = std::sqrt(std::max({dist2(a, b), dist2(b, c), dist2(c, a)}));
    const int n = std::clamp(int(std::ceil(longest / step)), 1, kMostSteps);
    for (int i = 0; i <= n; ++i)
        for (int j = 0; j <= n - i; ++j) {
            const float u = float(i) / float(n), v = float(j) / float(n), w = 1 - u - v;
            f(V3{a[0] * w + b[0] * u + c[0] * v, a[1] * w + b[1] * u + c[1] * v, a[2] * w + b[2] * u + c[2] * v});
        }
}

class Cloud {   // points in boxes of the reach's size
public:
    explicit Cloud(float reach) : reach_(reach) {}
    void add(const V3& p, int of) { boxes_[key(p)].push_back({p, of}); }
    bool empty() const { return boxes_.empty(); }
    template <class F> void near(const V3& p, F&& f) const   // f(of) for the points in reach; true: stop
    {
        const std::array<int, 3> k = key(p);
        for (int x = -1; x <= 1; ++x)
            for (int y = -1; y <= 1; ++y)
                for (int z = -1; z <= 1; ++z)
                    if (const auto b = boxes_.find({k[0] + x, k[1] + y, k[2] + z}); b != boxes_.end())
                        for (const auto& [q, of] : b->second)
                            if (dist2(p, q) <= reach_ * reach_ && f(of)) return;
    }

private:
    std::array<int, 3> key(const V3& p) const { return {int(std::floor(p[0] / reach_)), int(std::floor(p[1] / reach_)), int(std::floor(p[2] / reach_))}; }
    float reach_;
    std::map<std::array<int, 3>, std::vector<std::pair<V3, int>>> boxes_;
};

} // namespace

void markLoose(RigModel& rig)
{
    const size_t nt = rig.triRegion.size();
    if (!rig.anyVariant || rig.bind.size() < nt * 3 || rig.triVariant.size() < nt) return;
    float lo = 1e30f, hi = -1e30f;
    for (size_t t = 0; t < nt; ++t)
        if (rig.triVariant[t] < 0)
            for (size_t k = 0; k < 3; ++k) lo = std::min(lo, rig.bind[t * 3 + k][1]), hi = std::max(hi, rig.bind[t * 3 + k][1]);
    const float reach = (hi - lo) * kReach;
    if (!(reach > 0)) return;

    std::vector<size_t> belt;
    std::array<std::vector<size_t>, kRoles> whole, stump;
    std::array<std::array<std::vector<size_t>, kStageShort + 1>, kRoles> hurt;
    for (size_t t = 0; t < nt; ++t) {
        const int v = rig.triVariant[t], r = v >= 0 ? v / 2 : rig.triRegion[t];
        if (v < 0) (r == kNoRole ? belt : whole[size_t(r)]).push_back(t);
        else if (v & 1) stump[size_t(r)].push_back(t);
        else if (t < rig.triStage.size() && rig.triStage[t] >= 1 && rig.triStage[t] <= kStageShort) hurt[size_t(r)][rig.triStage[t]].push_back(t);
    }
    const auto cloudOf = [&](const std::vector<size_t>& tris) {
        Cloud c(reach);
        for (const std::vector<size_t>* l : {&tris, static_cast<const std::vector<size_t>*>(&belt)})
            for (size_t t : *l) pointsOf(rig, t, reach * 0.7f, [&](const V3& p) { c.add(p, 0); });
        return c;
    };
    const auto touches = [&](const std::vector<size_t>& tris, const Cloud& c) {
        bool yes = false;
        for (size_t t : tris) {
            pointsOf(rig, t, reach * 0.7f, [&](const V3& p) { if (!yes) c.near(p, [&](int) { return yes = true; }); });
            if (yes) return true;
        }
        return false;
    };
    // a wound stage that hangs over nothing where the whole part stood on it (HOTD2's own torn-off upper half of a chest)
    for (int r = 0; r < kRoles; ++r) {
        const int p = r == kChest ? int(kHips) : regionParent(rig, r);
        if (p == kNoRole || !rig.hasDamage[size_t(r)] || whole[size_t(p)].empty()) continue;
        const Cloud under = cloudOf(whole[size_t(p)]);
        if (!touches(whole[size_t(r)], under)) continue;
        for (int s = 1; s <= kStageShort; ++s)
            if (!hurt[size_t(r)][size_t(s)].empty() && !touches(hurt[size_t(r)][size_t(s)], under)) {
                rig.stages[size_t(r)] = uint8_t(rig.stages[size_t(r)] & ~(1u << s));
                rig.log.push_back(std::string("; wounds: ") + roleName(r) + " stage " + std::to_string(s) + " left out: it would hang in the air");
            }
    }
    // the arms beside a chest blown apart
    if (const std::vector<size_t>& blown = hurt[kChest][3]; !blown.empty() && !whole[kChest].empty()) {
        // (at the shoulder: a hanging arm's elbow still touches what is left of the chest)
        const auto from = [&](const std::vector<size_t>& tris, const V3& p) {
            float best = 1e30f;
            for (size_t t : tris) pointsOf(rig, t, reach, [&](const V3& q) { best = std::min(best, dist2(p, q)); });
            return std::sqrt(best);
        };
        for (int side = 0; side < 2; ++side)
            if (const int b = rig.boneOfRole[side ? kUpperArmR : kUpperArmL]; b >= 0 && !whole[side ? kUpperArmR : kUpperArmL].empty())
                rig.armLoose[size_t(side)] = from(blown, rig.bones[size_t(b)].rest) > from(whole[kChest], rig.bones[size_t(b)].rest) + kShoulder * (hi - lo);
    }
    // the stumps, each piece of them by itself
    rig.triLoose.assign(nt, 0);
    for (int r = 0; r < kRoles; ++r) {
        const std::vector<size_t>& mine = stump[size_t(r)];
        const int p = regionParent(rig, r);
        if (mine.empty() || p == kNoRole) continue;
        std::vector<int> group(mine.size());
        std::iota(group.begin(), group.end(), 0);
        const auto top = [&](int i) { while (group[size_t(i)] != i) i = group[size_t(i)] = group[size_t(group[size_t(i)])]; return i; };
        Cloud all(reach);
        for (size_t i = 0; i < mine.size(); ++i) pointsOf(rig, mine[i], reach * 0.7f, [&](const V3& q) { all.add(q, int(i)); });
        for (size_t i = 0; i < mine.size(); ++i)
            pointsOf(rig, mine[i], reach * 0.7f, [&](const V3& q) { all.near(q, [&](int o) { group[size_t(top(o))] = top(int(i)); return false; }); });
        std::map<int, std::vector<size_t>> pieces;
        for (size_t i = 0; i < mine.size(); ++i) pieces[top(int(i))].push_back(mine[i]);
        // (Simon's HOTD2 body: the open skull of the wounded head stayed over the neck, held to it by a strip)
        const auto middle = [&](const std::vector<size_t>& tris) {
            V3 m{0, 0, 0};
            for (size_t t : tris)
                for (size_t k = 0; k < 9; ++k) m[k % 3] += rig.bind[t * 3 + k / 3][k % 3] / float(tris.size() * 3);
            return m;
        };
        if (const std::vector<size_t>& part = whole[size_t(r)]; !part.empty() && !whole[size_t(p)].empty()) {
            const V3 a = middle(whole[size_t(p)]), b = middle(part), d{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
            const auto along = [&](size_t corner) { const V3& q = rig.bind[corner]; return q[0] * d[0] + q[1] * d[1] + q[2] * d[2]; };
            float from = 1e30f, to = -1e30f;
            for (size_t t : part)
                for (size_t k = 0; k < 3; ++k) from = std::min(from, along(t * 3 + k)), to = std::max(to, along(t * 3 + k));
            for (size_t t : mine)
                for (size_t k = 0; k < 3; ++k)
                    if (along(t * 3 + k) > from + kEnd * (to - from)) rig.triLoose[t] = 0xFF;
        }
        for (int s = 0; s <= kStageShort; ++s) {
            const std::vector<size_t>& on = s == 0 ? whole[size_t(p)] : hurt[size_t(p)][size_t(s)];
            if (on.empty()) continue;
            const Cloud parent = cloudOf(on);
            for (const auto& [g, tris] : pieces)
                if (!touches(tris, parent))
                    for (size_t t : tris) rig.triLoose[t] = uint8_t(rig.triLoose[t] | (1u << s));
        }
    }
    if (std::all_of(rig.triLoose.begin(), rig.triLoose.end(), [](uint8_t b) { return b == 0; })) rig.triLoose.clear();
}

} // namespace hotd::rig
