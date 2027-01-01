// HOTD2 add-on: a model's triangles for fitting (part_tris.h). Our own code.
#include "addon/hotd2/part_tris.h"

#include <utility>

namespace hotd::hotd2 {

std::vector<PartTri> partTriangles(const Model& model)
{
    std::vector<PartTri> out;
    for (const Chunk& c : model.chunks)
        for (const Strip& s : c.strips)
            for (const auto& corner : stripTriangles(s)) {
                PartTri t;
                t.chunk = &c;
                for (int k = 0; k < 3; ++k) {
                    const float* v = corner[size_t(k)]->v;
                    t.p[k] = {v[0], v[1], v[2]};
                    t.n[k] = {v[3], v[4], v[5]};
                    t.t[k][0] = v[6], t.t[k][1] = v[7];
                }
                const V3 face = cross(t.p[1] - t.p[0], t.p[2] - t.p[0]);
                if (length(face) < 1e-12) continue;
                if (dot(face, t.n[0] + t.n[1] + t.n[2]) < 0) {
                    std::swap(t.p[1], t.p[2]), std::swap(t.n[1], t.n[2]);
                    std::swap(t.t[1][0], t.t[2][0]), std::swap(t.t[1][1], t.t[2][1]);
                }
                out.push_back(t);
            }
    return out;
}

std::shared_ptr<Model> loadModel(const CharacterBuilder& builder, const std::string& pol, int index)
{
    const CartFiles::Pol* file = builder.files().pol(pol);
    if (!file || index < 0 || size_t(index) >= file->entries.size()) return nullptr;
    const PolEntry& e = file->entries[size_t(index)];
    std::optional<Model> m = parseModel(file->data, e.root, e.end);
    return m ? std::make_shared<Model>(std::move(*m)) : nullptr;
}

} // namespace hotd::hotd2
