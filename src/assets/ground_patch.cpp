#include "assets/ground_patch.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numeric>

namespace hotd {

namespace {

void place(const float r[9], const float t[3], const float p[3], float o[3])
{
    for (int i = 0; i < 3; ++i) o[i] = r[i * 3] * p[0] + r[i * 3 + 1] * p[1] + r[i * 3 + 2] * p[2] + t[i];
}

} // namespace

void layOnGround(const std::vector<Vertex>& base, const float rot[9], const float pos[3], const GroundPatch& ground, std::vector<Vertex>& out)
{
    struct C { float x, y, z; };
    std::vector<C> poly, next;
    for (size_t b = 0; b + 2 < base.size(); b += 3) {
        float w[3][3];
        for (int k = 0; k < 3; ++k) place(rot, pos, base[b + size_t(k)].pos, w[k]);
        const float bx0 = std::min({w[0][0], w[1][0], w[2][0]}), bx1 = std::max({w[0][0], w[1][0], w[2][0]});
        const float bz0 = std::min({w[0][2], w[1][2], w[2][2]}), bz1 = std::max({w[0][2], w[1][2], w[2][2]});
        const float ex = w[1][0] - w[0][0], ez = w[1][2] - w[0][2], fx = w[2][0] - w[0][0], fz = w[2][2] - w[0][2], den = ex * fz - ez * fx;
        if (std::fabs(den) < 1e-9f) continue;
        for (size_t t = 0; t + 8 < ground.tris.size(); t += 9) {
            const float* g = &ground.tris[t];
            if (std::max({g[0], g[3], g[6]}) <= bx0 || std::min({g[0], g[3], g[6]}) >= bx1 || std::max({g[2], g[5], g[8]}) <= bz0 || std::min({g[2], g[5], g[8]}) >= bz1) continue;
            poly = {{g[0], g[1], g[2]}, {g[3], g[4], g[5]}, {g[6], g[7], g[8]}};
            for (int k = 0; k < 3 && poly.size() >= 3; ++k) {   // (inside each edge of the model's triangle)
                const float* a = w[k];
                const float* c = w[(k + 1) % 3];
                auto side = [&](const C& p) { return ((c[0] - a[0]) * (p.z - a[2]) - (c[2] - a[2]) * (p.x - a[0])) * (den > 0 ? 1.0f : -1.0f); };
                next.clear();
                for (size_t i = 0; i < poly.size(); ++i) {
                    const C &p = poly[i], &q = poly[(i + 1) % poly.size()];
                    const float dp = side(p), dq = side(q);
                    if (dp >= 0) next.push_back(p);
                    if ((dp > 0 && dq < 0) || (dp < 0 && dq > 0)) {
                        const float u = dp / (dp - dq);
                        next.push_back({p.x + u * (q.x - p.x), p.y + u * (q.y - p.y), p.z + u * (q.z - p.z)});
                    }
                }
                poly.swap(next);
            }
            if (poly.size() < 3) continue;
            // the ground's own upward normal
            const float e1[3] = {g[3] - g[0], g[4] - g[1], g[5] - g[2]}, e2[3] = {g[6] - g[0], g[7] - g[1], g[8] - g[2]};
            float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
            const float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) * (n[1] < 0 ? -1.0f : 1.0f);
            if (std::fabs(l) < 1e-9f) continue;
            for (float& c : n) c /= l;
            auto corner = [&](const C& p) {
                const float px = p.x - w[0][0], pz = p.z - w[0][2], u = (px * fz - pz * fx) / den, v = (ex * pz - ez * px) / den;
                Vertex o = base[b];
                o.pos[0] = p.x, o.pos[1] = p.y, o.pos[2] = p.z;
                for (int k = 0; k < 3; ++k) o.normal[k] = n[k];
                for (int k = 0; k < 2; ++k) o.uv[k] = base[b].uv[k] + u * (base[b + 1].uv[k] - base[b].uv[k]) + v * (base[b + 2].uv[k] - base[b].uv[k]);
                return o;
            };
            for (size_t i = 1; i + 1 < poly.size(); ++i) out.push_back(corner(poly[0])), out.push_back(corner(poly[i])), out.push_back(corner(poly[i + 1]));
        }
    }
}

