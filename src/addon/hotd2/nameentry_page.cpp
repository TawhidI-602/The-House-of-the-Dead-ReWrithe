// HOTD2 add-on: the name entry's page (nameentry_page.h). HOTD2 draws it with a camera looking down -z on a 640 x 480
// screen (focal length 240 / tan 0.35866): etc_2.bin model 0 (the desk) at (-1.34, -0.47, -19.7), turned Y 0x612, X
// 0x2E1A, Z 0x280 (65536 = a turn); nment.bin model 121 (a sheet) at (-0.01, 0, -6), size 0.35, turned half round (the left
// page), and at (+0.01, 0, -6) (the right one). Drawn unlit. The prototype's nameentrybg.py.
#include "addon/hotd2/nameentry_page.h"

#include "addon/hotd2/around.h"
#include "addon/hotd2/image_resize.h"

#include <algorithm>
#include <cmath>

namespace hotd::hotd2 {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kSuper = 3, kW = 640 * kSuper, kH = 480 * kSuper;

using V3 = std::array<double, 3>;
using M3 = std::array<V3, 3>;

V3 mul(const M3& m, const V3& v)
{
    V3 r;
    for (size_t i = 0; i < 3; ++i) r[i] = m[i][0] * v[0] + m[i][1] * v[1] + m[i][2] * v[2];
    return r;
}
M3 mul(const M3& a, const M3& b)
{
    M3 r;
    for (size_t i = 0; i < 3; ++i)
        for (size_t j = 0; j < 3; ++j) r[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
    return r;
}
M3 rot(int axis, int turns16)
{
    const double a = turns16 * (2 * kPi) / 65536, c = std::cos(a), s = std::sin(a);
    if (axis == 0) return {{{1, 0, 0}, {0, c, -s}, {0, s, c}}};
    if (axis == 1) return {{{c, 0, s}, {0, 1, 0}, {-s, 0, c}}};
    return {{{c, -s, 0}, {s, c, 0}, {0, 0, 1}}};
}

struct Corner {
    V3 p;
    double u, v;
};
using Tri = std::array<Corner, 3>;

struct Canvas {
    std::vector<float> rgb = std::vector<float>(size_t(kW) * kH * 3, 0.f), depth = std::vector<float>(size_t(kW) * kH, 0.f);

    void draw(const Tri& t, const Image* tex, const V3& tint, std::array<bool, 2> flip)
    {
        const double focal = 240.0 / std::tan(0.35866388296751145) * kSuper;
        double x[3], y[3], iz[3];
        for (size_t i = 0; i < 3; ++i) {
            iz[i] = -1.0 / t[i].p[2];
            x[i] = kW / 2 + focal * t[i].p[0] * iz[i];
            y[i] = kH / 2 - focal * t[i].p[1] * iz[i];
        }
        const double xmin = std::min({x[0], x[1], x[2]}), xmax = std::max({x[0], x[1], x[2]}), ymin = std::min({y[0], y[1], y[2]}),
                     ymax = std::max({y[0], y[1], y[2]});
        if (!(xmin < kW && xmax > 0 && ymin < kH && ymax > 0)) return;
        const int x0 = std::max(int(std::max(xmin, -1.0)), 0), x1 = int(std::ceil(std::min(xmax, double(kW)))),
                  y0 = std::max(int(std::max(ymin, -1.0)), 0), y1 = int(std::ceil(std::min(ymax, double(kH))));
        const double d = (y[1] - y[2]) * (x[0] - x[2]) + (x[2] - x[1]) * (y[0] - y[2]);
        if (std::fabs(d) < 1e-9) return;
        for (int py = y0; py < y1; ++py)
            for (int px = x0; px < x1; ++px) {
                const double gx = px + 0.5, gy = py + 0.5;
                double l[3];
                l[0] = ((y[1] - y[2]) * (gx - x[2]) + (x[2] - x[1]) * (gy - y[2])) / d;
                l[1] = ((y[2] - y[0]) * (gx - x[2]) + (x[0] - x[2]) * (gy - y[2])) / d;
                l[2] = 1 - l[0] - l[1];
                const double near = l[0] * iz[0] + l[1] * iz[1] + l[2] * iz[2];
                const size_t at = size_t(py) * kW + size_t(px);
                if (std::min({l[0], l[1], l[2]}) < -1e-6 || !(near > depth[at])) continue;
                float col[3];
                if (!tex) {
                    for (size_t c = 0; c < 3; ++c) col[c] = float(tint[c] * 255);
                } else {
                    double uv[2];
                    for (int k = 0; k < 2; ++k) {
                        double q = 0;
                        for (size_t i = 0; i < 3; ++i) q += l[i] * ((k ? t[i].v : t[i].u) * iz[i]);
                        q /= std::max(near, 1e-9);
                        uv[k] = flip[size_t(k)] ? std::fabs(q - 2 * std::floor(q / 2 + 0.5)) : q - std::floor(q);
                    }
                    const int tx = std::clamp(int(std::clamp(uv[0] * tex->w, -1.0, 1e6)), 0, tex->w - 1),
                              ty = std::clamp(int(std::clamp(uv[1] * tex->h, -1.0, 1e6)), 0, tex->h - 1);
                    const uint8_t* s = &tex->rgba[4 * (size_t(ty) * size_t(tex->w) + size_t(tx))];
                    if (s[3] < 128) continue;
                    for (int c = 0; c < 3; ++c) col[c] = s[c];
                }
                std::copy_n(col, 3, &rgb[3 * at]);
                depth[at] = float(near);
            }
    }

    // the triangle's part in front of the camera (z < -near)
    void clipped(const Tri& t, const Image* tex, const V3& tint, std::array<bool, 2> flip)
    {
        constexpr double kNear = 0.3;
        std::vector<Corner> pts;
        for (size_t i = 0; i < 3; ++i) {
            const Corner &a = t[i], &b = t[(i + 1) % 3];
            const bool ia = a.p[2] < -kNear, ib = b.p[2] < -kNear;
            if (ia) pts.push_back(a);
            if (ia != ib) {
                const double f = (-kNear - a.p[2]) / (b.p[2] - a.p[2]);
                Corner c;
                for (size_t k = 0; k < 3; ++k) c.p[k] = a.p[k] + (b.p[k] - a.p[k]) * f;
                c.u = a.u + (b.u - a.u) * f, c.v = a.v + (b.v - a.v) * f;
                pts.push_back(c);
            }
        }
        for (size_t k = 1; k + 1 < pts.size(); ++k) draw({pts[0], pts[k], pts[k + 1]}, tex, tint, flip);
    }
};

struct Place {
    V3 at;
    M3 m;
};

} // namespace

bool nameEntryPage(CartFiles& files, int w, int h, Image& out, std::string& err)
{
    const M3 desk = mul(mul(rot(1, 0x612), rot(0, 0x2E1A)), rot(2, 0x280));
    M3 turnedPage = rot(1, 0x8000), flat = rot(1, 0);
    for (size_t i = 0; i < 3; ++i)
        for (size_t j = 0; j < 3; ++j) turnedPage[i][j] *= 0.35, flat[i][j] *= 0.35;
    const struct {
        const char* file;
        int index;
        std::vector<Place> places;
    } kModels[] = {{"etc_2.bin", 0, {{{-1.34, -0.47, -19.7}, desk}}},
                   {"nment.bin", 121, {{{-0.01, 0.0, -6.0}, turnedPage}, {{0.01, 0.0, -6.0}, flat}}}};
    Canvas canvas;
    for (size_t which = 0; which < 2; ++which) {
        const auto& src = kModels[which];
        const std::optional<Model> m = cartModel(files, src.file, src.index);
        if (!m) {
            err = std::string("the name entry's page: ") + src.file + " cannot be read";
            return false;
        }
        // (the sheets lie over the desk whatever their depth: drawn after it)
        if (which == 1) std::fill(canvas.depth.begin(), canvas.depth.end(), 0.f);
        for (const Chunk& c : m->chunks) {
            const V3 tint{c.diffuse[0], c.diffuse[1], c.diffuse[2]};
            std::optional<Image> img;
            if (c.texture >= 0) {
                img = files.texture(src.file, int(c.texture));
                if (!img) {
                    err = std::string("the name entry's page: a picture of ") + src.file + " cannot be read";
                    return false;
                }
                applyRenderAlpha(*img, tint, blendMode(c));
            }
            const std::array<bool, 2> flip = flipUv(c);
            for (const Strip& strip : c.strips)
                for (const auto& tri : stripTriangles(strip)) {
                    V3 n{0, 0, 0};
                    for (const Vertex* v : tri)
                        for (size_t i = 0; i < 3; ++i) n[i] += v->v[3 + i];
                    for (const Place& place : src.places) {
                        Tri t;
                        for (size_t k = 0; k < 3; ++k) {
                            const Vertex* v = tri[k];
                            t[k].p = mul(place.m, V3{v->v[0], v->v[1], v->v[2]});
                            for (size_t i = 0; i < 3; ++i) t[k].p[i] += place.at[i];
                            t[k].u = v->v[6], t[k].v = 1.0 - v->v[7];
                        }
                        if (which == 0 && (strip.ctrl & 3)) {   // (one-sided, seen from behind: the ceiling)
                            const V3 mn = mul(place.m, n);
                            double dot = 0;
                            for (size_t i = 0; i < 3; ++i) dot += mn[i] * -((t[0].p[i] + t[1].p[i] + t[2].p[i]) / 3);
                            if (dot <= 0) continue;
                        }
                        canvas.clipped(t, img ? &*img : nullptr, tint, flip);
                    }
                }
        }
    }
    Image big{kW, kH, std::vector<uint8_t>(size_t(kW) * kH * 4, 255)};
    for (size_t i = 0; i < size_t(kW) * kH; ++i)
        for (size_t c = 0; c < 3; ++c) big.rgba[4 * i + c] = uint8_t(std::clamp(canvas.rgb[3 * i + c], 0.f, 255.f));
    out = resizeLanczos(big, w, h);
    return true;
}

} // namespace hotd::hotd2
