// HOTD2 add-on: effect surfaces (blood_geometry.h).
#include "addon/hotd2/blood_geometry.h"

#include "addon/hotd2/glb.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/png_pack.h"

namespace hotd::hotd2 {

void corners(const Model& m, double scale, Surface& out)
{
    for (const Chunk& c : m.chunks)
        for (const Strip& s : c.strips)
            for (const auto& tri : stripTriangles(s))
                for (const Vertex* v : {tri[0], tri[2], tri[1]}) {
                    out.pos.insert(out.pos.end(), {float(v->v[0] * scale), float(v->v[1] * scale), float(-v->v[2] * scale)});
                    out.nrm.insert(out.nrm.end(), {v->v[3], v->v[4], -v->v[5]});
                    out.uv.insert(out.uv.end(), {v->v[6], -v->v[7]});
                }
}

bool writeSurfaces(const std::filesystem::path& path, const std::string& node, const std::vector<Surface>& surfaces, bool clamp,
                   std::string& err)
{
    Glb g;
    const std::string wrap = clamp ? "33071" : "10497";
    g.add("samplers", "\"magFilter\":9729,\"minFilter\":9729,\"wrapS\":" + wrap + ",\"wrapT\":" + wrap);
    std::string prims;
    for (const Surface& s : surfaces) {
        const int im = g.image(encodePng(s.img.w, s.img.h, s.img.rgba), s.material);
        const int tex = g.add("textures", "\"sampler\":0,\"source\":" + std::to_string(im));
        std::string mat = "\"name\":" + Glb::str(s.material) + ",\"doubleSided\":true,\"pbrMetallicRoughness\":{\"metallicFactor\":0,"
                          "\"baseColorFactor\":[1,1,1,1],\"baseColorTexture\":{\"index\":" + std::to_string(tex) + "}}";
        if (s.blend) mat += ",\"alphaMode\":\"BLEND\"";
        if (!s.extras.empty()) mat += ",\"extras\":{" + s.extras + "}";
        const size_t n = s.pos.size() / 3;
        const int a = g.floats(s.pos.data(), n, 3, Glb::kArrayBuffer, true), b = g.floats(s.nrm.data(), n, 3, Glb::kArrayBuffer),
                  c = g.floats(s.uv.data(), n, 2, Glb::kArrayBuffer);
        const int m = g.add("materials", mat);
        prims += std::string(prims.empty() ? "" : ",") + "{\"attributes\":{\"POSITION\":" + std::to_string(a) + ",\"NORMAL\":" +
                 std::to_string(b) + ",\"TEXCOORD_0\":" + std::to_string(c) + "},\"material\":" + std::to_string(m) + "}";
    }
    const int mesh = g.add("meshes", "\"primitives\":[" + prims + "]");
    g.scene = {g.add("nodes", "\"name\":" + Glb::str(node) + ",\"mesh\":" + std::to_string(mesh))};
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    return g.write(utf8Path(path), err);
}

} // namespace hotd::hotd2
