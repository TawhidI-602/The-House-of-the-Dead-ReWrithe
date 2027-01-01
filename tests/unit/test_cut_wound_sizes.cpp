// cutwounds (game/cut_wounds.h): a hole through the donor is a hole through them, with his flesh around it on the skin; and what is
// beside it stays whole (user 2026-12-29: they "look exactly like their launch counterpart when it comes to damaged models")
#include "check.h"

#include "assets/assets.h"
#include "game/cut_wounds.h"
#include "game/gallery.h"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace hotd;

namespace {
Mesh square(float x0, float x1, float y, float z0, float z1, uint16_t picture)
{
    Mesh me;
    const float q[4][3] = {{x0, y, z0}, {x1, y, z0}, {x1, y, z1}, {x0, y, z1}};
    for (int k : {0, 1, 2, 0, 2, 3}) {
        Vertex v{};
        std::copy(q[k], q[k] + 3, v.pos);
        v.flags = kTextured, v.rect[0] = picture, v.layer = kSortMin << kSortShift;
        me.vertices.push_back(v);
    }
    return me;
}
// a plate each side of the middle line, 4 long, 2 wide; `hole`: none of it from x 1 to 3
Model plates(float half, bool hole)
{
    Mesh all;
    for (const float y : {-half, half})
        for (const Mesh& part : hole ? std::vector<Mesh>{square(0, 1, y, -half, half, 1), square(3, 4, y, -half, half, 1)} : std::vector<Mesh>{square(0, 4, y, -half, half, 1)})
            all.vertices.insert(all.vertices.end(), part.vertices.begin(), part.vertices.end());
    Model m;
    m.meshes = {all};
    return m;
}
}

TEST(cutwoundsizes, a_hole_is_a_hole)
{
    StageData s;
    s.source = Source::Arcade;
    s.textureSets.resize(1);
    s.textureSets[0].romArea = game::galleryLook(28).area;
    s.models[0x45D] = plates(1, false);
    s.models[0x45E] = plates(1, true);
    s.models[0x45E].meshes.push_back(square(0.5f, 1.5f, -1.05f, -0.5f, 0.5f, 2));   // flesh at the hole's edge, on the front
    s.models[0xA91] = plates(2, false);
    game::cutWoundsAddModels(s);
    const auto skin = s.models.find(game::cutSkinModel(52, 8, 1)), flesh = s.models.find(game::cutWoundModel(52, 8, 1));
    CHECK(skin != s.models.end() && flesh != s.models.end());
    if (skin == s.models.end() || flesh == s.models.end()) return;
    float area = 0;
    const std::vector<Vertex>& v = skin->second.meshes[0].vertices;
    for (size_t t = 0; t + 2 < v.size(); t += 3) {
        const float x = (v[t].pos[0] + v[t + 1].pos[0] + v[t + 2].pos[0]) / 3;
        CHECK(x < 1.35f || x > 2.65f);   // nothing in the hole
        area += std::fabs((v[t + 1].pos[0] - v[t].pos[0]) * (v[t + 2].pos[2] - v[t].pos[2]) - (v[t + 2].pos[0] - v[t].pos[0]) * (v[t + 1].pos[2] - v[t].pos[2])) / 2;
    }
    CHECK(area > 12.0f && area < 20.0f);   // half of the two plates (16 of 32) is left
    for (const Vertex& f : flesh->second.meshes[0].vertices) CHECK(f.pos[1] < -2.0f && f.pos[1] > -2.4f);   // on the front skin, near it
}
