// HOTD2 add-on: a character model as a GLB (character_model.h).
#include "addon/hotd2/uv_mirror.h"
#include "addon/hotd2/character_model.h"
#include "addon/hotd2/cancel.h"

#include "addon/hotd2/glb.h"
#include "addon/hotd2/png_pack.h"

namespace hotd::hotd2 {

namespace {

constexpr float kFps = 30.0f;   // motions are stored at 30 Hz

std::string join(const std::vector<std::string>& v)
{
    std::string o;
    for (const std::string& s : v) o += (o.empty() ? "" : ",") + s;
    return o;
}

// one primitive per material that has triangles
std::vector<std::string> primitivesOf(Glb& g, const Groups& groups, const std::vector<int>& materials, size_t nodes)
{
    std::vector<std::string> out;
    for (size_t m = 0; m < groups.size(); ++m) {
        if (groups[m].empty()) continue;
        std::vector<float> pos, nrm, uv, weights;
        std::vector<uint16_t> joints;
        for (const Triangle& t : groups[m])
            for (int k = 0; k < 3; ++k) {
                for (int i = 0; i < 3; ++i) pos.push_back(float(t.p[size_t(k)][size_t(i)])), nrm.push_back(float(t.n[size_t(k)][size_t(i)]));
                uv.push_back(t.uv[k][0]), uv.push_back(t.uv[k][1]);
                joints.insert(joints.end(), {uint16_t(t.joint[k]), uint16_t(t.joint2[k]), 0, 0});
                weights.insert(weights.end(), {t.weight[k], 1.f - t.weight[k], 0.f, 0.f});
            }
        const size_t n = pos.size() / 3;
        const int ap = g.floats(pos.data(), n, 3, Glb::kArrayBuffer, true), an = g.floats(nrm.data(), n, 3, Glb::kArrayBuffer),
                  at = g.floats(uv.data(), n, 2, Glb::kArrayBuffer);
        int aj;
        if (nodes < 256) {
            const std::vector<uint8_t> b(joints.begin(), joints.end());
            aj = g.ubytes(b.data(), n, 4, Glb::kArrayBuffer);
        } else
            aj = g.shorts(joints.data(), n, 4, Glb::kArrayBuffer);
        const int aw = g.floats(weights.data(), n, 4, Glb::kArrayBuffer);
        out.push_back("{\"attributes\":{\"POSITION\":" + std::to_string(ap) + ",\"NORMAL\":" + std::to_string(an) +
                      ",\"TEXCOORD_0\":" + std::to_string(at) + ",\"JOINTS_0\":" + std::to_string(aj) +
                      ",\"WEIGHTS_0\":" + std::to_string(aw) + "},\"material\":" + std::to_string(materials[m]) + "}");
    }
    return out;
}

} // namespace

bool writeCharacterGlb(const CharacterModel& built, const std::string& path, std::string& err)
{
    checkCancel();
    const CharacterModel model = bakeMirrors(built);
    Glb g;
    const size_t N = model.nodes.size();
    for (const CharNode& n : model.nodes) {
        std::string body = "\"name\":" + Glb::str(n.name) + ",\"translation\":" + Glb::nums(n.translation.data(), 3) +
                           ",\"extras\":{" + n.extras + "}";
        if (n.rotation != std::array<double, 4>{0, 0, 0, 1}) body += ",\"rotation\":" + Glb::nums(n.rotation.data(), 4);
        if (!n.children.empty()) body += ",\"children\":" + Glb::list(n.children);
        g.add("nodes", body);
    }

    std::vector<int> materials, textures(model.images.size(), -1);
    bool sampler = false;
    for (size_t m = 0; m < model.materials.size(); ++m) {
        const CharMaterial& mat = model.materials[m];
        if (int(m) == model.bandMaterial) continue;   // (after the parts' data)
        std::string pbr = "\"metallicFactor\":0,\"roughnessFactor\":1";
        if (mat.image >= 0) {
            int& t = textures[size_t(mat.image)];
            if (t < 0) {
                const CharImage& im = model.images[size_t(mat.image)];
                const int i = g.image(encodePng(im.picture.w, im.picture.h, im.picture.rgba), im.name);
                if (!sampler) g.add("samplers", "\"magFilter\":9729,\"minFilter\":9729");
                sampler = true;
                t = g.add("textures", "\"sampler\":0,\"source\":" + std::to_string(i));
            }
            pbr += ",\"baseColorTexture\":{\"index\":" + std::to_string(t) + "}";
        }
        pbr += mat.factor;
        materials.push_back(g.add("materials", "\"pbrMetallicRoughness\":{" + pbr + "},\"name\":" + Glb::str(mat.name) + mat.extras));
    }

    std::vector<std::string> primitives = primitivesOf(g, model.parts, materials, N);
    if (!model.band.empty() && model.bandMaterial >= 0) {
        const CharMaterial& mat = model.materials[size_t(model.bandMaterial)];
        const int mi = g.add("materials", "\"name\":" + Glb::str(mat.name) + ",\"doubleSided\":true,\"pbrMetallicRoughness\":{" +
                                              mat.factor.substr(1) + ",\"metallicFactor\":0,\"roughnessFactor\":1}");
        for (std::string& p : primitivesOf(g, Groups{model.band}, {mi}, N)) primitives.push_back(std::move(p));
    }

    std::vector<float> ibm(N * 16, 0.f);
    std::vector<int> joints;
    for (size_t i = 0; i < N; ++i) {
        joints.push_back(int(i));
        for (int k = 0; k < 4; ++k) ibm[16 * i + size_t(5 * k)] = 1;
        for (int k = 0; k < 3; ++k) ibm[16 * i + 12 + size_t(k)] = float(-model.world[i][size_t(k)]);   // column-major
        if (model.bind.size() == N) std::copy(model.bind[i].begin(), model.bind[i].end(), ibm.begin() + std::ptrdiff_t(16 * i));
    }
    const int skin = g.add("skins", "\"joints\":" + Glb::list(joints) + ",\"skeleton\":0,\"inverseBindMatrices\":" +
                                        std::to_string(g.floats(ibm.data(), N, 16)));
    g.scene = {0};
    auto meshNode = [&](const std::string& meshName, const std::string& nodeName, const std::vector<std::string>& prims) {
        if (prims.empty()) return;
        const int mesh = g.add("meshes", "\"name\":" + Glb::str(meshName) + ",\"primitives\":[" + join(prims) + "]");
        g.scene.push_back(g.add("nodes", "\"name\":" + Glb::str(nodeName) + ",\"mesh\":" + std::to_string(mesh) +
                                             ",\"skin\":" + std::to_string(skin)));
    };
    meshNode(model.body, model.body + "_mesh", primitives);
    const std::vector<std::string> belt = primitivesOf(g, model.belt, materials, N);
    meshNode("belt", "belt", belt);
    const std::vector<std::string> gun = primitivesOf(g, model.gun, materials, N);
    meshNode("gun", "gun", gun);
    for (const ExtraMesh& x : model.extra) meshNode(x.mesh, x.node, primitivesOf(g, x.groups, materials, N));

    for (const CharClip& c : model.clips) {
        checkCancel();
        const size_t F = size_t(c.frames);
        std::vector<float> times(F);
        for (size_t f = 0; f < F; ++f) times[f] = float(f) / kFps;
        const int at = g.floats(times.data(), F, 1, 0, true);
        std::vector<std::string> samplers, channels;
        for (const ClipChannel& ch : c.channels) {
            const int accessor = g.floats(ch.values.data(), F, ch.rotation ? 4 : 3);
            channels.push_back("{\"sampler\":" + std::to_string(samplers.size()) + ",\"target\":{\"node\":" + std::to_string(ch.node) +
                               ",\"path\":\"" + (ch.rotation ? "rotation" : "translation") + "\"}}");
            samplers.push_back("{\"input\":" + std::to_string(at) + ",\"output\":" + std::to_string(accessor) +
                               ",\"interpolation\":\"LINEAR\"}");
        }
        std::string extras = "\"hotd2_motion_id\":" + std::to_string(c.id) + ",\"hotd2_mot_file\":" + Glb::str(c.family + ".bin") +
                             ",\"frames_30hz\":" + std::to_string(F) + ",\"ticks_60hz\":" + std::to_string(c.ticks);
        if (!c.label.empty()) extras += ",\"label\":" + Glb::str(c.label);
        g.add("animations", "\"name\":" + Glb::str(c.name) + ",\"samplers\":[" + join(samplers) + "],\"channels\":[" + join(channels) +
                                "],\"extras\":{" + extras + "}");
    }
    checkCancel();
    return g.write(path, err);
}

} // namespace hotd::hotd2
