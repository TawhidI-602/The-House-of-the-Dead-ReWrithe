// HOTD2 add-on: mirrored pictures baked (uv_mirror.h).
#include "addon/hotd2/uv_mirror.h"

#include "addon/hotd2/mesh.h"

#include <algorithm>
#include <map>
#include <tuple>

namespace hotd::hotd2 {

namespace {

Image doubled(const Image& img, bool u, bool v)
{
    Image t{img.w * (u ? 2 : 1), img.h * (v ? 2 : 1), {}};
    t.rgba.resize(size_t(t.w) * size_t(t.h) * 4);
    for (int y = 0; y < t.h; ++y)
        for (int x = 0; x < t.w; ++x) {
            const int sx = x < img.w ? x : 2 * img.w - 1 - x, sy = y < img.h ? y : 2 * img.h - 1 - y;
            std::copy_n(&img.rgba[4 * (size_t(sy) * size_t(img.w) + size_t(sx))], 4, &t.rgba[4 * (size_t(y) * size_t(t.w) + size_t(x))]);
        }
    return t;
}

// every triangle of material `m`: the parts, the belt, the gun and the extra meshes
template <class F> void trianglesOf(CharacterModel& model, size_t m, F f)
{
    auto each = [&](Groups& g) {
        if (m < g.size())
            for (Triangle& t : g[m]) f(t);
    };
    each(model.parts), each(model.belt), each(model.gun);
    for (ExtraMesh& x : model.extra) each(x.groups);
}

} // namespace

std::array<bool, 2> mirrorAxes(const Chunk& c)
{
    const std::array<bool, 2> flip = flipUv(c);
    const uint32_t t = c.hasWords ? c.words[2] : 0;
    return {flip[0] && !((t >> 16) & 1), flip[1] && !((t >> 15) & 1)};   // (bits 16 / 15: clamp U / V)
}

CharacterModel bakeMirrors(const CharacterModel& model)
{
    CharacterModel out = model;
    std::map<std::tuple<int, bool, bool>, int> made;
    for (size_t m = 0; m < out.materials.size(); ++m) {
        CharMaterial& mat = out.materials[m];
        if (mat.image < 0 || (!mat.mirror[0] && !mat.mirror[1])) continue;
        bool need[2] = {false, false};
        trianglesOf(out, m, [&](Triangle& t) {
            for (int k = 0; k < 3; ++k)
                for (int a = 0; a < 2; ++a)
                    need[a] = need[a] || (mat.mirror[size_t(a)] && (t.uv[k][a] < -0.001f || t.uv[k][a] > 1.001f));
        });
        mat.mirror = {false, false};
        if (!need[0] && !need[1]) continue;
        const auto key = std::make_tuple(mat.image, need[0], need[1]);
        auto at = made.find(key);
        if (at == made.end()) {
            const CharImage& from = out.images[size_t(mat.image)];
            CharImage im{from.name, doubled(from.picture, need[0], need[1])};
            out.images.push_back(std::move(im));
            at = made.emplace(key, int(out.images.size()) - 1).first;
        }
        mat.image = at->second;
        trianglesOf(out, m, [&](Triangle& t) {
            for (int k = 0; k < 3; ++k)
                for (int a = 0; a < 2; ++a)
                    if (need[a]) t.uv[k][a] *= 0.5f;
        });
    }
    return out;
}

} // namespace hotd::hotd2
