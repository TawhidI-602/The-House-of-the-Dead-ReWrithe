// HOTD2 add-on: a HOTD2 body as one still model (still_figure.h). Our own code.
#include "addon/hotd2/still_figure.h"

#include "addon/hotd2/glb.h"
#include "addon/hotd2/png_pack.h"

#include <algorithm>
#include <map>

namespace hotd::hotd2 {

namespace {

M3 fromQuat(const float* q)
{
    const double x = q[0], y = q[1], z = q[2], w = q[3];
    return M3{{{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)},
               {2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)},
               {2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)}}};
}

} // namespace

std::vector<Affine> clipLocals(const CharacterModel& model, const CharClip& clip, size_t frame)
{
    const size_t count = model.nodes.size();
    std::vector<Affine> local(count);
    for (size_t i = 0; i < count; ++i) local[i].t = {model.nodes[i].translation[0], model.nodes[i].translation[1], model.nodes[i].translation[2]};
    for (const ClipChannel& ch : clip.channels) {
        const size_t comps = ch.rotation ? 4 : 3;
        const size_t frames = ch.values.size() / comps;
        if (!frames || ch.node < 0 || size_t(ch.node) >= count) continue;
        const float* v = ch.values.data() + comps * std::min(frame, frames - 1);
        if (ch.rotation) local[size_t(ch.node)].m = fromQuat(v);
        else local[size_t(ch.node)].t = {v[0], v[1], v[2]};
    }
    return local;
}

std::vector<Affine> worldOf(const CharacterModel& model, const std::vector<Affine>& local)
{
    const size_t count = model.nodes.size();
    std::vector<Affine> world(count);
    std::vector<bool> done(count);
    auto go = [&](auto&& self, size_t i) -> const Affine& {
        if (done[i]) return world[i];
        const int up = model.nodes[i].parent;
        if (up >= 0) {
            const Affine& p = self(self, size_t(up));
            world[i] = {p.m * local[i].m, p.m * local[i].t + p.t};
        } else
            world[i] = local[i];
        done[i] = true;
        return world[i];
    };
    for (size_t i = 0; i < count; ++i) go(go, i);
    return world;
}

std::vector<StillPrim> skinned(const CharacterModel& model, const std::vector<Affine>& world)
{
    const size_t count = model.nodes.size();
    std::vector<StillPrim> out;
    std::vector<Affine> skin(count);   // world x the inverse bind (a move back to the joint)
    for (size_t i = 0; i < count; ++i) {
        const Affine& w = world[i];
        const V3 rest{double(float(-model.world[i][0])), double(float(-model.world[i][1])), double(float(-model.world[i][2]))};
        skin[i] = {w.m, w.m * rest + w.t};
    }

    auto add = [&](const std::vector<Triangle>& tris, int material) {
        if (tris.empty()) return;
        StillPrim prim;
        prim.material = material;
        for (const Triangle& t : tris)
            for (const int k : {0, 2, 1}) {   // (mirrored: the other winding)
                V3 q{0, 0, 0}, n{0, 0, 0};
                const V3 p{double(float(t.p[size_t(k)][0])), double(float(t.p[size_t(k)][1])), double(float(t.p[size_t(k)][2]))};
                const V3 nr{double(float(t.n[size_t(k)][0])), double(float(t.n[size_t(k)][1])), double(float(t.n[size_t(k)][2]))};
                const int joint[2] = {t.joint[k], t.joint2[k]};
                const float weight[2] = {t.weight[k], 1.f - t.weight[k]};
                for (int j = 0; j < 2; ++j) {
                    const double w = weight[j];
                    if (w <= 0 || joint[j] < 0 || size_t(joint[j]) >= count) continue;
                    const Affine& s = skin[size_t(joint[j])];
                    q = q + w * (s.m * p + s.t);
                    n = n + w * (s.m * nr);
                }
                q[0] = -q[0], n[0] = -n[0];
                prim.p.push_back(q), prim.n.push_back(n);
                prim.uv.push_back(t.uv[k][0]), prim.uv.push_back(t.uv[k][1]);
            }
        out.push_back(std::move(prim));
    };
    for (size_t m = 0; m < model.parts.size(); ++m) add(model.parts[m], int(m));
    for (size_t m = 0; m < model.belt.size(); ++m) add(model.belt[m], int(m));
    return out;
}

