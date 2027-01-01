// HOTD2 add-on: the free fit (shape_fit.h).
#include "addon/hotd2/shape_fit.h"

#include "addon/hotd2/cancel.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace hotd::hotd2 {

std::vector<V3> spread(const std::vector<V3>& v, size_t n)
{
    if (v.size() <= n || n < 2) return v;
    std::vector<V3> out;
    const double step = double(v.size() - 1) / double(n - 1);
    for (size_t i = 0; i < n; ++i) out.push_back(v[i + 1 == n ? v.size() - 1 : size_t(double(i) * step)]);
    return out;
}

double chamfer(const std::vector<V3>& a, const std::vector<V3>& b, double bound)
{
    checkCancel();
    if (a.empty() || b.empty()) return std::numeric_limits<double>::max();
    std::vector<double> near(b.size(), std::numeric_limits<double>::max());
    double there = 0;
    for (const V3& p : a) {
        double best = std::numeric_limits<double>::max();
        for (size_t j = 0; j < b.size(); ++j) {
            const double x = p[0] - b[j][0], y = p[1] - b[j][1], z = p[2] - b[j][2], d = x * x + y * y + z * z;
            best = std::min(best, d), near[j] = std::min(near[j], d);
        }
        there += std::sqrt(best);
        if (there / double(a.size()) >= bound) return there / double(a.size());
    }
    double back = 0;
    for (double d : near) back += std::sqrt(d);
    return there / double(a.size()) + back / double(b.size());
}

ShapeFit shapeFit(const std::vector<V3>& src, const std::vector<V3>& dst, double uniform)
{
    auto box = [](const std::vector<V3>& v, V3& lo, V3& hi) {
        lo = hi = v[0];
        for (const V3& p : v)
            for (size_t a = 0; a < 3; ++a) lo[a] = std::min(lo[a], p[a]), hi[a] = std::max(hi[a], p[a]);
    };
    ShapeFit best;
    best.err = std::numeric_limits<double>::max();
    if (src.empty() || dst.empty()) return best;
    V3 dlo, dhi;
    box(dst, dlo, dhi);
    const std::vector<V3> a = spread(src, 500), b = spread(dst, 500);
    const int perms[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
    for (const auto& perm : perms)
        for (int signs = 0; signs < 8; ++signs) {
            M3 r;
            for (auto& row : r.m)
                for (double& x : row) x = 0;
            for (int i = 0; i < 3; ++i) r.m[i][perm[i]] = (signs >> (2 - i)) & 1 ? -1 : 1;
            if (det(r) < 0) continue;
            for (int i = 0; i < 3; ++i) r.m[i][2] = -r.m[i][2];   // (the mirror)
            std::vector<V3> turned;
            for (const V3& p : src) turned.push_back(r * p);
            V3 lo, hi, per, scale, t;
            box(turned, lo, hi);
            for (size_t i = 0; i < 3; ++i) per[i] = std::max(dhi[i] - dlo[i], 1e-4) / std::max(hi[i] - lo[i], 1e-4);
            const double one = std::cbrt(per[0] * per[1] * per[2]);
            for (size_t i = 0; i < 3; ++i) {
                scale[i] = std::pow(per[i], 1 - uniform) * std::pow(one, uniform);
                t[i] = (dlo[i] + dhi[i]) / 2 - scale[i] * (lo[i] + hi[i]) / 2;
            }
            M3 m = r;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j) m.m[i][j] *= scale[size_t(i)];
            std::vector<V3> moved;
            for (const V3& p : a) moved.push_back(m * p + t);
            const double err = chamfer(moved, b, best.err);
            if (err < best.err) best = {m, t, err};
        }
    return best;
}

} // namespace hotd::hotd2
