#include "game/poolfloor.h"
#include "game/ragdoll.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace hotd::game {

namespace {

constexpr int kCells = 16;   // the square's grid: a floor piece is followed cell by cell, so a wall stops it within a cell

struct P3 { float x, y, z; };

// a convex polygon cut by the half space s * p[axis] <= s * at
void cut(std::vector<P3>& poly, int axis, float at, float s)
{
    std::vector<P3> out;
    const size_t n = poly.size();
    for (size_t i = 0; i < n; ++i) {
        const P3 &a = poly[i], &b = poly[(i + 1) % n];
        const float da = s * ((axis ? a.z : a.x) - at), db = s * ((axis ? b.z : b.x) - at);
        if (da <= 0) out.push_back(a);
        if ((da < 0 && db > 0) || (da > 0 && db < 0)) {
            const float t = da / (da - db);
            out.push_back({a.x + t * (b.x - a.x), a.y + t * (b.y - a.y), a.z + t * (b.z - a.z)});
        }
    }
    poly.swap(out);
}

// a convex polygon without what another one covers (seen from above), as convex pieces
void without(const std::vector<P3>& poly, const std::vector<P3>& cover, std::vector<std::vector<P3>>& out)
{
    float turn = 0;
    for (size_t i = 1; i + 1 < cover.size(); ++i)
        turn += (cover[i].x - cover[0].x) * (cover[i + 1].z - cover[0].z) - (cover[i].z - cover[0].z) * (cover[i + 1].x - cover[0].x);
    const float s = turn >= 0 ? 1.0f : -1.0f;
    std::vector<P3> rest = poly;
    for (size_t e = 0; e < cover.size() && rest.size() >= 3; ++e) {
        const P3 &a = cover[e], &b = cover[(e + 1) % cover.size()];
        const float len = std::hypot(b.x - a.x, b.z - a.z);
        if (len < 1e-5f) continue;
        std::vector<P3> in, off;
        for (size_t i = 0; i < rest.size(); ++i) {
            const P3 &p = rest[i], &q = rest[(i + 1) % rest.size()];
            auto side = [&](const P3& v) { return s * ((b.x - a.x) * (v.z - a.z) - (b.z - a.z) * (v.x - a.x)) / len; };
            const float dp = side(p), dq = side(q);
            if (dp >= 0) in.push_back(p);
            if (dp <= 0) off.push_back(p);
            if ((dp < 0 && dq > 0) || (dp > 0 && dq < 0)) {
                const float t = dp / (dp - dq);
                const P3 m{p.x + t * (q.x - p.x), p.y + t * (q.y - p.y), p.z + t * (q.z - p.z)};
                in.push_back(m), off.push_back(m);
            }
        }
        if (off.size() >= 3) out.push_back(std::move(off));
        rest.swap(in);
    }
}

float areaOf(const std::vector<P3>& p)
{
    float a = 0;
    for (size_t n = 1; n + 1 < p.size(); ++n) a += 0.5f * std::fabs((p[n].x - p[0].x) * (p[n + 1].z - p[0].z) - (p[n].z - p[0].z) * (p[n + 1].x - p[0].x));
    return a;
}

struct Piece {
    std::vector<P3> poly;
    P3 mid{0, 0, 0};
    float nx = 0, nz = 0;   // its slope: height change along x and z
    int prop = -1;
    bool in = false;
};

// the upright triangle t between a and b (the way from piece to piece, over the floor), and too high to step over
bool wallBetween(const float* t, const P3& a, const P3& b)
{
    const float top = std::max({t[1], t[4], t[7]});
    if (top < std::max(a.y, b.y) + kPoolStep * 0.5f && top < std::min(a.y, b.y) + kPoolStep) return false;   // (a riser, a low kerb)
    const float h = std::max(a.y, b.y) + 0.6f;
    const float o[3] = {a.x, h, a.z}, d[3] = {b.x - a.x, 0, b.z - a.z};
    const float e1[3] = {t[3] - t[0], t[4] - t[1], t[5] - t[2]}, e2[3] = {t[6] - t[0], t[7] - t[1], t[8] - t[2]};
    const float p[3] = {d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]};
    const float det = e1[0] * p[0] + e1[1] * p[1] + e1[2] * p[2];
    if (std::fabs(det) < 1e-9f) return false;
    const float s[3] = {o[0] - t[0], o[1] - t[1], o[2] - t[2]};
    const float u = (s[0] * p[0] + s[1] * p[1] + s[2] * p[2]) / det;
    if (u < 0 || u > 1) return false;
    const float q[3] = {s[1] * e1[2] - s[2] * e1[1], s[2] * e1[0] - s[0] * e1[2], s[0] * e1[1] - s[1] * e1[0]};
    const float v = (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]) / det;
    if (v < 0 || u + v > 1) return false;
    const float at = (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]) / det;
    return at >= 0 && at <= 1;
}

