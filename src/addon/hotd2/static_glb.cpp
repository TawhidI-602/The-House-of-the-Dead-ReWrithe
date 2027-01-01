// HOTD2 add-on: a still part (static_glb.h).
#include "addon/hotd2/static_glb.h"

#include "addon/hotd2/glb.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/png_pack.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace hotd::hotd2 {

namespace {

struct Group {
    int texture = -1;
    std::array<double, 3> tint{1, 1, 1};
    bool doubleSided = false;
    std::vector<float> pos, nrm, uv;
};

double length(const std::array<double, 3>& v) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

} // namespace

bool writeStaticGlb(const std::filesystem::path& path, const Model& model, const std::function<std::optional<Image>(int)>& texture,
                    const std::string& stem, const std::string& name, std::string& err, const StaticPatch& patch)
{
    std::vector<Group> groups;
    for (const Chunk& c : model.chunks) {
        std::array<double, 3> tint;
        for (size_t i = 0; i < 3; ++i) tint[i] = std::nearbyint(std::clamp(double(c.diffuse[i]), 0.0, 1.0) * 1000.0) / 1000.0;
        const bool both = std::none_of(c.strips.begin(), c.strips.end(), [](const Strip& s) { return (s.ctrl & 3) >= 2; });
        const int t = int(c.texture);
        auto g = std::find_if(groups.begin(), groups.end(),
                              [&](const Group& x) { return x.texture == t && x.tint == tint && x.doubleSided == both; });
        if (g == groups.end()) {
            groups.push_back({t, tint, both, {}, {}, {}});
            g = groups.end() - 1;
        }
        for (const Strip& s : c.strips)
            for (const auto& tri : stripTriangles(s)) {
                std::array<double, 3> u, v, face, sum{0, 0, 0};
                for (size_t a = 0; a < 3; ++a) u[a] = double(tri[1]->v[a]) - tri[0]->v[a], v[a] = double(tri[2]->v[a]) - tri[0]->v[a];
                face = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
                if (length(face) < 1e-12) continue;
                for (const Vertex* p : tri)
                    for (size_t a = 0; a < 3; ++a) sum[a] += p->v[3 + a];
                int order[3] = {0, 1, 2};
                if (face[0] * sum[0] + face[1] * sum[1] + face[2] * sum[2] < 0) {   // wound as its normals face
                    order[1] = 2, order[2] = 1;
                    for (double& x : face) x = -x;
                }
                for (int k : order) {
                    const float* p = tri[size_t(k)]->v;
                    std::array<double, 3> n{p[3], p[4], p[5]};
                    const double l = length(n);
                    for (size_t a = 0; a < 3; ++a) {
                        g->pos.push_back(p[a]);
                        g->nrm.push_back(float(l > 1e-6 ? n[a] / l : face[a] / length(face)));
                    }
                    g->uv.push_back(p[6]), g->uv.push_back(1.0f - p[7]);
                }
            }
    }

    Glb g;
    std::string primitives;
    bool sampler = false;
    for (Group& x : groups) {
        if (x.pos.empty()) continue;
        std::string pbr = "\"metallicFactor\":0,\"roughnessFactor\":1", more = x.doubleSided ? ",\"doubleSided\":true" : "";
        std::string mat = "color";
        std::optional<Image> img = x.texture >= 0 ? texture(x.texture) : std::nullopt;
        if (img) {
            for (size_t i = 0; i < img->rgba.size(); i += 4)
                for (size_t a = 0; a < 3; ++a) img->rgba[i + a] = uint8_t(double(float(img->rgba[i + a]) * float(x.tint[a])) + 0.5);
            const bool blended = patch && patch(x.texture, &*img, x.uv);
            const int image = g.image(encodePng(img->w, img->h, img->rgba), stem + "_" + std::to_string(x.texture));
            if (!sampler) g.add("samplers", "\"magFilter\":9729,\"minFilter\":9729");
            sampler = true;
            const int t = g.add("textures", "\"sampler\":0,\"source\":" + std::to_string(image));
            pbr += ",\"baseColorTexture\":{\"index\":" + std::to_string(t) + "}";
            mat = stem + "_t" + std::to_string(x.texture);
            bool holes = false;
            for (size_t i = 3; i < img->rgba.size(); i += 4) holes = holes || img->rgba[i] < 255;
            if (blended) more += ",\"alphaMode\":\"BLEND\"";
            else if (holes) more += ",\"alphaMode\":\"MASK\",\"alphaCutoff\":0.5";
        } else {
            const double f[4] = {x.tint[0], x.tint[1], x.tint[2], 1};
            pbr += ",\"baseColorFactor\":" + Glb::nums(f, 4);
        }
        const int m = g.add("materials", "\"pbrMetallicRoughness\":{" + pbr + "},\"name\":" + Glb::str(mat) + more);
        const size_t n = x.pos.size() / 3;
        const int ap = g.floats(x.pos.data(), n, 3, Glb::kArrayBuffer, true), an = g.floats(x.nrm.data(), n, 3, Glb::kArrayBuffer),
                  at = g.floats(x.uv.data(), n, 2, Glb::kArrayBuffer);
        primitives += (primitives.empty() ? "" : ",") + std::string("{\"attributes\":{\"POSITION\":") + std::to_string(ap) +
                      ",\"NORMAL\":" + std::to_string(an) + ",\"TEXCOORD_0\":" + std::to_string(at) + "},\"material\":" +
                      std::to_string(m) + "}";
    }
    if (primitives.empty()) {
        err = name + ": the model has no triangles";
        return false;
    }
    const int mesh = g.add("meshes", "\"name\":" + Glb::str(name) + ",\"primitives\":[" + primitives + "]");
    g.scene = {g.add("nodes", "\"name\":" + Glb::str(name) + ",\"mesh\":" + std::to_string(mesh))};
    return g.write(utf8Path(path), err);
}

} // namespace hotd::hotd2
