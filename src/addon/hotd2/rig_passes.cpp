// HOTD2 add-on: the two skeleton fix-ups (character_passes.h). The prototype's waistskin.py and reparent.py.
#include "addon/hotd2/character_passes.h"


#include <algorithm>
#include <cmath>

namespace hotd::hotd2 {

namespace {

constexpr int kChest = 1, kHips = 9, kHead = 2;
constexpr double kStripShare = 0.3, kOverlap = 0.25;
constexpr double kHipsShare = 0.4;   // the hips' top share that takes part of the chest's turn

double percentile(std::vector<double> v, double q)   // (linear between the two nearest, as numpy)
{
    std::sort(v.begin(), v.end());
    const double at = q / 100.0 * double(v.size() - 1);
    const size_t lo = size_t(at);
    const double f = at - double(lo);
    return lo + 1 < v.size() ? v[lo] + (v[lo + 1] - v[lo]) * f : v[lo];
}

// the corner's height along `up`, of the position as the file holds it (32-bit)
double height(const D3& p, const D3& up)
{
    return double(float(p[0])) * up[0] + double(float(p[1])) * up[1] + double(float(p[2])) * up[2];
}

struct Quat {
    double x, y, z, w;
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

ClipChannel* channelOf(CharClip& c, int node, bool rotation)
{
    for (ClipChannel& ch : c.channels)
        if (ch.node == node && ch.rotation == rotation) return &ch;
    return nullptr;
}

} // namespace

void skinWaist(CharacterModel& model)
{
    if (model.band.empty()) return;
    D3 up{};
    double length = 0;
    for (int i = 0; i < 3; ++i) up[size_t(i)] = model.world[kHead][size_t(i)] - model.world[kHips][size_t(i)], length += up[size_t(i)] * up[size_t(i)];
    length = std::sqrt(length);
    if (length < 1e-6) up = {0, 1, 0}, length = 1;
    for (double& u : up) u /= length;

    std::vector<double> chest, hips;
    for (const auto& group : model.parts)
        for (const Triangle& t : group)
            for (int k = 0; k < 3; ++k) {
                if (t.joint[k] == kChest) chest.push_back(height(t.p[size_t(k)], up));
                if (t.joint[k] == kHips) hips.push_back(height(t.p[size_t(k)], up));
            }
    if (chest.empty() || hips.empty()) return;
    const double chestLow = percentile(chest, 1), chestHigh = *std::max_element(chest.begin(), chest.end());
    const double hipsLow = percentile(hips, 1), hipsTop = percentile(hips, 99);
    const double move = std::max(chestLow - hipsTop, 0.0) + kOverlap;
    // the strip is at least 3 x the distance it is pulled down (a shorter one folds over itself), and the twist between
    // chest and hips is spread linearly over that strip and the hips' top
    const double strip = std::min(std::max(kStripShare * (chestHigh - chestLow), 3.0 * move), 0.75 * (chestHigh - chestLow));
    const double low = hipsTop - kHipsShare * (hipsTop - hipsLow), high = chestLow + strip;

    for (auto& group : model.parts)
        for (Triangle& t : group)
            for (int k = 0; k < 3; ++k) {
                D3& p = t.p[size_t(k)];
                for (double& x : p) x = double(float(x));
                const double h = height(p, up);
                const bool inChest = t.joint[k] == kChest && h < chestLow + strip, inHips = t.joint[k] == kHips && h > low;
                if (!inChest && !inHips) continue;
                if (inChest) {
                    const double s = std::clamp((h - chestLow) / strip, 0.0, 1.0);   // 0 at the chest's bottom edge
                    for (int a = 0; a < 3; ++a) p[size_t(a)] -= (1 - s) * move * up[size_t(a)];
                }
                const double now = p[0] * up[0] + p[1] * up[1] + p[2] * up[2];
                const double share = std::clamp((now - low) / (high - low), 0.0, 1.0);
                t.joint[k] = kChest, t.joint2[k] = kHips;
                t.weight[k] = float(share);
            }
    model.band.clear();
    model.materials.pop_back();
    model.bandMaterial = -1;
}

bool chestUnderHips(CharacterModel& model, std::string& err, int chestNode, int hipsNode)
{
    if (model.nodes.size() <= size_t(std::max(chestNode, hipsNode)) || model.nodes[chestNode].parent != model.nodes[hipsNode].parent) {
        err = model.body + ": chest and hips are not side by side";
        return false;
    }
    CharNode& chest = model.nodes[chestNode];
    CharNode& hips = model.nodes[hipsNode];
    if (chest.parent >= 0) {
        auto& kids = model.nodes[size_t(chest.parent)].children;
        kids.erase(std::remove(kids.begin(), kids.end(), chestNode), kids.end());
    }
    chest.parent = hipsNode;
    hips.children.push_back(chestNode);
    D3 offset;
    for (int i = 0; i < 3; ++i) offset[size_t(i)] = chest.translation[size_t(i)] - hips.translation[size_t(i)];
    auto quat = [](const std::array<double, 4>& r) { return Quat{r[0], r[1], r[2], r[3]}; };
    const Quat hipsRest = quat(hips.rotation), chestRest = quat(chest.rotation);
    chest.translation = offset;
    if (hips.rotation != std::array<double, 4>{0, 0, 0, 1}) {   // (a re-bound body: the chest in the turned hips' space)
        const Quat inverse = conj(hipsRest), q = mul(inverse, chestRest);
        chest.translation = rotate(inverse, offset);
        chest.rotation = {q.x, q.y, q.z, q.w};
    }

    for (CharClip& c : model.clips) {
        const bool h = channelOf(c, hipsNode, true) != nullptr;
        if (!h && !channelOf(c, chestNode, true)) continue;
        if (!channelOf(c, chestNode, true)) c.channels.push_back({chestNode, true, {}});
        const size_t F = size_t(c.frames);
        std::vector<float> turns(4 * F), places(3 * F);
        const ClipChannel* hc = channelOf(c, hipsNode, true);
        ClipChannel* cc = channelOf(c, chestNode, true);
        for (size_t f = 0; f < F; ++f) {
            auto at = [&](const ClipChannel* ch, const Quat& rest) {
                if (!ch || ch->values.empty()) return rest;
                return Quat{ch->values[4 * f], ch->values[4 * f + 1], ch->values[4 * f + 2], ch->values[4 * f + 3]};
            };
            const Quat inverse = conj(at(hc, hipsRest)), q = mul(inverse, at(cc, chestRest));
            const D3 t = rotate(inverse, offset);
            turns[4 * f] = float(q.x), turns[4 * f + 1] = float(q.y), turns[4 * f + 2] = float(q.z), turns[4 * f + 3] = float(q.w);
            for (int a = 0; a < 3; ++a) places[3 * f + size_t(a)] = float(t[size_t(a)]);
        }
        cc->values = std::move(turns);
        c.channels.push_back({chestNode, false, std::move(places)});
    }
    return true;
}

} // namespace hotd::hotd2
