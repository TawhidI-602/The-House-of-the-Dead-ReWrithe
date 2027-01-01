// HOTD2 add-on: the Gallery's items (items.h). Which model is which was found by eye in the cartridge's model files (the
// arcade has no others). The prototype's itempack.py.
#include "addon/hotd2/items.h"

#include "addon/hotd2/glb.h"
#include "addon/hotd2/png_pack.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <tuple>

namespace hotd::hotd2 {

namespace {

struct Item {
    const char* file;
    const char* name;
    const char* pol;
    int index;
    const char* text;
    double tip;   // degrees tipped up toward the viewer (the coin lies flat in its file)
};
constexpr Item kItems[] = {
    {"life", "Life item", "common.bin", 477, "The LIFE box: shooting it gives a life.", 0},
    {"coin", "Gold coin", "common.bin", 475, "A bonus item.", 80},
    {"gem", "Gem", "common.bin", 474, "A bonus item.", 0},
    {"diamond", "Diamond", "item_dia.bin", 21, "A bonus item: the large cut diamond.", 0},
    {"mushroom", "Mushrooms", "common.bin", 476, "A bonus item.", 0},
    {"meat", "Meat", "common.bin", 478, "A bonus item.", 0},
    {"phone", "Cell Phone", "common.bin", 481, "A folding phone.", 0},
    {"key", "Key", "etc_1.bin", 22, "An old iron key.", 0},
    {"barrel", "Barrel", "komono_2.bin", 40, "A breakable barrel.", 0},
};

using V3 = std::array<double, 3>;
// a material: picture, color, blend (kind by its name's order, alpha, ignore)
using Key = std::tuple<int, V3, std::string, double, bool>;
struct Triangle {
    Key key;
    V3 p[3], n[3];
    double uv[3][2];
};

V3 face(const V3 p[3])
{
    const V3 u{p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2]}, v{p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2]};
    return {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
}

std::vector<Triangle> triangles(const Model& m, double tip)
{
    const double a = tip * 3.14159265358979323846 / 180.0, c = std::cos(a), s = std::sin(a);
    // HOTD2's space is the mirror image of the game's (the LIFE box would read backwards): x turned over, then the tip,
    // and the winding with it
    auto turn = [&](const V3& v) { return V3{-v[0], c * v[1] - s * v[2], s * v[1] + c * v[2]}; };
    std::vector<Triangle> out;
    for (const Chunk& chunk : m.chunks) {
        const BlendMode mode = blendMode(chunk);
        V3 tint;
        for (int i = 0; i < 3; ++i)
            tint[size_t(i)] = std::round(std::clamp(double(chunk.diffuse[size_t(i)]), 0.0, 1.0) * 1000.0) / 1000.0;
        const Key key{chunk.texture >= 0 && chunk.texture < 0x10000 ? int(chunk.texture) : -1, tint, blendName(mode.kind), mode.alpha,
                      mode.ignoreTexAlpha};
        for (const Strip& strip : chunk.strips)
            for (const auto& tri : stripTriangles(strip)) {
                V3 p[3], n[3], sum{0, 0, 0};
                double uv[3][2];
                for (int k = 0; k < 3; ++k) {
                    for (int i = 0; i < 3; ++i) p[k][size_t(i)] = tri[size_t(k)]->v[i], n[k][size_t(i)] = tri[size_t(k)]->v[3 + i];
                    for (int i = 0; i < 3; ++i) sum[size_t(i)] += n[k][size_t(i)];
                    uv[k][0] = tri[size_t(k)]->v[6], uv[k][1] = 1.0 - double(tri[size_t(k)]->v[7]);
                    for (double& x : uv[k])
                        if (!std::isfinite(x)) x = 0;
                }
                const V3 g = face(p);
                if (std::sqrt(g[0] * g[0] + g[1] * g[1] + g[2] * g[2]) < 1e-12) continue;
                // wound as the stored normals say (then once more for the mirroring)
                const bool back = g[0] * sum[0] + g[1] * sum[1] + g[2] * sum[2] < 0;
                Triangle t;
                t.key = key;
                for (int k = 0; k < 3; ++k) {
                    const int from = back ? k : 2 - k;
                    const double l = std::max(std::sqrt(n[from][0] * n[from][0] + n[from][1] * n[from][1] + n[from][2] * n[from][2]), 1e-9);
                    t.p[k] = turn(p[from]);
                    t.n[k] = turn({n[from][0] / l, n[from][1] / l, n[from][2] / l});
                    t.uv[k][0] = uv[from][0], t.uv[k][1] = uv[from][1];
                }
                out.push_back(t);
            }
    }
    return out;
}

bool write(CartFiles& files, const Item& item, const std::vector<Triangle>& tris, const std::filesystem::path& path, std::string& err)
{
    V3 lo = tris[0].p[0], hi = lo;
    std::set<Key> keys;
    for (const Triangle& t : tris) {
        keys.insert(t.key);
        for (const V3& p : t.p)
            for (size_t i = 0; i < 3; ++i) lo[i] = std::min(lo[i], p[i]), hi[i] = std::max(hi[i], p[i]);
    }
    const std::string pol = item.pol;
    Glb g;
    std::vector<std::string> prims;
    bool sampler = false;
    for (const Key& key : keys) {
        const auto& [texture, tint, kind, alpha, ignore] = key;
        std::string pbr = "\"metallicFactor\":0,\"roughnessFactor\":1", mat = ",\"doubleSided\":true";
        std::optional<Image> img;
        if (texture >= 0) img = files.texture(pol, texture);
        if (img) {
            BlendMode mode;
            mode.kind = kind == "add" ? BlendMode::Add : kind == "blend" ? BlendMode::Blend : BlendMode::Opaque;
            mode.alpha = alpha, mode.ignoreTexAlpha = ignore;
            applyRenderAlpha(*img, tint, mode);
            if (!sampler) g.add("samplers", "\"magFilter\":9729,\"minFilter\":9729");
            sampler = true;
            const int im = g.image(encodePng(img->w, img->h, img->rgba), pol.substr(0, pol.size() - 4) + "_" + std::to_string(texture));
            pbr += ",\"baseColorTexture\":{\"index\":" + std::to_string(g.add("textures", "\"sampler\":0,\"source\":" + std::to_string(im))) + "}";
            bool through = false;
            for (size_t i = 3; i < img->rgba.size(); i += 4) through = through || img->rgba[i] < 255;
            if (kind != "opaque" && through) mat += ",\"alphaMode\":\"BLEND\"";
        } else {
            const double f[4] = {tint[0], tint[1], tint[2], 1.0};
            pbr += ",\"baseColorFactor\":" + Glb::nums(f, 4);
        }
        std::vector<float> pos, nrm, uv;
        for (const Triangle& t : tris) {
            if (t.key != key) continue;
            for (int k = 0; k < 3; ++k) {
                for (size_t i = 0; i < 3; ++i)
                    pos.push_back(float(t.p[k][i] - (lo[i] + hi[i]) / 2)), nrm.push_back(float(t.n[k][i]));
                uv.push_back(float(t.uv[k][0])), uv.push_back(float(t.uv[k][1]));
            }
        }
        const size_t n = pos.size() / 3;
        const int ap = g.floats(pos.data(), n, 3, Glb::kArrayBuffer, true), an = g.floats(nrm.data(), n, 3, Glb::kArrayBuffer),
                  at = g.floats(uv.data(), n, 2, Glb::kArrayBuffer);
        const int m = g.add("materials", "\"pbrMetallicRoughness\":{" + pbr + "}" + mat);
        prims.push_back("{\"attributes\":{\"POSITION\":" + std::to_string(ap) + ",\"NORMAL\":" + std::to_string(an) +
                        ",\"TEXCOORD_0\":" + std::to_string(at) + "},\"material\":" + std::to_string(m) + "}");
    }
    std::string list;
    for (const std::string& p : prims) list += (list.empty() ? "" : ",") + p;
    const int mesh = g.add("meshes", "\"name\":\"item\",\"primitives\":[" + list + "]");
    g.scene = {g.add("nodes", "\"name\":\"item\",\"mesh\":" + std::to_string(mesh))};
    const std::u8string u = path.u8string();
    return g.write(std::string(u.begin(), u.end()), err);
}

} // namespace

bool writeItems(CartFiles& files, const std::filesystem::path& dir, std::string& ini, std::string& err)
{
    for (const Item& item : kItems) {
        const CartFiles::Pol* pol = files.pol(item.pol);
        std::optional<Model> m;
        if (pol && size_t(item.index) < pol->entries.size()) {
            const PolEntry& e = pol->entries[size_t(item.index)];
            m = parseModel(pol->data, e.root, e.end);
        }
        const std::vector<Triangle> tris = m ? triangles(*m, item.tip) : std::vector<Triangle>{};
        if (tris.empty()) {
            err = std::string("the item \"") + item.name + "\" could not be read from the cartridge";
            return false;
        }
        if (!write(files, item, tris, dir / (std::string(item.file) + ".glb"), err)) return false;
        ini += "\r\n[item]\r\n; HOTD2 " + std::string(item.pol) + " model " + std::to_string(item.index) + "\r\nname = " + item.name +
               "\r\nfile = items/" + item.file + ".glb\r\ntext = " + item.text + "\r\n";
    }
    return true;
}

} // namespace hotd::hotd2