std::vector<Vertex> flatOutline(const std::vector<Vertex>& base)
{
    if (base.size() <= 6) return base;
    float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f}, area = 0;
    size_t best = 0;
    float bestDen = 0;
    for (size_t i = 0; i + 2 < base.size(); i += 3) {
        const float *a = base[i].pos, *b = base[i + 1].pos, *d = base[i + 2].pos;
        const float den = (b[0] - a[0]) * (d[2] - a[2]) - (b[2] - a[2]) * (d[0] - a[0]);
        area += 0.5f * std::fabs(den);
        if (std::fabs(den) > std::fabs(bestDen)) best = i, bestDen = den;
        for (const float* p : {a, b, d}) lo[0] = std::min(lo[0], p[0]), hi[0] = std::max(hi[0], p[0]), lo[1] = std::min(lo[1], p[2]), hi[1] = std::max(hi[1], p[2]);
    }
    const float box = (hi[0] - lo[0]) * (hi[1] - lo[1]);
    if (std::fabs(bestDen) < 1e-6f || std::fabs(area - box) > 1e-3f * box) return base;
    const Vertex &o = base[best], &u = base[best + 1], &v = base[best + 2];
    auto at = [&](float x, float z, float uv[2]) {
        const float ex = u.pos[0] - o.pos[0], ez = u.pos[2] - o.pos[2], fx = v.pos[0] - o.pos[0], fz = v.pos[2] - o.pos[2], px = x - o.pos[0], pz = z - o.pos[2];
        const float s = (px * fz - pz * fx) / bestDen, t = (ex * pz - ez * px) / bestDen;
        for (int k = 0; k < 2; ++k) uv[k] = o.uv[k] + s * (u.uv[k] - o.uv[k]) + t * (v.uv[k] - o.uv[k]);
    };
    const float texel = 0.05f / float(std::max<int>(1, std::max(o.rect[2], o.rect[3])) == 1 ? 64 : 1);   // (a pack's picture: 0 .. 1; the game's: texels)
    for (const Vertex& p : base) {
        float uv[2];
        at(p.pos[0], p.pos[2], uv);
        if (std::fabs(uv[0] - p.uv[0]) > texel || std::fabs(uv[1] - p.uv[1]) > texel || std::fabs(p.pos[1] - o.pos[1]) > 1e-3f || p.flags != o.flags || p.layer != o.layer ||
            p.palette != o.palette || p.lodCoef != o.lodCoef || !std::equal(p.rect, p.rect + 4, o.rect) || !std::equal(p.color, p.color + 4, o.color))
            return base;
    }
    std::vector<Vertex> out(6, o);
    const int side[6][2] = {{0, 0}, {1, 1}, {1, 0}, {0, 0}, {0, 1}, {1, 1}};
    for (int k = 0; k < 6; ++k) {
        Vertex& p = out[size_t(k)];
        p.pos[0] = side[k][0] ? hi[0] : lo[0], p.pos[2] = side[k][1] ? hi[1] : lo[1];
        at(p.pos[0], p.pos[2], p.uv);
    }
    return out;
}

