// HOTD2 add-on: cloth and lining (lining.h).
#include "addon/hotd2/lining.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <vector>

namespace hotd::hotd2 {

namespace {
constexpr double kLining = 0.12;      // how far each goes (a body is 16 units tall)
constexpr double kThin = 4;          // smaller than this: a hand or a foot, not a cloth with a lining
constexpr double kSamePlace = 0.35;   // cloth and lining split their pieces the other way about: they part that far

using V = std::array<double, 3>;
V sub(const V& a, const V& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
double dot(const V& a, const V& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V cross(const V& a, const V& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
std::array<long long, 3> key(const V& q, double unit)
{
    return {std::llrint(q[0] * unit), std::llrint(q[1] * unit), std::llrint(q[2] * unit)};
}
} // namespace

std::map<int, std::array<V, 3>> liningShifts(const Model& m)
{
    std::map<int, std::array<V, 3>> out;
    std::vector<std::array<V, 3>> P;
    std::vector<V> n;
    std::vector<int> ch;
    V lo{1e300, 1e300, 1e300}, hi{-1e300, -1e300, -1e300};
    for (size_t ci = 0; ci < m.chunks.size(); ++ci)
        for (const Strip& s : m.chunks[ci].strips)
            for (const auto& t : stripTriangles(s)) {
                std::array<V, 3> q;
                V sum{0, 0, 0};
                for (int k = 0; k < 3; ++k)
                    for (int i = 0; i < 3; ++i) {
                        q[size_t(k)][size_t(i)] = t[size_t(k)]->v[i];
                        sum[size_t(i)] += t[size_t(k)]->v[3 + i];
                        lo[size_t(i)] = std::min(lo[size_t(i)], q[size_t(k)][size_t(i)]);
                        hi[size_t(i)] = std::max(hi[size_t(i)], q[size_t(k)][size_t(i)]);
                    }
                V f = cross(sub(q[1], q[0]), sub(q[2], q[0]));
                if (dot(f, sum) < 0) f = {-f[0], -f[1], -f[2]};
                const double l = std::max(std::sqrt(dot(f, f)), 1e-12);
                P.push_back(q);
                n.push_back({f[0] / l, f[1] / l, f[2] / l});
                ch.push_back((s.ctrl & 3) >= 2 ? int(ci) : -1);   // (-1: drawn from both sides in HOTD2 too)
            }
    // (hands, feet: thin, not a cloth with a lining)
    if (P.empty() || std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]}) < kThin) return out;
    std::map<int, std::set<std::array<long long, 3>>> pts;
    for (size_t t = 0; t < P.size(); ++t)
        if (ch[t] >= 0)
            for (const V& q : P[t]) pts[ch[t]].insert(key(q, 10));
    // (nor the small parts of a longer model: the hand of Dr. Curien's that holds his cane, the Hangedman's claws. Their two
    // sides lie close together and were pulled apart, a hole at every edge)
    std::map<int, double> extent;
    for (const auto& [c, all] : pts)
        for (size_t i = 0; i < 3; ++i) {
            const auto [a, b] = std::minmax_element(all.begin(), all.end(), [i](const auto& x, const auto& y) { return x[i] < y[i]; });
            extent[c] = std::max(extent[c], double((*b)[i] - (*a)[i]) / 10);
        }
    std::set<std::pair<int, int>> twins;
    for (const auto& [a, pa] : pts)
        for (const auto& [b, pb] : pts) {
            if (a == b || std::max(extent[a], extent[b]) < kThin) continue;
            size_t both = 0;
            for (const auto& q : pa) both += pb.count(q);
            if (double(both) >= 0.7 * double(std::max(pa.size(), pb.size()))) twins.insert({a, b});
        }
    if (twins.empty()) return out;
    std::set<size_t> hit;
    for (size_t i = 0; i < P.size(); ++i) {
        if (ch[i] < 0) continue;
        for (size_t k = 0; k < P.size(); ++k) {
            if (ch[k] < 0 || !(dot(n[i], n[k]) < -0.9) || !twins.count({ch[i], ch[k]})) continue;
            double far = 0;
            for (const V& q : P[i]) far = std::max(far, std::fabs(dot(sub(q, P[k][0]), n[k])));
            if (far > kSamePlace) continue;
            const std::array<V, 3>& y = P[k];
            V mean{};
            for (int c = 0; c < 3; ++c) mean[size_t(c)] = (P[i][0][size_t(c)] + P[i][1][size_t(c)] + P[i][2][size_t(c)]) / 3;
            const V e = sub(y[1], y[0]), f = sub(y[2], y[0]);
            const double ee = dot(e, e), ef = dot(e, f), ff = dot(f, f), det = ee * ff - ef * ef;
            if (!(std::fabs(det) > 1e-20)) continue;
            for (int s = 0; s < 4; ++s) {   // does a point inside triangle i fall inside triangle k?
                V x = mean;
                if (s < 3)
                    for (int c = 0; c < 3; ++c) x[size_t(c)] = P[i][size_t(s)][size_t(c)] * 0.8 + mean[size_t(c)] * 0.2;
                const V d = sub(x, y[0]);
                const double de = dot(d, e), df = dot(d, f);
                const double g0 = (de * ff - df * ef) / det, g1 = (df * ee - de * ef) / det;
                if (g0 > 0.01 && g1 > 0.01 && g0 + g1 < 0.99) {
                    hit.insert(i), hit.insert(k);
                    break;
                }
            }
        }
    }
    std::map<std::pair<int, std::array<long long, 3>>, V> way;
    for (size_t i : hit)
        for (const V& q : P[i]) {
            V& w = way[{ch[i], key(q, 100)}];
            for (int c = 0; c < 3; ++c) w[size_t(c)] += n[i][size_t(c)];
        }
    for (size_t i : hit) {
        std::array<V, 3> r;
        for (int k = 0; k < 3; ++k) {
            const V& w = way[{ch[i], key(P[i][size_t(k)], 100)}];
            const double l = std::max(std::sqrt(dot(w, w)), 1e-9);
            for (int c = 0; c < 3; ++c) r[size_t(k)][size_t(c)] = kLining * w[size_t(c)] / l;
        }
        out[int(i)] = r;
    }
    return out;
}

} // namespace hotd::hotd2
