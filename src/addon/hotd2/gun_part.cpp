// HOTD2 add-on: the pistol part (gun_part.h).
#include "addon/hotd2/uv_mirror.h"
#include "addon/hotd2/gun_part.h"

#include "addon/hotd2/character_passes.h"
#include "addon/hotd2/glb.h"
#include "addon/hotd2/png_pack.h"

#include <numeric>

namespace hotd::hotd2 {

namespace {

bool writeHeld(const CharacterModel& james, bool grip, const std::filesystem::path& path, std::string& err)
{
    CharacterModel model = bakeMirrors(james);
    splitGun(model);
    int hand = -1;
    for (size_t i = 0; i < model.nodes.size(); ++i)
        if (model.nodes[i].name == "05_R_hand") hand = int(i);
    for (size_t m = 0; grip && hand >= 0 && m < model.parts.size() && m < model.gun.size(); ++m)   // (the hand's own triangles too)
        for (const Triangle& t : model.parts[m])
            if (model.materials[m].image >= 0 && t.joint[0] == hand && t.joint[1] == hand && t.joint[2] == hand) model.gun[m].push_back(t);
    Glb g;
    std::vector<std::string> prims;
    for (size_t m = 0; hand >= 0 && m < model.gun.size(); ++m) {
        if (model.gun[m].empty()) continue;
        const float at[3] = {float(model.world[size_t(hand)][0]), float(model.world[size_t(hand)][1]), float(model.world[size_t(hand)][2])};
        std::vector<float> pos, nrm, uv;
        for (const Triangle& t : model.gun[m])
            for (int k = 0; k < 3; ++k) {
                for (size_t i = 0; i < 3; ++i) pos.push_back(float(t.p[size_t(k)][i]) - at[i]), nrm.push_back(float(t.n[size_t(k)][i]));
                uv.push_back(t.uv[k][0]), uv.push_back(t.uv[k][1]);
            }
        const size_t n = pos.size() / 3;
        std::vector<uint32_t> index(n);
        std::iota(index.begin(), index.end(), 0u);
        const CharMaterial& mat = model.materials[m];
        const Image& img = model.images[size_t(mat.image)].picture;
        const int im = g.image(encodePng(img.w, img.h, img.rgba), "gun" + std::to_string(prims.size()));
        const int texture = g.add("textures", "\"source\":" + std::to_string(im));
        // (the material's "extras" object alone)
        const std::string extras = mat.extras.substr(0, mat.extras.find('}') + 1);
        const int material = g.add("materials", "\"name\":" + Glb::str(mat.name) + ",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":" +
                                                    std::to_string(texture) + "},\"metallicFactor\":0,\"roughnessFactor\":1}" + extras);
        const int ap = g.floats(pos.data(), n, 3, Glb::kArrayBuffer, true), an = g.floats(nrm.data(), n, 3, Glb::kArrayBuffer),
                  au = g.floats(uv.data(), n, 2, Glb::kArrayBuffer), ai = g.uints(index.data(), n, Glb::kIndexBuffer);
        prims.push_back("{\"attributes\":{\"POSITION\":" + std::to_string(ap) + ",\"NORMAL\":" + std::to_string(an) +
                        ",\"TEXCOORD_0\":" + std::to_string(au) + "},\"indices\":" + std::to_string(ai) +
                        ",\"material\":" + std::to_string(material) + "}");
    }
    if (prims.empty()) {
        err = "the pistol could not be found on James's right hand";
        return false;
    }
    std::string list;
    for (const std::string& p : prims) list += (list.empty() ? "" : ",") + p;
    const std::string name = grip ? "grip" : "gun";
    const int mesh = g.add("meshes", "\"name\":\"" + name + "\",\"primitives\":[" + list + "]");
    g.scene = {g.add("nodes", "\"name\":\"" + name + "\",\"mesh\":" + std::to_string(mesh))};
    const std::u8string u = path.u8string();
    return g.write(std::string(u.begin(), u.end()), err);
}

} // namespace

bool writeGunPart(const CharacterModel& james, const std::filesystem::path& path, std::string& err) { return writeHeld(james, false, path, err); }
bool writeGripPart(const CharacterModel& james, const std::filesystem::path& path, std::string& err) { return writeHeld(james, true, path, err); }

} // namespace hotd::hotd2