Pieces joinedPieces(const std::vector<Vertex>& base)
{
    const size_t n = base.size() / 3;
    std::vector<int> up(n);
    std::iota(up.begin(), up.end(), 0);
    auto root = [&](int i) {
        while (up[size_t(i)] != i) i = up[size_t(i)] = up[size_t(up[size_t(i)])];
        return i;
    };
    std::map<std::array<int, 3>, int> at;
    for (size_t t = 0; t < n; ++t)
        for (int k = 0; k < 3; ++k) {
            const float* p = base[t * 3 + size_t(k)].pos;
            const std::array<int, 3> key{int(std::lround(p[0] * 500)), int(std::lround(p[1] * 500)), int(std::lround(p[2] * 500))};
            const auto [it, fresh] = at.try_emplace(key, int(t));
            if (!fresh) up[size_t(root(int(t)))] = root(it->second);
        }
    Pieces out;
    out.of.resize(n);
    std::map<int, int> number;
    std::vector<std::array<float, 4>> box;
    for (size_t t = 0; t < n; ++t) {
        const auto [it, fresh] = number.try_emplace(root(int(t)), int(box.size()));
        if (fresh) box.push_back({1e30f, -1e30f, 1e30f, -1e30f});
        std::array<float, 4>& b = box[size_t(out.of[t] = it->second)];
        for (int k = 0; k < 3; ++k) {
            const float* p = base[t * 3 + size_t(k)].pos;
            b[0] = std::min(b[0], p[0]), b[1] = std::max(b[1], p[0]), b[2] = std::min(b[2], p[2]), b[3] = std::max(b[3], p[2]);
        }
    }
    for (const auto& b : box) out.mid.push_back(0.5f * (b[0] + b[1])), out.mid.push_back(0.5f * (b[2] + b[3]));
    return out;
}

void standOnGround(const std::vector<Vertex>& base, const Pieces& pieces, const float rot[9], const float pos[3], const GroundPatch& ground, std::vector<Vertex>& out)
{
    thread_local std::vector<float> lift;
    constexpr float kNone = 1e30f;
    lift.resize(pieces.mid.size() / 2);
    for (size_t i = 0; i < lift.size(); ++i) {
        const float m[3] = {pieces.mid[i * 2], 0, pieces.mid[i * 2 + 1]};
        float w[3], y = 0;
        place(rot, pos, m, w);
        lift[i] = groundHeight(ground, w[0], w[2], ground.y, y) ? y - pos[1] : kNone;
    }
    const float l = std::sqrt(rot[0] * rot[0] + rot[3] * rot[3] + rot[6] * rot[6]), un = l > 0 ? 1.0f / l : 0.0f;   // (one size all round)
    const float zero[3] = {0, 0, 0};
    for (size_t t = 0; t < pieces.of.size() && t * 3 + 2 < base.size(); ++t) {
        const float up = lift[size_t(pieces.of[t])];
        if (up == kNone) continue;
        for (int k = 0; k < 3; ++k) {
            const Vertex& s = base[t * 3 + size_t(k)];
            out.push_back(s);
            Vertex& o = out.back();
            place(rot, pos, s.pos, o.pos);
            o.pos[1] += up;
            place(rot, zero, s.normal, o.normal);
            for (float& n : o.normal) n *= un;
        }
    }
}

bool groundHeight(const GroundPatch& g, float x, float z, float nearY, float& y)
{
    bool found = false;
    for (size_t i = 0; i + 8 < g.tris.size(); i += 9) {
        const float* t = &g.tris[i];
        if ((t[0] < x - 0.01f && t[3] < x - 0.01f && t[6] < x - 0.01f) || (t[0] > x + 0.01f && t[3] > x + 0.01f && t[6] > x + 0.01f)) continue;
        const float bx = t[3] - t[0], bz = t[5] - t[2], cx = t[6] - t[0], cz = t[8] - t[2], den = bx * cz - bz * cx;
        if (std::fabs(den) < 1e-6f) continue;
        const float px = x - t[0], pz = z - t[2], v = (px * cz - pz * cx) / den, w = (bx * pz - bz * px) / den;
        if (v < -0.002f || w < -0.002f || v + w > 1.002f) continue;
        const float h = t[1] + v * (t[4] - t[1]) + w * (t[7] - t[1]);
        if (!found || std::fabs(h - nearY) < std::fabs(y - nearY)) y = h, found = true;
    }
    return found;
}

} // namespace hotd