bool heightOn(const float* t, float x, float z, float& y)
{
    const float bx = t[3] - t[0], bz = t[5] - t[2], cx = t[6] - t[0], cz = t[8] - t[2], den = bx * cz - bz * cx;
    if (std::fabs(den) < 1e-6f) return false;
    const float px = x - t[0], pz = z - t[2], v = (px * cz - pz * cx) / den, w = (bx * pz - bz * px) / den;
    if (v < -0.002f || w < -0.002f || v + w > 1.002f) return false;
    y = t[1] + v * (t[4] - t[1]) + w * (t[7] - t[1]);
    return true;
}

} // namespace

PoolGround poolGround(const RagdollWalls* w, float x, float y, float z, float half, float r, const std::vector<RagdollWalls::Prop>* props)
{
    PoolGround g;
    if (w && !props) props = &w->props;
    if (!w || w->objs.empty() || (w->active.empty() && props->empty())) return g;
    g.world = true;
    g.y = g.lo = g.hi = y;
    const float x0 = x - half, z0 = z - half, x1 = x + half, z1 = z + half, cell = 2 * half / float(kCells);
    const float low = y - kPoolDown - half, high = y + kPoolUp + half;
    std::vector<const float*> floors, walls;
    std::vector<int> whose;   // floors' prop (-1: the world's)
    auto gather = [&](const RagdollWalls::Obj& o, int prop) {
        if (o.hi[0] < x0 || o.lo[0] > x1 || o.hi[2] < z0 || o.lo[2] > z1 || o.hi[1] < low || o.lo[1] > high) return;
        for (const std::vector<float>* v : {&o.floors, &o.tris})
            for (size_t t = 0; t + 11 < v->size(); t += 12) {
                const float* p = &(*v)[t];
                if (std::max({p[0], p[3], p[6]}) < x0 || std::min({p[0], p[3], p[6]}) > x1 || std::max({p[2], p[5], p[8]}) < z0 ||
                    std::min({p[2], p[5], p[8]}) > z1 || std::max({p[1], p[4], p[7]}) < low || std::min({p[1], p[4], p[7]}) > high)
                    continue;
                (v == &o.floors ? floors : walls).push_back(p);
                if (v == &o.floors) whose.push_back(prop);
            }
    };
    for (const int oi : w->active)
        if (oi >= 0 && size_t(oi) < w->objs.size()) gather(w->objs[size_t(oi)], -1);
    for (size_t i = 0; i < props->size(); ++i) gather((*props)[i].o, int(i));
    // the floor under the body: the highest up to kPoolUnder over the height the game gives it, else the nearest above or below
    float best = 1e30f;
    for (size_t i = 0; i < floors.size(); ++i) {
        float h = 0;
        if (!heightOn(floors[i], x, z, h) || h > y + kPoolUp || h < y - kPoolDown) continue;
        const float up = h - y, cost = up > kPoolUnder ? 1.5f * up : up < -0.5f ? -up : 0.0f;
        if (cost < best - 1e-4f || (cost < best + 1e-4f && h > g.y)) best = cost, g.y = h, g.found = true, g.prop = whose[i];
    }
    // the ground cut into the grid's cells
    std::vector<Piece> pieces;
    std::array<std::vector<int>, size_t(kCells * kCells)> at;
    auto cellOf = [&](float v, float from) { return std::clamp(int((v - from) / cell), 0, kCells - 1); };
    for (size_t fi = 0; fi < floors.size(); ++fi) {
        const float* t = floors[fi];
        for (int i = cellOf(std::min({t[0], t[3], t[6]}), x0), i1 = cellOf(std::max({t[0], t[3], t[6]}), x0); i <= i1; ++i)
            for (int k = cellOf(std::min({t[2], t[5], t[8]}), z0), k1 = cellOf(std::max({t[2], t[5], t[8]}), z0); k <= k1; ++k) {
                Piece pc;
                pc.poly = {{t[0], t[1], t[2]}, {t[3], t[4], t[5]}, {t[6], t[7], t[8]}};
                cut(pc.poly, 0, x0 + cell * float(i), -1), cut(pc.poly, 0, x0 + cell * float(i + 1), 1);
                cut(pc.poly, 1, z0 + cell * float(k), -1), cut(pc.poly, 1, z0 + cell * float(k + 1), 1);
                if (pc.poly.size() < 3) continue;
                float area = 0;
                for (size_t n = 1; n + 1 < pc.poly.size(); ++n) {
                    const P3 &a = pc.poly[0], &b = pc.poly[n], &c = pc.poly[n + 1];
                    const float s = 0.5f * std::fabs((b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x));
                    area += s;
                    pc.mid.x += s * (a.x + b.x + c.x) / 3, pc.mid.y += s * (a.y + b.y + c.y) / 3, pc.mid.z += s * (a.z + b.z + c.z) / 3;
                }
                if (area < 1e-4f) continue;
                pc.mid.x /= area, pc.mid.y /= area, pc.mid.z /= area;
                const float ny = t[10] != 0 ? t[10] : 1.0f;
                pc.nx = -t[9] / ny, pc.nz = -t[11] / ny;
                pc.prop = whose[fi];
                at[size_t(i * kCells + k)].push_back(int(pieces.size()));
                pieces.push_back(std::move(pc));
            }
    }
    // from the pieces under the middle, piece to piece
    std::vector<int> todo;
    if (!g.found) {   // its middle just past an edge: the floor beside it, at the height the game gives the body
        float near = 0.7f * r;
        int first = -1;
        for (size_t n = 0; n < pieces.size(); ++n) {
            const Piece& p = pieces[n];
            const float d = std::hypot(p.mid.x - x, p.mid.z - z), up = p.mid.y - y;
            if (d < near && up > -0.5f && up < kPoolUnder) near = d, first = int(n);
        }
        if (first < 0) return g;
        Piece& p = pieces[size_t(first)];
        g.found = p.in = true, g.y = p.mid.y, g.prop = p.prop;
        todo.push_back(first);
    }
    const int mi = kCells / 2;
    for (int i = mi - 1; i <= mi; ++i)
        for (int k = mi - 1; k <= mi; ++k)
            for (const int n : at[size_t(i * kCells + k)]) {
                Piece& p = pieces[size_t(n)];
                const float here = p.mid.y + p.nx * (x - p.mid.x) + p.nz * (z - p.mid.z);
                if (!p.in && std::fabs(here - g.y) < 0.3f) p.in = true, todo.push_back(n);
            }
    while (!todo.empty()) {
        const Piece p = pieces[size_t(todo.back())];
        todo.pop_back();
        const int ci = cellOf(p.mid.x, x0), ck = cellOf(p.mid.z, z0);
        for (int i = std::max(ci - 1, 0); i <= std::min(ci + 1, kCells - 1); ++i)
            for (int k = std::max(ck - 1, 0); k <= std::min(ck + 1, kCells - 1); ++k)
                for (const int m : at[size_t(i * kCells + k)]) {
                    Piece& q = pieces[size_t(m)];
                    if (q.in) continue;
                    // the rise where they meet: both planes at the middle of the way
                    const float mx = 0.5f * (p.mid.x + q.mid.x), mz = 0.5f * (p.mid.z + q.mid.z);
                    const float hp = p.mid.y + p.nx * (mx - p.mid.x) + p.nz * (mz - p.mid.z), hq = q.mid.y + q.nx * (mx - q.mid.x) + q.nz * (mz - q.mid.z);
                    if (std::fabs(hp - hq) > kPoolStep) continue;
                    if (std::any_of(walls.begin(), walls.end(), [&](const float* t) { return wallBetween(t, p.mid, q.mid); })) continue;
                    q.in = true;
                    todo.push_back(m);
                }
    }
    // what it covers: the top layer only (a plate on a floor, a step on its slab: the blood is half clear, two layers would show)
    g.lo = 1e30f, g.hi = -1e30f;
    for (std::vector<int>& cellPieces : at) {
        std::sort(cellPieces.begin(), cellPieces.end(), [&](int i, int k) {
            const Piece &p = pieces[size_t(i)], &q = pieces[size_t(k)];
            return p.mid.y != q.mid.y ? p.mid.y > q.mid.y : i < k;
        });
        std::vector<const std::vector<P3>*> above;
        for (const int n : cellPieces) {
            const Piece& p = pieces[size_t(n)];
            if (!p.in) continue;
            std::vector<std::vector<P3>> parts{p.poly}, next;
            for (const std::vector<P3>* c : above) {
                next.clear();
                for (const std::vector<P3>& q : parts) without(q, *c, next);
                parts.swap(next);
            }
            above.push_back(&p.poly);
            if (p.prop >= 0 && std::find(g.props.begin(), g.props.end(), p.prop) == g.props.end()) g.props.push_back(p.prop);
            const float dx = p.mid.x - x, dz = p.mid.z - z;
            for (const std::vector<P3>& q : parts) {
                if (areaOf(q) < 1e-3f) continue;
                for (size_t k = 1; k + 1 < q.size(); ++k)
                    for (const P3& c : {q[0], q[k], q[k + 1]}) g.tris.insert(g.tris.end(), {c.x, c.y, c.z});
                g.whose.insert(g.whose.end(), q.size() - 2, p.prop);
                if (dx * dx + dz * dz <= r * r)
                    for (const P3& c : q) g.lo = std::min(g.lo, c.y), g.hi = std::max(g.hi, c.y);
            }
        }
    }
    if (g.lo > g.hi) g.lo = g.hi = g.y;
    // the arcade's sort: a body the game stands under the ground it draws (wading in Chapter 1's fountain: 4 units; on a slab: 2) is
    // drawn over it, with its shadow and what else stands there: the pool lies with them at the body's height (on the ground it would
    // cover the body), in the ground's outline
    if (w->overFloor && g.y > y + kPoolFlat) {
        const float d = g.y - y;
        auto down = [&](float v) { return std::max(v - d, std::min(v, y)); };
        for (size_t t = 1; t < g.tris.size(); t += 3) g.tris[t] = down(g.tris[t]);
        g.lo = down(g.lo), g.hi = down(g.hi), g.y = y;
    }
    int in = 0, all = 0;
    for (int ring = 1; ring <= 6; ++ring)
        for (int k = 0; k < 8 * ring; ++k) {
            const float a = 6.2831853f * float(k) / float(8 * ring), d = r * (float(ring) - 0.25f) / 6.0f;
            float h = 0;
            ++all;
            in += groundHeight(g, x + d * std::cos(a), z + d * std::sin(a), g.y, h) ? 1 : 0;
        }
    g.share = float(in) / float(all);
    g.flat = g.share > 0.995f && g.hi - g.lo < kPoolFlat && std::fabs(g.y - y) < kPoolFlat;
    return g;
}

} // namespace hotd::game
