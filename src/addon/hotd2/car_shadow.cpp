#include "addon/hotd2/car_shadow.h"

#include "addon/hotd2/glb.h"
#include "addon/hotd2/member_file.h"

#include <algorithm>
#include <cmath>

namespace hotd::hotd2 {

bool writeCarShadow(const std::filesystem::path& path, const std::vector<PartTri>& car, const M3& m, const V3& t, double height, std::string& err)
{
    constexpr int kRows = 24;
    std::vector<std::array<V3, 3>> tris;
    double z0 = 1e30, z1 = -1e30;
    for (const PartTri& tri : car) {
        std::array<V3, 3> q;
        for (size_t k = 0; k < 3; ++k) {
            q[k] = m * tri.p[k] + t;
            z0 = std::min(z0, q[k][2]), z1 = std::max(z1, q[k][2]);
        }
        tris.push_back(q);
    }
    // its left and right edge at each row from the back to the front
    double lo[kRows + 1], hi[kRows + 1];
    std::fill(lo, lo + kRows + 1, 1e30), std::fill(hi, hi + kRows + 1, -1e30);
    const double inset = (z1 - z0) * 1e-3;
    for (int r = 0; r <= kRows; ++r) {
        const double z = std::clamp(z0 + (z1 - z0) * r / kRows, z0 + inset, z1 - inset);
        for (const auto& q : tris)
            for (size_t k = 0; k < 3; ++k) {
                const V3 &a = q[k], &b = q[(k + 1) % 3];
                if ((a[2] - z) * (b[2] - z) > 0 || a[2] == b[2]) continue;
                const double x = a[0] + (b[0] - a[0]) * (z - a[2]) / (b[2] - a[2]);
                lo[r] = std::min(lo[r], x), hi[r] = std::max(hi[r], x);
            }
    }
    std::vector<float> pos, nrm;
    const auto corner = [&](double x, int r) {
        for (const double v : {x, height, z0 + (z1 - z0) * r / kRows}) pos.push_back(float(v));
        for (const float v : {0.0f, 1.0f, 0.0f}) nrm.push_back(v);
    };
    for (int r = 0; r < kRows; ++r) {
        if (lo[r] > hi[r] || lo[r + 1] > hi[r + 1]) continue;
        corner(lo[r], r), corner(lo[r + 1], r + 1), corner(hi[r], r);
        corner(hi[r], r), corner(lo[r + 1], r + 1), corner(hi[r + 1], r + 1);
    }
    if (pos.empty()) {
        err = "HOTD2's car has no outline";
        return false;
    }
    Glb g;
    const size_t n = pos.size() / 3;
    const int p = g.floats(pos.data(), n, 3, Glb::kArrayBuffer, true), q = g.floats(nrm.data(), n, 3, Glb::kArrayBuffer);
    const int black = g.add("materials", "\"name\":\"shadow\",\"doubleSided\":true,\"pbrMetallicRoughness\":{\"baseColorFactor\":[0,0,0,1],\"metallicFactor\":0,\"roughnessFactor\":1}");
    const int mesh = g.add("meshes", "\"name\":\"car_shadow\",\"primitives\":[{\"attributes\":{\"POSITION\":" + std::to_string(p) + ",\"NORMAL\":" +
                                         std::to_string(q) + "},\"material\":" + std::to_string(black) + "}]");
    g.scene.push_back(g.add("nodes", "\"name\":\"car_shadow\",\"mesh\":" + std::to_string(mesh)));
    return g.write(utf8Path(path), err);
}

} // namespace hotd::hotd2