bool writeStill(const CharacterModel& model, const std::vector<StillPrim>& prims, const std::vector<StillPool>& pools,
                const std::string& node, const std::filesystem::path& path, std::string& err)
{
    Glb g;
    std::vector<std::string> primitives;
    std::map<int, int> materials, textures;
    bool sampler = false;
    auto attributes = [&](const std::vector<float>& pos, const std::vector<float>* nrm, const std::vector<float>& uv) {
        const size_t n = pos.size() / 3;
        std::string s = "\"POSITION\":" + std::to_string(g.floats(pos.data(), n, 3, Glb::kArrayBuffer, true));
        if (nrm) s += ",\"NORMAL\":" + std::to_string(g.floats(nrm->data(), n, 3, Glb::kArrayBuffer));
        s += ",\"TEXCOORD_0\":" + std::to_string(g.floats(uv.data(), n, 2, Glb::kArrayBuffer));
        std::vector<uint32_t> idx(n);
        for (size_t i = 0; i < n; ++i) idx[i] = uint32_t(i);
        return "{\"attributes\":{" + s + "},\"indices\":" + std::to_string(g.uints(idx.data(), n, Glb::kIndexBuffer));
    };
    for (const StillPrim& prim : prims) {
        auto mat = materials.find(prim.material);
        if (mat == materials.end()) {
            const CharMaterial& m = model.materials[size_t(prim.material)];
            std::string pbr = "\"metallicFactor\":0,\"roughnessFactor\":1";
            if (m.image >= 0) {
                auto t = textures.find(m.image);
                if (t == textures.end()) {
                    const CharImage& im = model.images[size_t(m.image)];
                    const int i = g.image(encodePng(im.picture.w, im.picture.h, im.picture.rgba), im.name);
                    if (!sampler) g.add("samplers", "\"magFilter\":9729,\"minFilter\":9729");
                    sampler = true;
                    t = textures.emplace(m.image, g.add("textures", "\"sampler\":0,\"source\":" + std::to_string(i))).first;
                }
                pbr += ",\"baseColorTexture\":{\"index\":" + std::to_string(t->second) + "}";
            }
            pbr += m.factor;
            mat = materials.emplace(prim.material, g.add("materials", "\"pbrMetallicRoughness\":{" + pbr + "},\"name\":" +
                                                                          Glb::str(m.name) + m.extras)).first;
        }
        std::vector<float> pos, nrm;
        for (size_t i = 0; i < prim.p.size(); ++i) {
            const V3 &p = prim.p[i], &n = prim.n[i];
            for (size_t c = 0; c < 3; ++c) pos.push_back(float(p[c])), nrm.push_back(float(n[c]));
        }
        primitives.push_back(attributes(pos, &nrm, prim.uv) + ",\"material\":" + std::to_string(mat->second) + "}");
    }
    for (const StillPool& p : pools) {
        const int m = g.add("materials", "\"name\":" + Glb::str(p.material) +
                                             ",\"pbrMetallicRoughness\":{\"baseColorFactor\":[1,1,1,1]},\"doubleSided\":true");
        std::vector<float> pos;
        for (const V3& v : p.p)
            for (size_t c = 0; c < 3; ++c) pos.push_back(float(v[c]));
        primitives.push_back(attributes(pos, nullptr, p.uv) + ",\"material\":" + std::to_string(m) + "}");
    }
    std::string list;
    for (const std::string& p : primitives) list += (list.empty() ? "" : ",") + p;
    const int mesh = g.add("meshes", "\"primitives\":[" + list + "]");
    g.scene.push_back(g.add("nodes", "\"mesh\":" + std::to_string(mesh) + ",\"name\":" + Glb::str(node)));
    const std::u8string u = path.u8string();
    return g.write(std::string(u.begin(), u.end()), err);
}

} // namespace hotd::hotd2
