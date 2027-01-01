// cutwounds (game/cut_wounds.h, game/cut_gore.h): whose wounds Disiprin, Syndy, Baba and MrG take (user 2026-12-29: Neil's, Simon's,
// Kageo's, Rubin's), the steps each part goes through, and a wound on a part: their skin cut away where the donor lost his,
// his flesh there in their size
#include "check.h"

#include "assets/assets.h"
#include "game/cut_gore.h"
#include "game/cut_wounds.h"
#include "game/gallery.h"

#include <algorithm>
#include <cmath>

using namespace hotd;

namespace {
// a square tube along x: from .. to, half as wide as `half`, one picture
Model tube(float from, float to, float half, uint16_t picture)
{
    Mesh me;
    const float c[5][2] = {{-half, -half}, {half, -half}, {half, half}, {-half, half}, {-half, -half}};
    for (int i = 0; i < 4; ++i) {
        const float q[4][3] = {{from, c[i][0], c[i][1]}, {to, c[i][0], c[i][1]}, {to, c[i + 1][0], c[i + 1][1]}, {from, c[i + 1][0], c[i + 1][1]}};
        for (int k : {0, 1, 2, 0, 2, 3}) {
            Vertex v{};
            std::copy(q[k], q[k] + 3, v.pos);
            v.flags = kTextured, v.rect[0] = picture;
            me.vertices.push_back(v);
        }
    }
    Model m;
    m.meshes.push_back(me);
    return m;
}
struct Size { float lo = 1e9f, hi = -1e9f, out = 0; };
Size sizeOf(const Model& m)
{
    Size s;
    for (const Vertex& v : m.meshes[0].vertices)
        s.lo = std::min(s.lo, v.pos[0]), s.hi = std::max(s.hi, v.pos[0]), s.out = std::max({s.out, std::fabs(v.pos[1]), std::fabs(v.pos[2])});
    return s;
}
}

TEST(cutwounds, steps)
{
    CHECK(game::cutWoundDonor(52) == 28 && game::cutWoundDonor(10) == 16 && game::cutWoundDonor(66) == 24 && game::cutWoundDonor(5) == 18);
    CHECK(game::cutWoundSteps(52, 8) == 3 && game::cutWoundSteps(10, 8) == 4 && game::cutWoundSteps(66, 8) == 2 && game::cutWoundSteps(5, 8) == 3);
    CHECK(game::cutWoundSteps(52, 1) == 2 && game::cutWoundSteps(66, 1) == 2);   // (Simon's torn head, then Samson's: user's yes 2026-12-29)
    CHECK(game::cutWoundSteps(52, 4) == 1 && game::cutWoundSteps(10, 4) == 1 && game::cutWoundDonor(10, 4) == 30);   // (Syndy's arms: Samson's)
    for (const int t : {52, 10, 66, 5}) {
        CHECK(game::cutGoreStump(t, 1) != 0 && game::cutGoreStump(t, 4) != 0 && game::cutGoreStump(t, 2) == 0);
        CHECK((game::cutGoreStump(t, 5) != 0) == (t != 10));   // (Syndy keeps the arm with her hammer)
    }
    for (const int t : {12, 56, 39}) CHECK(game::cutWoundDonor(t) == 0 && game::cutWoundSteps(t, 8) == 0 && game::cutGoreStump(t, 1) == 0);   // Debu, Neozom, Lubin: their own
}

TEST(cutwounds, cut_where_the_donor_is_torn)
{
    StageData s;
    s.source = Source::Arcade;
    s.textureSets.resize(1);
    s.textureSets[0].romArea = game::galleryLook(28).area;
    s.models[0x45D] = tube(0, 4, 1, 1);                       // Neil's chest; wounded: its upper half gone, torn flesh there, a little thinner
    Model hurt = tube(0, 2, 1, 1);
    hurt.meshes.push_back(tube(2, 4, 0.8f, 2).meshes[0]);
    s.models[0x45E] = hurt;
    s.models[0xA91] = tube(0, 8, 3, 9);                       // Disiprin's: twice as long, three times as wide
    game::cutWoundsAddModels(s);
    const auto skin = s.models.find(game::cutSkinModel(52, 8, 1)), flesh = s.models.find(game::cutWoundModel(52, 8, 1));
    CHECK(skin != s.models.end() && flesh != s.models.end());
    if (skin == s.models.end() || flesh == s.models.end()) return;
    const Size a = sizeOf(skin->second), b = sizeOf(flesh->second);
    CHECK(std::fabs(a.lo) < 0.01f && std::fabs(a.hi - 4) < 0.4f && std::fabs(a.out - 3) < 0.01f);    // their lower half, as it was
    CHECK(std::fabs(b.lo - 4) < 0.01f && std::fabs(b.hi - 8) < 0.01f && std::fabs(b.out - 2.4f) < 0.05f);   // his flesh, in their size
    for (const Vertex& v : skin->second.meshes[0].vertices) CHECK(v.rect[0] == 9);
    for (const Vertex& v : flesh->second.meshes[0].vertices) CHECK(v.rect[0] == 2);
    for (const Model* m : {&skin->second, &flesh->second}) CHECK(m->meshes[0].sortKeys.size() == m->meshes[0].vertices.size() / 3);   // the arcade's depth order
    CHECK(!s.models.count(game::cutSkinModel(52, 8, 2)) && !s.models.count(game::cutSkinModel(52, 1, 1)));   // (no more of Neil's here)
    s.models.erase(game::cutSkinModel(52, 8, 1)), s.models.erase(game::cutWoundModel(52, 8, 1));
    s.textureSets[0].romArea = 12;
    game::cutWoundsAddModels(s);
    CHECK(!s.models.count(game::cutSkinModel(52, 8, 1)));     // without Neil's pictures: none
}

