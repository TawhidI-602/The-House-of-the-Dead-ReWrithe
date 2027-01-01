// HOTD2 add-on: effect GLBs (fx_glb.h). Our own code.
#include "addon/hotd2/fx_glb.h"

#include "addon/hotd2/glb.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/part_tris.h"
#include "addon/hotd2/png_pack.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

namespace hotd::hotd2 {

bool writeFxGlb(const std::filesystem::path& path, CartFiles& files, const std::string& pol, const Model& model,
                int turn, const std::array<float, 3>& light, double alpha, const std::string& name, std::string& err)
{
    using Key = std::tuple<int, double, bool, bool, bool>;   // picture, material alpha, ignore alpha, flips
    std::map<Key, std::vector<PartTri>> groups;
    for (const PartTri& t : partTriangles(model)) {
        const BlendMode mode = blendMode(*t.chunk);
        const std::array<bool, 2> flip = flipUv(*t.chunk);
        groups[{int(t.chunk->texture), mode.alpha, mode.ignoreTexAlpha, flip[0], flip[1]}].push_back(t);
    }
    const double a = turn * 3.14159265358979323846 / 180.0, cs = std::cos(a), sn = std::sin(a);
    Glb g;
    g.add("samplers", "\"magFilter\":9729,\"minFilter\":9729,\"wrapS\":33071,\"wrapT\":33071");
    std::string prims;
    for (const auto& [key, tris] : groups) {
        const auto& [texture, material, ignore, fu, fv] = key;
        const std::optional<Image> img = files.texture(pol, texture);
        if (!img) {
            err = pol + ": a picture of an effect cannot be read";
            return false;
        }
        const std::array<bool, 2> flip{fu, fv};
        std::vector<float> uv;
        std::vector<float> pos, nrm;
        for (const PartTri& t : tris) {
            double in[6];
            for (int k = 0; k < 3; ++k) in[2 * k] = t.t[k][0], in[2 * k + 1] = t.t[k][1];
            float out[6];
            cellUv(in, flip, out);
            for (const int k : {0, 2, 1}) {
                const double x = t.p[k][0], y = t.p[k][1], z = -t.p[k][2];
                pos.insert(pos.end(), {float(cs * x + sn * z), float(y), float(-sn * x + cs * z)});
                nrm.insert(nrm.end(), {0.f, 1.f, 0.f});
                uv.insert(uv.end(), {out[2 * k], out[2 * k + 1]});
            }
        }
        Image lit{img->w, img->h, std::vector<uint8_t>(img->rgba.size(), 255)};
        for (size_t i = 0; i + 3 < img->rgba.size(); i += 4) {
            const float k = float((ignore ? 1.0 : img->rgba[i + 3] / 255.0) * material * alpha);
            for (size_t c = 0; c < 3; ++c)
                lit.rgba[i + c] = uint8_t(std::nearbyint(std::min(std::max(float(img->rgba[i + c]) * k * light[c], 0.f), 255.f)));
        }
        float mu = -1e30f, mv = -1e30f;
        for (size_t i = 0; i + 1 < uv.size(); i += 2) mu = std::max(mu, uv[i]), mv = std::max(mv, uv[i + 1]);
        const int tu = std::max(int(std::ceil(mu - 1e-6f)), 1), tv = std::max(int(std::ceil(mv - 1e-6f)), 1);
        if (tu > 16 || tv > 16) {
            err = pol + ": an effect's picture repeats too often";
            return false;
        }
        Image tiled{lit.w * tu, lit.h * tv, std::vector<uint8_t>(size_t(lit.w * tu) * size_t(lit.h * tv) * 4)};
        for (int y = 0; y < tiled.h; ++y)
            for (int x = 0; x < tiled.w; ++x) {
                int sx = x % lit.w, sy = y % lit.h;
                if (fu && (x / lit.w) % 2) sx = lit.w - 1 - sx;
                if (fv && (y / lit.h) % 2) sy = lit.h - 1 - sy;
                std::copy_n(&lit.rgba[4 * size_t(sy * lit.w + sx)], 4, &tiled.rgba[4 * size_t(y * tiled.w + x)]);
            }
        for (size_t i = 0; i < uv.size(); ++i) uv[i] /= float(i % 2 ? tv : tu);
        const std::string label = "fx_" + std::to_string(texture) + "_" + std::to_string(int(std::nearbyint(material * 100)));
        const int im = g.image(encodePng(tiled.w, tiled.h, tiled.rgba), label);
        const int tex = g.add("textures", "\"sampler\":0,\"source\":" + std::to_string(im));
        const int mat = g.add("materials", "\"name\":" + Glb::str(label) +
                              ",\"doubleSided\":true,\"alphaMode\":\"BLEND\",\"extras\":{\"hotd2_blend\":\"add\",\"hotd2_alpha\":1.0},"
                              "\"pbrMetallicRoughness\":{\"metallicFactor\":0.0,\"roughnessFactor\":1.0,\"baseColorTexture\":{\"index\":" +
                              std::to_string(tex) + "}}");
        const size_t n = pos.size() / 3;
        const int p = g.floats(pos.data(), n, 3, Glb::kArrayBuffer, true);
        const int no = g.floats(nrm.data(), n, 3, Glb::kArrayBuffer);
        const int t = g.floats(uv.data(), n, 2, Glb::kArrayBuffer);
        prims += std::string(prims.empty() ? "" : ",") + "{\"attributes\":{\"POSITION\":" + std::to_string(p) + ",\"NORMAL\":" +
                 std::to_string(no) + ",\"TEXCOORD_0\":" + std::to_string(t) + "},\"material\":" + std::to_string(mat) + "}";
    }
    const int mesh = g.add("meshes", "\"name\":" + Glb::str(name) + ",\"primitives\":[" + prims + "]");
    g.scene = {g.add("nodes", "\"name\":" + Glb::str(name) + ",\"mesh\":" + std::to_string(mesh))};
    return g.write(utf8Path(path), err);
}

} // namespace hotd::hotd2
