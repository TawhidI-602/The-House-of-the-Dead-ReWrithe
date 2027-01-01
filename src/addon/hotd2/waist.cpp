// HOTD2 add-on: the waist band (waist.h).
#include "addon/hotd2/waist.h"

#include <algorithm>
#include <cmath>

namespace hotd::hotd2 {

namespace {
constexpr int kSegments = 16;
constexpr double kOverlap = 0.15;

struct Slice {
    double c[2], r[2], y;
};
// centre, half extents (x, z) and height of the top or bottom fifth of a part's corners
Slice slice(const std::vector<Point>& pts, bool top)
{
    double lo = pts[0][1], hi = pts[0][1];
    for (const Point& p : pts) lo = std::min(lo, p[1]), hi = std::max(hi, p[1]);
    const double cut = top ? hi - 0.2 * (hi - lo) : lo + 0.2 * (hi - lo);
    double a[2] = {1e300, 1e300}, b[2] = {-1e300, -1e300};
    for (const Point& p : pts)
        if (top ? p[1] >= cut : p[1] <= cut)
            for (int i = 0; i < 2; ++i) a[i] = std::min(a[i], p[size_t(2 * i)]), b[i] = std::max(b[i], p[size_t(2 * i)]);
    Slice s;
    for (int i = 0; i < 2; ++i) s.c[i] = (a[i] + b[i]) / 2, s.r[i] = std::max((b[i] - a[i]) / 2, 1e-3);
    s.y = top ? hi : lo;
    return s;
}
} // namespace

Band waistBand(const std::vector<Point>& chest, const std::vector<Point>& hips)
{
    Band out;
    if (chest.empty() || hips.empty()) return out;
    const Slice t = slice(chest, false), b = slice(hips, true);
    if (t.y <= b.y) return out;
    const double span = t.y - b.y;
    const double y0 = b.y - kOverlap * span - 0.05, y1 = t.y + kOverlap * span + 0.05;
    auto ring = [](const Slice& s, double y, int k) {
        const double a = 2 * 3.14159265358979323846 * k / kSegments;
        return Point{s.c[0] + s.r[0] * 0.98 * std::cos(a), y, s.c[1] + s.r[1] * 0.98 * std::sin(a)};
    };
    for (int k = 0; k < kSegments; ++k) {
        const int k2 = (k + 1) % kSegments;
        const Point quad[6] = {ring(t, y1, k), ring(b, y0, k), ring(b, y0, k2), ring(t, y1, k), ring(b, y0, k2), ring(t, y1, k2)};
        static const int kRing[6] = {0, 1, 1, 0, 1, 0};
        for (int i = 0; i < 6; ++i) {
            const Slice& s = kRing[i] == 0 ? t : b;
            Point n{quad[i][0] - s.c[0], 0.0, quad[i][2] - s.c[1]};
            const double l = std::max(std::sqrt(n[0] * n[0] + n[2] * n[2]), 1e-9);
            n[0] /= l, n[2] /= l;
            out.pos.push_back(quad[i]);
            out.nrm.push_back(n);
            out.ring.push_back(kRing[i]);
        }
    }
    for (size_t i = 0; i < out.pos.size(); i += 3) {   // wound outward
        const Point &p = out.pos[i], &q = out.pos[i + 1], &r = out.pos[i + 2];
        const double u[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]}, v[3] = {r[0] - p[0], r[1] - p[1], r[2] - p[2]};
        const double g[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
        double d = 0;
        for (int c = 0; c < 3; ++c) d += g[c] * (out.nrm[i][size_t(c)] + out.nrm[i + 1][size_t(c)] + out.nrm[i + 2][size_t(c)]);
        if (d < 0) {
            std::swap(out.pos[i + 1], out.pos[i + 2]);
            std::swap(out.nrm[i + 1], out.nrm[i + 2]);
            std::swap(out.ring[i + 1], out.ring[i + 2]);
        }
    }
    return out;
}

} // namespace hotd::hotd2