// a chest torn off (user 2026-12-30: Disiprin "is missing body texture underneath the blood textures"): the donor keeps a strip over
// his belt, narrower than he was; theirs is whole up to there
TEST(cutwounds, a_torn_chest_keeps_its_waist)
{
    CHECK(game::cutWoundDonor(10, 8, 4) == 16);   // (Syndy keeps her chest to the last, as Simon his)
    StageData s;
    s.source = Source::Arcade;
    s.textureSets.resize(1);
    s.textureSets[0].romArea = game::galleryLook(28).area;
    s.models[0x45D] = tube(0, 4, 1, 1);
    Model hurt = tube(0, 1, 0.5f, 1);
    hurt.meshes.push_back(tube(1, 2, 0.8f, 2).meshes[0]);
    s.models[0x460] = hurt, s.models[0x45E] = hurt, s.models[0x45F] = hurt;
    s.models[0xA91] = tube(0, 8, 3, 9);
    game::cutWoundsAddModels(s);
    const auto skin = s.models.find(game::cutSkinModel(52, 8, 3));
    CHECK(skin != s.models.end());
    if (skin == s.models.end()) return;
    const Size a = sizeOf(skin->second);
    CHECK(a.lo < 0.01f && std::fabs(a.hi - 1.8f) < 0.4f && std::fabs(a.out - 3) < 0.01f);
}

// .. and one that swells over its waist ends there, closed (user 2026-12-30: Disiprin "still has her breasts even when her entire torso
// is gone"; MrG's blood "spreads outwards"): no skin of the swell left, his flesh as wide as the waist
TEST(cutwounds, a_torn_chest_ends_under_its_swell)
{
    StageData s;
    s.source = Source::Arcade;
    s.textureSets.resize(1);
    s.textureSets[0].romArea = game::galleryLook(28).area;
    s.models[0x45D] = tube(0, 4, 1, 1);
    Model hurt = tube(0, 1.8f, 0.9f, 1);
    hurt.meshes.push_back(tube(1.8f, 3, 0.8f, 2).meshes[0]);
    s.models[0x460] = hurt, s.models[0x45E] = hurt, s.models[0x45F] = hurt;
    Model wide = tube(0, 2, 1.5f, 9);
    wide.meshes.push_back(tube(2, 8, 3, 9).meshes[0]);   // (3.2 would be the donor's height)
    s.models[0xA91] = wide;
    game::cutWoundsAddModels(s);
    const auto skin = s.models.find(game::cutSkinModel(52, 8, 3)), flesh = s.models.find(game::cutWoundModel(52, 8, 3));
    CHECK(skin != s.models.end() && flesh != s.models.end());
    if (skin == s.models.end() || flesh == s.models.end()) return;
    const Size a = sizeOf(skin->second), b = sizeOf(flesh->second);
    CHECK(a.hi < 2.3f && a.out < 1.6f);
    CHECK(b.out < 2.0f && b.hi < 4.0f);
    bool closed = false;   // (flesh to the middle: no look into an empty body)
    for (const Vertex& v : flesh->second.meshes[0].vertices) closed = closed || std::hypot(v.pos[1], v.pos[2]) < 0.05f;
    CHECK(closed);
}

// MrG's hips under it: no emblem, all the rest as it was (user 2026-12-30: "theres like a ball you can kinda see")
TEST(cutwounds, no_emblem_under_a_torn_chest)
{
    Model hips = tube(0, 2, 1, 5);
    hips.meshes.push_back(tube(0.5f, 1, 1.1f, game::kEmblem).meshes[0]);
    const Model plain = game::plainHips(hips);
    CHECK(plain.key == game::kPlainHips && plain.meshes.size() == hips.meshes.size());
    size_t same = 0;
    for (size_t m = 0; m < plain.meshes.size(); ++m)
        for (size_t v = 0; v < plain.meshes[m].vertices.size(); ++v) {
            CHECK(plain.meshes[m].vertices[v].rect[0] == 5);
            same += std::equal(plain.meshes[m].vertices[v].pos, plain.meshes[m].vertices[v].pos + 3, hips.meshes[m].vertices[v].pos);
        }
    CHECK(same == hips.meshes[0].vertices.size() + hips.meshes[1].vertices.size());
}
