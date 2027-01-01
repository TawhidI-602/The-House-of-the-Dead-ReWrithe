// HOTD2 add-on: the Magician's eye scar (scar_mark.h). Our own code.
#include "addon/hotd2/scar_mark.h"

#include <algorithm>
#include <cstring>
#include <set>

namespace hotd::hotd2 {

bool magicianScar(const Image& atlas, const std::vector<float>& pos, const std::vector<float>& nrm,
                  const std::vector<float>& uv, PartOverlay& out)
{
    constexpr int kX0 = 98, kY0 = 30, kX1 = 118, kY1 = 94;   // the scar's slit on the face picture
    const int w = atlas.w, h = atlas.h;
    if (w < kX1 + 3 || h < kY1 + 3 || pos.size() < 9) return false;
    std::vector<std::array<int, 2>> scar;
    for (int y = kY0; y < kY1; ++y)
        for (int x = kX0; x < kX1; ++x) {
            const uint8_t* p = &atlas.rgba[4 * size_t(y * w + x)];
            if (p[3] >= 128 && p[0] >= 16 && double(p[0] - std::max(p[1], p[2])) / p[0] > 0.62) scar.push_back({x, y});
        }
    if (scar.empty()) return false;
    out.name = "hotd2_boss5_scar";
    out.extras = "{\"blood\":\"mark\"}";
    out.picture = Image{w, h, std::vector<uint8_t>(size_t(w) * size_t(h) * 4, 0)};
    // (transparent texels take the nearest scar color: filtering must not darken the edge)
    for (int y = kY0 - 3; y < kY1 + 3; ++y)
        for (int x = kX0 - 3; x < kX1 + 3; ++x) {
            int best = 1 << 30;
            std::array<int, 2> q{};
            bool own = false;
            for (const auto& s : scar) {
                const int d = (s[0] - x) * (s[0] - x) + (s[1] - y) * (s[1] - y);
                if (d < best) best = d, q = s;
                own = own || d == 0;
            }
            uint8_t* to = &out.picture.rgba[4 * size_t(y * w + x)];
            std::memcpy(to, &atlas.rgba[4 * size_t(q[1] * w + q[0])], 3);
            to[3] = own ? 255 : 0;
        }
    float size = 0;
    for (size_t a = 0; a < 3; ++a) {
        float lo = pos[a], hi = pos[a];
        for (size_t i = a; i < pos.size(); i += 3) lo = std::min(lo, pos[i]), hi = std::max(hi, pos[i]);
        size = std::max(size, hi - lo);
    }
    for (size_t t = 0; t * 9 < pos.size(); ++t) {
        double c[3][2];
        for (int k = 0; k < 3; ++k) c[k][0] = double(uv[6 * t + 2 * size_t(k)]) * w, c[k][1] = double(uv[6 * t + 2 * size_t(k) + 1]) * h;
        const auto inside = [&](double x, double y) {
            int low = 0, high = 0;
            for (int i = 0; i < 3; ++i) {
                const int j = (i + 1) % 3;
                const double s = (c[j][0] - c[i][0]) * (y - c[i][1]) - (c[j][1] - c[i][1]) * (x - c[i][0]);
                low += s >= -1e-6, high += s <= 1e-6;
            }
            return low == 3 || high == 3;
        };
        bool hit = false;
        for (const auto& s : scar)
            for (const double fx : {0.1, 0.5, 0.9})
                for (const double fy : {0.1, 0.5, 0.9}) hit = hit || inside(s[0] + fx, s[1] + fy);
        if (!hit) continue;
        for (size_t k = 0; k < 3; ++k) {
            const size_t v = 3 * t + k;
            for (size_t a = 0; a < 3; ++a) out.pos.push_back(float(double(pos[3 * v + a]) + double(nrm[3 * v + a]) * size * 0.002));
            out.nrm.insert(out.nrm.end(), {nrm[3 * v], nrm[3 * v + 1], nrm[3 * v + 2]});
            out.uv.insert(out.uv.end(), {uv[2 * v], uv[2 * v + 1]});
        }
    }
    return !out.pos.empty();
}

void markRecapScar(CharacterModel& model)
{
    for (CharMaterial& m : model.materials) {
        if (m.image < 0 || size_t(m.image) >= model.images.size() ||
            model.images[size_t(m.image)].name.rfind("boss4_hod1_8_", 0) != 0)
            continue;
        const size_t end = m.extras.find('}');   // the extras object's own end (it holds no object)
        if (end != std::string::npos) m.extras.insert(end, ",\"blood\":\"mark\"");
    }
}

} // namespace hotd::hotd2
