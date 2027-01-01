// cutwounds (game/cut_stump.h): the torn ends the cut creatures' heads and hands leave (user 2026-12-29): built on the open end's
// own corners, Disiprin's neck cut lower, MrG's doubled right arm gone with its wound, Lubin with Rubin's neck
#include "check.h"

#include "assets/assets.h"
#include "game/cut_gore.h"
#include "game/cut_stump.h"
#include "game/cut_wounds.h"
#include "game/gallery.h"

#include <algorithm>
#include <cmath>

using namespace hotd;

namespace {
void triangle(Mesh& me, const float (&p)[3][3], uint16_t picture, uint16_t palette)
{
    for (const auto& c : p) {
        Vertex v{};
        std::copy(c, c + 3, v.pos);
        v.flags = kTextured, v.rect[0] = picture, v.rect[2] = v.rect[3] = 32, v.palette = palette;
        me.vertices.push_back(v);
    }
}
// six corners round (x, y, z) in the plane across x, joined to a point down at x - 2
Model part(float x, float y, float r)
{
    Mesh me;
    for (int i = 0; i < 6; ++i) {
        const float a = float(i) * 1.0471976f, b = float(i + 1) * 1.0471976f;
        triangle(me, {{x, y + r * std::cos(a), r * std::sin(a)}, {x, y + r * std::cos(b), r * std::sin(b)}, {x - 2, y, 0}}, 1, 12);
    }
    Model m;
    m.meshes.push_back(me), m.computeBounds();
    return m;
}
Model pieces(int edge, int meat)   // (as the game's stumps: the torn edge's picture first, then the meat's, in the blood's entry)
{
    Mesh me;
    triangle(me, {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, uint16_t(edge), 1023), triangle(me, {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, uint16_t(meat), 1023);
    Model m;
    m.meshes.push_back(me);
    return m;
}
StageData stageOf(int donor)
{
    StageData s;
    s.source = Source::Arcade;
    s.textureSets.resize(1), s.textureSets[0].romArea = game::galleryLook(donor).area;
    return s;
}
}

TEST(cutwounds, stump_table)
{
    for (const int t : {5, 10, 52, 66, 39}) CHECK(game::cutStumpModel(t, 1) != 0);          // every cut one without a wound of its own
    CHECK(game::cutStumpModel(5, 6) != 0 && game::cutStumpModel(5, 7) != 0 && game::cutStumpModel(10, 6) != 0);
    CHECK(game::cutStumpModel(10, 7) == 0);                                                 // (the hand with her hammer)
    for (const int t : {12, 56, 16, 28}) CHECK(game::cutStumpModel(t, 1) == 0);             // Debu, Neozom: their own; the game's: untouched
    CHECK(game::cutStumpOn(1) == 8 && game::cutStumpOn(6) == 4 && game::cutStumpOn(7) == 5);
    CHECK(game::cutStumpDonor(39, 1) == 18);                                                // Lubin: Rubin's
    CHECK(game::cutNeckShows(39, 0xAA7) && game::cutNeckShows(39, 0xAA9) && !game::cutNeckShows(39, 0xAAA) && !game::cutNeckShows(18, 0xAA7));
    CHECK(game::cutArmGone(5, 4, 0xAC1) && game::cutArmGone(5, 6, 0xABD) && game::cutArmGone(5, 0, 0xAB7));   // MrG's right arm below its wound
    CHECK(!game::cutArmGone(5, 2, 0xAB7) && !game::cutArmGone(5, 5, 0xAC0) && !game::cutArmGone(10, 4, 0x14D7));
}

TEST(cutwounds, stump_on_the_necks_own_corners)
{
    StageData s = stageOf(30);   // Baba: Samson's pieces
    const float r = 0.5f;
    s.models[0xCD8] = part(4.04f, -0.24f, r);
    s.models[0x7C1] = pieces(3, 4);
    // (his neck's end is tilted: here straight, so only what is near the slanted plane counts; the corners at its middle are)
    game::cutWoundsAddModels(s);
    const auto it = s.models.find(game::cutStumpModel(66, 1));
    CHECK(it != s.models.end());
    if (it == s.models.end()) return;
    const Mesh& me = it->second.meshes[0];
    CHECK(me.textureSet == 0 && me.sortKeys.size() == me.vertices.size() / 3);
    float lo = 1e9f, hi = -1e9f, out = 0;
    for (const Vertex& v : me.vertices) {
        lo = std::min(lo, v.pos[0]), hi = std::max(hi, v.pos[0]), out = std::max(out, std::hypot(v.pos[1] + 0.24f, v.pos[2]));
        CHECK(v.palette == 1023 && (v.rect[0] == 3 || v.rect[0] == 4) && (v.flags & kDoubleSided) != 0);   // the blood's color, seen from both sides
    }
    CHECK(hi > 4.04f + 0.5f * r && lo < 4.04f && lo > 4.04f - 2 * r && out < 1.5f * r);   // it stands on the neck, its shreds a little down it, no wider hat
}

TEST(cutwounds, long_neck_cut_lower)
{
    StageData s = stageOf(30);
    s.models[0xA91] = part(4.03f, -0.09f, 0.42f);
    game::cutWoundsAddModels(s);
    const uint32_t low = game::cutLowNeck(52, 0xA91);
    CHECK(low != 0 && game::cutLowNeck(10, 0x14D2) == 0 && game::cutLowNeck(52, 0xA8D) == 0);
    const auto it = s.models.find(low);
    CHECK(it != s.models.end());
    if (it == s.models.end()) return;
    CHECK(it->second.boundsMax[0] < 3.6f && it->second.boundsMax[0] > 3.2f);   // (from 4.03)
    CHECK(std::fabs(it->second.boundsMin[0] - 2.03f) < 0.01f);                 // the rest of her as it was
}

TEST(cutwounds, a_neck_in_its_chests_tone)
{
    CHECK(game::cutWoundTone(52) == 11 && game::cutWoundTone(10) == 11 && game::cutWoundTone(66) == 1023 && game::cutWoundTone(5) == 1023);
    StageData s = stageOf(30);
    s.models[0xA91] = part(4.03f, -0.09f, 0.42f), s.models[0x7C1] = pieces(3, 4);
    Model arm = pieces(3, 4);
    triangle(arm.meshes[0], {{0, 0, 0}, {1, 0.2f, 0}, {1, 0, 0.2f}}, 768, 11);   // its bone
    s.models[0x7C2] = arm;
    game::cutWoundsAddModels(s);
    const auto it = s.models.find(game::cutStumpModel(52, 1));
    CHECK(it != s.models.end());
    if (it == s.models.end()) return;
    int bone = 0;
    for (const Vertex& v : it->second.meshes[0].vertices) CHECK(v.palette == 11), bone += v.rect[0] == 768;
    CHECK(bone == 3);
}

TEST(cutwounds, lubin_has_rubins_neck)
{
    StageData s = stageOf(18);
    s.models[0xAA7] = part(4.58f, 0, 0.6f);
    Model rubin = part(4.58f, 0, 0.6f);
    triangle(rubin.meshes[0], {{4.2f, 0.5f, 0}, {4.5f, 0, 0.5f}, {4.5f, 0, -0.5f}}, 7, 11);   // (his neck's red: entry 11)
    s.models[0x57D] = rubin;
    game::cutWoundsAddModels(s);
    const auto it = s.models.find(game::cutStumpModel(39, 1));
    CHECK(it != s.models.end());
    if (it != s.models.end()) {
        CHECK(it->second.meshes[0].vertices.size() == 3 && it->second.meshes[0].vertices[0].rect[0] == 7);   // the red alone, none of his skin
        CHECK(std::fabs(it->second.meshes[0].vertices[0].pos[1] - 0.5f) < 0.05f);
    }
    s.models.erase(game::cutStumpModel(39, 1)), s.textureSets[0].romArea = 12;
    game::cutWoundsAddModels(s);
    CHECK(!s.models.count(game::cutStumpModel(39, 1)));   // without Rubin's pictures: none
}
