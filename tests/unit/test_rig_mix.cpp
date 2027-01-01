// creator (user 12-23: "are hotd2 characters able to be customized the same way?"): a rig of three (assets/rig_mix.h) and a character of a
// pack's parts (game/packparts.h). The bodies are boxes made here: a coat (its lower half on the hips and thighs, over trousers),
// a shirt (a belt to the hips) and a skin (one picture all over)
#include "check.h"

#include "assets/mods.h"
#include "assets/rig_mix.h"
#include "assets/rig.h"
#include "game/charmaker_page.h"
#include "game/modchars.h"
#include "game/packparts.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>

using namespace hotd;
using namespace hotd::rig;
namespace cm = hotd::game::charmaker;
namespace pp = hotd::game::packparts;

namespace {
enum Pic { kFace, kCoat, kTrousers, kSkinPic, kStrap };
struct BodyOf {
    ImportModel im;
    RigModel rig;
};
struct Bone { const char* name; int parent; float x, y, z; };
// (facing +z, the character's left at +x)
const Bone kBones[] = {
    {"hips", -1, 0, 10, 0}, {"chest", 0, 0, 12, 0}, {"head", 1, 0, 16, 0},
    {"upperarm_l", 1, 2, 15, 0}, {"forearm_l", 3, 2, 12, 0}, {"hand_l", 4, 2, 9, 0},
    {"upperarm_r", 1, -2, 15, 0}, {"forearm_r", 6, -2, 12, 0}, {"hand_r", 7, -2, 9, 0},
    {"thigh_l", 0, 1, 9, 0}, {"shin_l", 9, 1, 5, 0}, {"foot_l", 10, 1, 1, 0},
    {"thigh_r", 0, -1, 9, 0}, {"shin_r", 12, -1, 5, 0}, {"foot_r", 13, -1, 1, 0},
};
struct Make {
    ImportModel im;
    Make(float neck)
    {
        im.skin = std::make_shared<ImportSkin>();
        for (const Bone& b : kBones) {
            ImportSkin::Joint j;
            j.name = b.name, j.parent = b.parent;
            const float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, b.x, b.y + (std::string(b.name) == "head" ? neck : 0.0f), b.z, 1};
            std::copy(m, m + 16, j.rest), std::copy(m, m + 16, j.local);
            im.skin->joints.push_back(j);
        }
        for (int k = 0; k < 5; ++k) {
            ImportMaterial t;
            t.image = std::make_shared<ReplImage>(ReplImage{1, 1, {uint8_t(k * 40), 0, 0, 255}});
            im.mats.push_back(t);
        }
    }
    int bone(const char* n) const
    {
        for (size_t i = 0; i < std::size(kBones); ++i)
            if (!std::strcmp(kBones[i].name, n)) return int(i);
        return 0;
    }
    // a ring of 8 sides from (y0, r0) on bone a to (y1, r1) on bone b
    void ring(const char* a, float y0, float r0, const char* b, float y1, float r1, int pic, const char* node = "body", float x = 0)
    {
        const int bo[2] = {bone(a), bone(b)};
        for (int k = 0; k < 8; ++k) {
            const float t0 = float(k) * 0.785398f, t1 = float(k + 1) * 0.785398f;
            const float p[4][3] = {{x + r0 * std::sin(t0), y0, r0 * std::cos(t0)}, {x + r0 * std::sin(t1), y0, r0 * std::cos(t1)},
                                   {x + r1 * std::sin(t1), y1, r1 * std::cos(t1)}, {x + r1 * std::sin(t0), y1, r1 * std::cos(t0)}};
            for (const auto& q : {std::array<int, 3>{0, 1, 2}, std::array<int, 3>{0, 2, 3}}) {
                ImportModel::Tri t{};
                t.mat = pic;
                for (int c = 0; c < 3; ++c) {
                    std::copy(p[q[size_t(c)]], p[q[size_t(c)]] + 3, t.p[c]);
                    im.skin->corners.push_back({{uint16_t(bo[q[size_t(c)] < 2 ? 0 : 1]), 0, 0, 0}, {1, 0, 0, 0}});
                }
                im.tris.push_back(t);
                im.skin->triNode.push_back(node);
            }
        }
    }
};
// kind 0: a coat; 1: a shirt; 2: a skin; 3: a shirt on a longer torso; low: where its trousers begin over the hips' joint
BodyOf body(int kind, float low = 0.6f)
{
    Make m(kind == 3 ? 1.5f : 0.0f);
    const int cloth = kind == 2 ? kSkinPic : kCoat, legs = kind == 2 ? kSkinPic : kTrousers;
    m.ring("head", kind == 3 ? 19.5f : 18, 0.8f, "head", kind == 3 ? 16.5f : 15, 0.5f, kFace);
    m.ring("chest", 15.5f, 1.6f, "chest", 12, 1.3f, cloth);
    for (const char* s : {"_l", "_r"}) {
        const float x = s[1] == 'l' ? 2.0f : -2.0f, lx = x / 2;
        m.ring((std::string("upperarm") + s).c_str(), 15, 0.4f, (std::string("upperarm") + s).c_str(), 12, 0.4f, cloth, "body", x);
        m.ring((std::string("forearm") + s).c_str(), 12, 0.4f, (std::string("forearm") + s).c_str(), 9, 0.3f, cloth, "body", x);
        m.ring((std::string("thigh") + s).c_str(), 9, 0.7f, (std::string("thigh") + s).c_str(), 5, 0.6f, legs, "body", lx);
        m.ring((std::string("shin") + s).c_str(), 5, 0.6f, (std::string("shin") + s).c_str(), 1, 0.4f, legs, "body", lx);
        m.ring((std::string("foot") + s).c_str(), 1, 0.4f, (std::string("foot") + s).c_str(), 0, 0.5f, legs, "body", lx);
    }
    m.ring("hips", 10 + low, 1.2f, "hips", 8.5f, 1.2f, legs);
    m.ring("chest", 12, 1.3f, "hips", 10.5f, 1.1f, cloth, "belt");
    if (kind == 0) {
        m.ring("hips", 10.5f, 1.4f, "hips", 7.5f, 1.5f, kCoat);
        m.ring("hips", 7.5f, 1.5f, "thigh_l", 7, 1.6f, kCoat, "belt");
        m.ring("hips", 10.2f, 1.5f, "hips", 9.9f, 1.5f, kStrap, "belt");
    }
    BodyOf b;
    b.im = m.im;
    std::string err;
    CHECK(buildRig(b.im, {}, kGameForwardZ, b.rig, err));
    return b;
}
// the triangles of a picture and region that go with the top
int tops(const BodyOf& b, int pic, const char* bone)
{
    const auto s = mixSlots({&b.im, &b.rig});
    const Make names(0);
    int n = 0;
    for (size_t t = 0; t < b.im.tris.size(); ++t)
        if (b.im.tris[t].mat == pic && b.im.skin->corners[t * 3].j[0] == names.bone(bone)) n += s[t] == kMixTop;
    return n;
}
MixedRig mix(const BodyOf& h, const BodyOf& t, const BodyOf& b, const MixShape& shape = {}, bool ok = true)
{
    const MixSource src[3] = {{&h.im, &h.rig}, {&t.im, &t.rig}, {&b.im, &b.rig}};
    MixedRig m;
    std::string err;
    CHECK_EQ(mixRigs(src, shape, {}, m, err), ok);
    return m;
}
// the lowest corner on the hips of the top's cloth that hangs from the chest (its belt)
float beltLow(const MixedRig& m)
{
    float y = 1e9f;
    const int hips = m.model.boneOfRole[kHips], chest = m.model.boneOfRole[kChest];
    for (size_t t = 0; t < m.model.corners.size() / 3; ++t) {
        bool onHips = false, onChest = false;
        for (size_t c = t * 3; c < t * 3 + 3; ++c) onHips |= m.model.fileBone[c] == hips, onChest |= m.model.fileBone[c] == chest;
        if (onHips && onChest)
            for (size_t c = t * 3; c < t * 3 + 3; ++c)
                if (m.model.fileBone[c] == hips) y = std::min(y, m.model.bind[c][1]);
    }
    return y;
}
}   // namespace

TEST(rigmix, a_coats_tails_go_with_the_top_its_trousers_with_the_bottom)
{
    const BodyOf coat = body(0);
    CHECK_EQ(tops(coat, kCoat, "hips"), 32);      // (its lower half and its hem; by part they would be the bottom's: 0)
    CHECK_EQ(tops(coat, kTrousers, "hips"), 0);
    CHECK_EQ(tops(coat, kTrousers, "thigh_l"), 0);
    CHECK_EQ(tops(coat, kStrap, "hips"), 16);     // (a strap on the coat)
    CHECK_EQ(tops(coat, kCoat, "chest"), 32);     // (the chest and the waist belt)
}

TEST(rigmix, a_skin_all_over_keeps_its_hips_with_the_legs)
{
    const BodyOf skin = body(2);
    CHECK_EQ(tops(skin, kSkinPic, "hips"), 0);
    CHECK_EQ(tops(skin, kSkinPic, "chest"), 32);
}

TEST(rigmix, a_mixed_rig_is_the_three_files_own_triangles)
{
    const BodyOf coat = body(0), shirt = body(1), skin = body(2);
    const MixedRig m = mix(skin, coat, shirt);
    CHECK_EQ(m.meshes, 3);
    CHECK_EQ(m.from.size(), m.model.corners.size());
    size_t sum = 0;
    for (const auto& d : m.draws) sum += d.count;
    CHECK_EQ(sum * 3, m.from.size());
    const BodyOf* file[3] = {&skin, &coat, &shirt};
    std::set<int> pics[3];
    for (int k = 0; k < 3; ++k)
        for (size_t c = size_t(m.firstTri[size_t(k)]) * 3; c < size_t(m.firstTri[size_t(k) + 1]) * 3; ++c) {
            CHECK(m.from[c] < file[k]->im.tris.size() * 3);
            pics[k].insert(file[k]->im.tris[m.from[c] / 3].mat);
        }
    CHECK(pics[0] == std::set<int>({kFace}));
    CHECK(pics[1] == std::set<int>({kCoat, kStrap}));
    CHECK(pics[2] == std::set<int>({kTrousers}));
    // one body whole: one mesh, all its triangles, nothing moved
    const MixedRig own = mix(coat, coat, coat);
    CHECK_EQ(own.meshes, 1);
    CHECK_EQ(own.from.size(), coat.im.tris.size() * 3);
    float worst = 0;
    for (size_t c = 0; c < own.from.size(); ++c)
        for (size_t i = 0; i < 3; ++i) worst = std::max(worst, std::fabs(own.model.bind[c][i] - coat.rig.bind[own.from[c]][i]));
    CHECK(worst < 1e-4f);
}

// a loop attachment (the Magician's worms: 40 files, one shown a tick) keeps its frames in a mixed rig: without them all
// its frames are drawn at once (the Character Creator, user 12-28)
TEST(rigmix, a_loop_attachment_shows_one_frame_in_a_mixed_rig)
{
    BodyOf coat = body(0);
    coat.im.skin->triLoop.assign(coat.im.tris.size(), 0);
    for (size_t t = 0; t < 4; ++t) coat.im.skin->triLoop[t] = 4u << 16 | uint32_t(t);
    const MixedRig m = mix(coat, coat, coat);
    std::vector<char> shown;
    hideLoopFrames(m.model, 0, shown);
    CHECK_EQ(int(std::count(shown.begin(), shown.end(), char(0))), 3);
}

TEST(rigmix, a_shirt_ends_inside_the_new_trousers)
{
    const BodyOf shirt = body(1), low = body(2, -0.4f);   // (trousers that begin at 9.6; the shirt's belt ends at 10.5)
    const float laid = beltLow(mix(shirt, shirt, low));
    CHECK(laid < 9.6f);
    CHECK(laid > 9.0f);
    MixShape keep;
    keep.keepBelt = true;
    CHECK(beltLow(mix(shirt, shirt, low, keep)) > 10.0f);   // (left as it is: the gap the rule closes)
    CHECK_NEAR(beltLow(mix(shirt, shirt, shirt)), 10.5f, 1e-3f);   // (his own trousers: untouched)
}

TEST(rigmix, only_one_family)
{
    const BodyOf shirt = body(1), longer = body(3), coat = body(0);
    CHECK(sameSkeleton(shirt.rig, coat.rig));
    CHECK(!sameSkeleton(shirt.rig, longer.rig));
    mix(shirt, longer, shirt, {}, false);
}

TEST(rigmix, wider_and_a_larger_head)
{
    const BodyOf shirt = body(1);
    MixShape s;
    s.build = 1.2f, s.head = 1.3f;
    const MixedRig a = mix(shirt, shirt, shirt), b = mix(shirt, shirt, shirt, s);
    float w[2] = {0, 0}, top[2] = {0, 0};
    for (int k = 0; k < 2; ++k)
        for (const auto& p : (k ? b : a).model.bind) w[k] = std::max(w[k], std::fabs(p[0])), top[k] = std::max(top[k], p[1]);
    CHECK_NEAR(w[1], w[0] * 1.2f, 1e-3f);
    CHECK_NEAR(top[1] - 16, (top[0] - 16) * 1.3f, 1e-3f);
}

TEST(rigmix, taller_stands_on_the_same_floor)
{
    const BodyOf shirt = body(1);
    std::vector<float> m;
    for (size_t b = 0; b < shirt.rig.bones.size(); ++b)
        for (float v : {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 5.0f, 7.0f, 3.0f}) m.push_back(v);
    auto at = [&](int role) {
        const int b = shirt.rig.boneOfRole[size_t(role)];
        return m[size_t(b) * 12 + 4] * shirt.rig.bones[size_t(b)].rest[1] + m[size_t(b) * 12 + 10];
    };
    const float foot = at(kFootL), head = at(kHead);
    growPose(shirt.rig, 1.1f, m);
    CHECK_NEAR(at(kFootL), foot, 1e-3f);
    CHECK_NEAR(at(kHead), foot + (head - foot) * 1.1f, 1e-3f);
}

TEST(packparts, a_file_keeps_the_parts_by_name_and_an_old_one_has_none)
{
    cm::Preset p;
    p.name = "Mixed";
    p.pack[cm::kSlotBody] = pp::idFromText("pack/models/one"), p.pack[cm::kSlotHead] = pp::idFromText("pack/models/two");
    p.pack[cm::kSlotTop] = pp::idFromText("PACK/models/One"), p.pack[cm::kSlotBottom] = 0x1234ABCDu;
    CHECK_EQ(p.pack[cm::kSlotBody], p.pack[cm::kSlotTop]);   // (the case does not matter)
    CHECK(p.pack[cm::kSlotHead] != p.pack[cm::kSlotTop]);
    cm::Preset q;
    CHECK(cm::parse(cm::write(p), q));
    CHECK(q == cm::sanitized(p));
    CHECK(q.packed() && !pp::usable(q));   // (no such pack here: the seat's own character)
    CHECK_EQ(q.pack[cm::kSlotBottom], 0x1234ABCDu);
    cm::Preset old;
    CHECK(cm::parse("[character]\nname = Old\nbody = 13\nhead = 2\ntop = 13\nbottom = 13\n", old));
    CHECK(!old.packed());
    CHECK(cm::write(old).find("pack_") == std::string::npos);
    for (const char* bad : {"", "nothing", "#12", "#zzzzzzzz"}) CHECK_EQ(pp::idFromText(bad), 0u);
}

TEST(rigmix, a_head_on_another_top_gets_a_neck_into_the_collar)
{
    // (the head's neck ends at 15, a unit under its joint; the sleeve goes on down into the chest)
    const BodyOf shirt = body(1), coat = body(0);
    const auto low = [](const MixedRig& m, size_t& n) {
        const int chest = m.model.boneOfRole[kChest], head = m.model.boneOfRole[kHead];
        float y = 1e9f;
        n = 0;
        for (size_t t = 0; t < m.model.corners.size() / 3; ++t) {
            bool a = false, b = false;
            for (size_t c = t * 3; c < t * 3 + 3; ++c) a |= m.model.fileBone[c] == head, b |= m.model.fileBone[c] == chest;
            if (!a || !b) continue;
            ++n;
            for (size_t c = t * 3; c < t * 3 + 3; ++c) y = std::min(y, m.model.bind[c][1]);
        }
        return y;
    };
    size_t n = 0;
    const MixedRig m = mix(shirt, coat, coat);
    CHECK(low(m, n) < 14.6f);
    CHECK_EQ(n, size_t(32));
    for (size_t c = 0; c < size_t(m.firstTri[1]) * 3; ++c) CHECK_EQ(shirt.im.tris[m.from[c] / 3].mat, int(kFace));   // (painted with the head's own picture)
    MixShape none;
    none.neck = false;
    low(mix(shirt, coat, coat, none), n);
    CHECK_EQ(n, size_t(0));   // (without it: nothing between the head and the collar)
    low(mix(coat, coat, shirt), n);
    CHECK_EQ(n, size_t(0));   // (his own head: as it is)
}

TEST(rigmix, the_neck_sleeve_stays_inside_the_hair)
{
    // a face mask (its skin in front only) and hair closing it behind, closer to the middle than the neck's edge
    BodyOf masked = body(1);
    masked.im.mats[kFace].creator = ImportMaterial::kSkin;
    std::vector<ImportModel::Tri> tris;
    std::vector<ImportSkin::Corner> corners;
    std::vector<std::string> nodes;
    const int head = Make(0).bone("head");
    for (size_t t = 0; t < masked.im.tris.size(); ++t) {
        const ImportModel::Tri& q = masked.im.tris[t];
        if (q.mat == kFace && q.p[0][2] + q.p[1][2] + q.p[2][2] < 0) continue;
        tris.push_back(q);
        nodes.push_back(masked.im.skin->triNode[t]);
        for (size_t c = 0; c < 3; ++c) corners.push_back(masked.im.skin->corners[t * 3 + c]);
    }
    masked.im.tris = tris, masked.im.skin->corners = corners, masked.im.skin->triNode = nodes;
    Make hair(0);
    hair.ring("head", 18, 0.3f, "head", 15.05f, 0.3f, kStrap);
    for (size_t t = 0; t < hair.im.tris.size(); ++t) {
        const ImportModel::Tri& q = hair.im.tris[t];
        if (q.p[0][2] + q.p[1][2] + q.p[2][2] >= 0) continue;
        masked.im.tris.push_back(q);
        masked.im.skin->triNode.push_back("body");
        for (size_t c = 0; c < 3; ++c) masked.im.skin->corners.push_back(hair.im.skin->corners[t * 3 + c]);
    }
    std::string err;
    CHECK(buildRig(masked.im, {}, kGameForwardZ, masked.rig, err));
    const BodyOf coat = body(0);
    const MixedRig m = mix(masked, coat, coat);
    const int chest = m.model.boneOfRole[kChest], top = m.model.boneOfRole[kHead];
    CHECK_EQ(top, head);
    float back = 0;   // (the sleeve's top behind: its corners on the head in a triangle with the chest)
    for (size_t t = 0; t < m.model.corners.size() / 3; ++t) {
        bool a = false, b = false;
        for (size_t c = t * 3; c < t * 3 + 3; ++c) a |= m.model.fileBone[c] == top, b |= m.model.fileBone[c] == chest;
        for (size_t c = t * 3; a && b && c < t * 3 + 3; ++c)
            if (m.model.fileBone[c] == top && m.model.bind[c][2] * kGameForwardZ < -0.01f) back = std::max(back, std::hypot(m.model.bind[c][0], m.model.bind[c][2]));
    }
    CHECK(back > 0.1f);
    CHECK(back < 0.3f);
}

TEST(rigmix, the_mix_stands_in_its_legs_own_clip)
{
    BodyOf coat = body(0), shirt = body(1);
    coat.im.skin->clips = {{"still_coat", 1.0f, {}}};
    shirt.im.skin->clips = {{"still_shirt", 2.0f, {}}};
    const MixedRig m = mix(coat, coat, shirt);
    CHECK(m.model.skin && m.model.skin->clips.size() == 1);
    CHECK(m.model.skin && !m.model.skin->clips.empty() && m.model.skin->clips[0].name == "still_shirt");
}

TEST(rigmix, the_shoes_never_take_the_bottom_color)
{
    BodyOf shirt = body(1);
    for (ImportMaterial& x : shirt.im.mats) x.creator = ImportMaterial::kCloth;
    const Make names(0);
    for (size_t t = 0; t < shirt.im.tris.size(); ++t)   // (the feet in a picture of their own)
        if (shirt.im.tris[t].mat == kTrousers && (shirt.im.skin->corners[t * 3].j[0] == names.bone("foot_l") || shirt.im.skin->corners[t * 3].j[0] == names.bone("foot_r")))
            shirt.im.tris[t].mat = kStrap;
    std::string err;
    CHECK(buildRig(shirt.im, {}, kGameForwardZ, shirt.rig, err));
    const MixedRig m = mix(shirt, shirt, shirt);
    int shoes = 0, legs = 0;
    for (const MixedRig::Draw& d : m.draws) {
        if (d.slot != kMixBottom) continue;
        (d.shoes ? shoes : legs) += int(d.count);
        cm::Preset p;
        p.tint[cm::kTintBottom] = 0x0000FF;
        uint8_t mode = 0, kind = 0;
        uint32_t skin = 0, other = 0;
        float a = 0, b = 0;
        pp::colors(p, d, mode, skin, other, kind, a, b);
        CHECK_EQ((mode & 2) != 0, !d.shoes);
    }
    CHECK_EQ(shoes, 32);
    CHECK(legs > 0);
}

// user 2027-01-01 (the Magicians: "color the horns ... veins, worms, blood, etc all seperately"): which picture is which, and the
// two new colors in the file and the share code
TEST(rigmix, a_magicians_areas)
{
    auto mat = [](const char* name, int creator, uint8_t r, uint8_t g) {
        ImportMaterial m;
        m.name = name, m.creator = int8_t(creator);
        auto im = std::make_shared<ReplImage>();
        im->width = im->height = 1, im->rgba = {r, g, g, 255};
        m.image = im;
        return m;
    };
    CHECK_EQ(magicianArea(mat("boss5_t19", ImportMaterial::kCloth, 90, 90), true), int(kAreaHorns));
    CHECK_EQ(magicianArea(mat("boss4_hod1_t21", ImportMaterial::kCloth, 90, 90), true), int(kAreaHorns));
    CHECK_EQ(magicianArea(mat("boss5_t2", ImportMaterial::kCloth, 90, 90), true), int(kAreaSkin));   // (his ears)
    CHECK_EQ(magicianArea(mat("boss5_t14", ImportMaterial::kTexels, 90, 90), false), int(kAreaScales));
    CHECK_EQ(magicianArea(mat("boss5_t8", ImportMaterial::kSkin, 90, 90), false), int(kAreaFlesh));
    CHECK_EQ(magicianArea(mat("hotd2_boss5_atlas", ImportMaterial::kKeep, 200, 90), false), int(kAreaWorms));
    CHECK_EQ(magicianArea(mat("hotd2_boss5_atlas", ImportMaterial::kKeep, 90, 90), false), int(kAreaVeins));
}

// user 2027-01-01: "amy's pantyhouse is being affected by skin color which should not happen"
TEST(rigmix, pantyhose_are_not_skin)
{
    const auto named = [](const char* name) { ImportMaterial m; m.name = name, m.creator = ImportMaterial::kSkin; return pantyhose(m); };
    for (const char* legs : {"player3_t2", "player3_t16", "hito_gal_t0", "hito_gal_t8", "hito_gal3_t12", "hito_galaa_t5", "hito_galjk_t13", "hito_baba_t15", "hito_babann_t7"}) CHECK(named(legs));
    for (const char* skin : {"player3_t1", "player3_t15", "player3_t18", "player3_t20", "player3_t22", "hito_gal_t3", "hito_galjkaa_t4", "player2_t2", "player3", ""}) CHECK(!named(skin));
}

TEST(packparts, a_magicians_veins_and_worms_are_kept)
{
    cm::Preset p;
    p.body = 11;
    for (int s = 0; s < cm::kSlots; ++s) p.part[s] = 11, p.pack[s] = 0x12345678u;
    for (const auto& [veins, worms] : {std::pair<int, int>{0x303840, 0xE8A818}, {-1, 0x010203}, {0xFFFFFF, -1}, {-1, -1}}) {
        p.tint[cm::kTintVeins] = veins, p.tint[cm::kTintWorms] = worms;
        const cm::Preset want = cm::sanitized(p);
        CHECK_EQ(want.tint[cm::kTintVeins], veins);
        cm::Preset file, code;
        const std::vector<uint8_t> w = cm::wire(p);
        CHECK(cm::parse(cm::write(p), file) && file.tint[cm::kTintVeins] == veins && file.tint[cm::kTintWorms] == worms);
        CHECK(cm::decode(w.data(), w.size(), code) && code.tint[cm::kTintVeins] == veins && code.tint[cm::kTintWorms] == worms && code.height == 100);
    }
    p.height = 110, p.tint[cm::kTintWorms] = 0x112233;
    CHECK_EQ(cm::sanitized(p).tint[cm::kTintWorms], -1);   // (not a character of colors only)
}

// user 2027-01-01 (Amy: "i dont want that stretching"): HOTD2's characters with shorter legs than HOTD1's keep their own size
TEST(rigmix, shorter_legs_are_not_stretched)
{
    RigModel amy;
    Fit f;
    f.k = 8.97f / 8.24f;
    CHECK_NEAR(ownHeight(amy, f), 1.0f, 1e-6f);   // (a file in units of its own: fitted to the body as before)
    amy.ownSize = true;
    CHECK_NEAR(ownHeight(amy, f) * f.k, 1.0f, 1e-5f);
    f.k = 1.0f;
    CHECK_NEAR(ownHeight(amy, f), 1.0f, 1e-6f);   // (the men)
    f.k = 1.5f;
    CHECK_NEAR(ownHeight(amy, f) * f.k, 1.0f, 1e-5f);   // (the little ones too)
    f.k = 0.74f;
    CHECK_NEAR(ownHeight(amy, f), 1.0f, 1e-6f);   // (the bosses, made smaller)
}

// user 2027-01-01 (the Magician: "his feet is not fully colored"): a boss without shoes: the feet are colored with the legs
TEST(rigmix, bare_feet_take_the_bottom_color)
{
    BodyOf claws = body(1);
    for (ImportMaterial& x : claws.im.mats) x.creator = ImportMaterial::kCloth;
    const Make names(0);
    for (size_t t = 0; t < claws.im.tris.size(); ++t)
        if (claws.im.tris[t].mat == kTrousers && (claws.im.skin->corners[t * 3].j[0] == names.bone("foot_l") || claws.im.skin->corners[t * 3].j[0] == names.bone("foot_r")))
            claws.im.tris[t].mat = kStrap;
    std::string err;
    CHECK(buildRig(claws.im, {}, kGameForwardZ, claws.rig, err));
    auto shoes = [&](bool bare) {
        MixShape s;
        s.bareFeet = bare;
        int n = 0;
        for (const MixedRig::Draw& d : mix(claws, claws, claws, s).draws) n += d.shoes ? int(d.count) : 0;
        return n;
    };
    CHECK_EQ(shoes(false), 32);
    CHECK_EQ(shoes(true), 0);
}

TEST(rigmix, trousers_stay_inside_a_coat)
{
    // (the coat hangs 1.4 to 1.5 from the hips; the other body's trousers are made wider than that)
    const BodyOf coat = body(0);
    BodyOf wide = body(1);
    for (ImportModel::Tri& t : wide.im.tris)
        if (t.mat == kTrousers)
            for (auto& p : t.p)
                if (p[1] > 8.4f && std::fabs(p[0]) < 1.3f) p[0] *= 1.6f, p[2] *= 1.6f;
    std::string err;
    CHECK(buildRig(wide.im, {}, kGameForwardZ, wide.rig, err));
    const auto widest = [](const MixedRig& m) {
        float r = 0;
        for (const auto& d : m.draws)
            if (d.slot == kMixBottom)
                for (size_t c = (m.firstTri[size_t(d.mesh)] + d.first) * 3; c < (m.firstTri[size_t(d.mesh)] + d.first + d.count) * 3; ++c)
                    if (const V3& p = m.model.bind[c]; p[1] > 8.4f && p[1] < 10.4f && m.model.fileBone[c] == m.model.boneOfRole[kHips]) r = std::max(r, std::hypot(p[0], p[2]));
        return r;
    };
    CHECK(widest(mix(coat, coat, wide)) < 1.5f);
    CHECK(widest(mix(wide, wide, wide)) > 1.8f);   // (on their own body: as wide as they are)
}

TEST(packparts, a_color_goes_where_the_picture_says)
{
    rig::MixedRig::Draw d;
    cm::Preset p;
    p.tint[cm::kTintSkin] = 0x112233, p.tint[cm::kTintTop] = 0x445566, p.tint[cm::kTintHair] = 0x778899;
    uint8_t mode = 9, kind = 0;
    uint32_t skin = 0, other = 0;
    float a = 0, b = 0;
    auto of = [&](int slot, int tag) {
        d.slot = slot, d.tag = tag;
        pp::colors(p, d, mode, skin, other, kind, a, b);
        return int(mode);
    };
    CHECK_EQ(of(rig::kMixTop, ImportMaterial::kKeep), 0);      // (glasses, a buckle: never)
    CHECK_EQ(of(rig::kMixTop, ImportMaterial::kSkin), 1);
    CHECK_EQ(of(rig::kMixTop, ImportMaterial::kCloth), 2);
    CHECK_EQ(other, 0x445566u);
    CHECK_EQ(of(rig::kMixHead, ImportMaterial::kTexels), 3);
    CHECK_EQ(other, 0x778899u);                                 // (a head's other texels: its hair)
    CHECK_EQ(of(rig::kMixBottom, ImportMaterial::kCloth), 0);   // (none chosen)
    CHECK_EQ(int(kind & 7), int(cm::kPartPack));
}

TEST(packparts, a_jackets_lower_half_takes_the_top_color)
{
    // (the hips' picture: a quarter trousers, the rest the jacket's lower half (alpha 251); user 12-23: Rogan's suit took the Bottom color)
    BodyOf suit = body(1);
    ReplImage px{2, 2, {40, 40, 40, 255, 200, 200, 200, 251, 200, 200, 200, 251, 200, 200, 200, 251}};
    suit.im.mats[kTrousers].image = std::make_shared<ReplImage>(px);
    suit.im.mats[kTrousers].creator = ImportMaterial::kTexels;
    cm::Preset p;
    p.tint[cm::kTintTop] = 0xC02020, p.tint[cm::kTintBottom] = 0x2030C0;
    const MixedRig m = mix(suit, suit, suit);
    int seen = 0;
    for (const auto& d : m.draws) {
        uint8_t mode, kind;
        uint32_t skin, other;
        int third;
        float a, b, c;
        pp::colors(p, d, mode, skin, other, kind, a, b, third, c);
        if (d.slot != kMixBottom || d.tag != ImportMaterial::kTexels) {
            CHECK_EQ(third, -1);
            continue;
        }
        ++seen;
        CHECK_EQ(other, 0x2030C0u);
        CHECK_EQ(third, 0xC02020);
        CHECK_NEAR(b, 40 / 255.0f, 0.01f);   // (each half by its own typical tone)
        CHECK_NEAR(c, 200 / 255.0f, 0.01f);
        p.tint[cm::kTintBottom] = -1;        // (only the Top chosen: the jacket still takes it)
        pp::colors(p, d, mode, skin, other, kind, a, b, third, c);
        CHECK(mode != 0 && (mode & 2) == 0 && third == 0xC02020);
        p.tint[cm::kTintBottom] = 0x2030C0;
    }
    CHECK(seen > 0);
}

TEST(rigmix, a_head_of_its_bodys_own_material_has_no_hair)
{
    // (user 2026-12-29: "some hotd2 creatures don't have hair": the metal man is one picture from head to foot)
    BodyOf metal = body(1), man = body(1);
    for (auto& t : metal.im.tris)
        if (t.mat == kFace) t.mat = kCoat;
    for (BodyOf* b : {&metal, &man})
        for (int pic : {kFace, kCoat}) b->im.mats[size_t(pic)].creator = ImportMaterial::kCloth;
    const auto hair = [](const MixedRig& m) {
        int n = 0;
        for (const auto& d : m.draws) n += d.slot == kMixHead && d.tag == ImportMaterial::kCloth ? 1 : 0;
        return n;
    };
    CHECK_EQ(hair(mix(metal, metal, metal)), 0);
    CHECK_EQ(hair(mix(metal, man, man)), 0);
    CHECK_EQ(hair(mix(man, man, man)), 1);   // (a picture of the head's alone: its hair)
}

TEST(charmaker, the_trousers_under_a_jacket_take_the_bottom_color)
{
    cm::Preset p;
    p.body = 17;
    const auto with = [&](int top, int bottom, int tint) {
        for (int& s : p.part) s = top;
        p.part[cm::kSlotBottom] = bottom, p.tint[cm::kTintBottom] = tint;
        return cm::hemColor(p, 9, false);
    };
    for (int t : {2, 13, 14, 15, 60}) {
        CHECK_EQ(with(t, t, 0x2030C0), 0x2030C0);
        CHECK_EQ(with(t, t, -1), -2);                                   // (his own trousers: as painted)
        CHECK_EQ(with(t, 17, -1), cm::ownColor(17, cm::kTintBottom, false));   // (under another's: those trousers' color)
        CHECK_EQ(cm::hemColor(p, 8, false), -1);                        // (only the hips)
    }
    for (int t : {17, 34, 23}) CHECK_EQ(with(t, t, 0x2030C0), -1);      // (a lab coat, a skirt: none)
}

TEST(packparts, codes_and_online_bytes)
{
    cm::Preset p;
    p.name = "Mixed", p.height = 110, p.tint[cm::kTintTop] = 0x102030;
    for (int s = 0; s < cm::kSlots; ++s) p.pack[s] = 0x01020304u * uint32_t(s + 1);
    p.pack[cm::kSlotBody] = p.pack[cm::kSlotTop];
    p = cm::sanitized(p);
    const std::vector<uint8_t> b = cm::wire(p);
    CHECK_EQ(b.size(), size_t(cm::kWirePackBytes));
    cm::Preset q;
    CHECK(cm::decode(b.data(), b.size(), q) && q == p);
    const std::string code = cm::shareCode(p);
    CHECK(code.rfind("HOTD-C2-", 0) == 0 && code.size() <= size_t(cm::kMaxCodeChars));
    CHECK(cm::fromShareCode(code, q) && q == p);
    // an old character: the same bytes and code as before
    cm::Preset old;
    old.name = "Old";
    uint8_t was[cm::kWireBytes];
    cm::encode(old, was);
    CHECK(cm::wire(old) == std::vector<uint8_t>(was, was + cm::kWireBytes));
    CHECK(cm::shareCode(old).rfind("HOTD-C1-", 0) == 0);
    CHECK(cm::fromShareCode(cm::shareCode(old), q) && q == old && !q.packed());
    // every other length, version or a missing part is refused
    for (size_t n = 0; n <= b.size() + 4; ++n) {
        std::vector<uint8_t> c = b;
        c.resize(n);
        if (n != b.size()) CHECK(!cm::decode(c.data(), n, q));
    }
    for (int at : {0, 1}) {
        std::vector<uint8_t> c = b;
        c[size_t(at)] = 250;
        CHECK(!cm::decode(c.data(), c.size(), q));
    }
    std::vector<uint8_t> none = b;
    std::fill(none.begin() + cm::kWireBytes + 4, none.begin() + cm::kWireBytes + 8, uint8_t(0));
    CHECK(!cm::decode(none.data(), none.size(), q));
    std::vector<uint8_t> wild = b;   // (sizes and the name: brought back into their limits)
    wild[5] = wild[6] = wild[7] = 255, wild[25] = 200;
    CHECK(cm::decode(wild.data(), wild.size(), q) && q.height == cm::kHeightMax && q.build == cm::kBuildMax && q.head == cm::kHeadMax && q.name.find(char(200)) == std::string::npos);
    std::string bad = code;
    bad[20] = bad[20] == 'A' ? 'B' : 'A';
    CHECK(!cm::fromShareCode(bad, q));
    CHECK(!cm::fromShareCode("HOTD-C1-" + code.substr(8), q));
}

TEST(rigmix, legs_under_a_coat_are_no_thicker_than_its_own)
{
    // (the coat's own thighs are 0.7 round their joint; the other body's 0.9, still inside the coat at the knee's side: seated they would come through)
    const BodyOf coat = body(0);
    BodyOf thick = body(1);
    for (size_t t = 0; t < thick.im.tris.size(); ++t)
        for (int k = 0; k < 3; ++k)
            if (float* p = thick.im.tris[t].p[k]; thick.im.tris[t].mat == kTrousers && p[1] == 9.0f) {
                const float x = p[0] > 0 ? 1.0f : -1.0f;
                p[0] = x + (p[0] - x) * 0.9f / 0.7f, p[2] *= 0.9f / 0.7f;
            }
    std::string err;
    CHECK(buildRig(thick.im, {}, kGameForwardZ, thick.rig, err));
    const auto thigh = [](const MixedRig& m) {
        float r = 0;
        for (const auto& d : m.draws)
            if (d.slot == kMixBottom)
                for (size_t c = (m.firstTri[size_t(d.mesh)] + d.first) * 3; c < (m.firstTri[size_t(d.mesh)] + d.first + d.count) * 3; ++c)
                    if (const V3& p = m.model.bind[c]; m.model.fileBone[c] == m.model.boneOfRole[kThighL] && p[1] > 8.9f) r = std::max(r, std::hypot(p[0] - m.model.bones[size_t(m.model.boneOfRole[kThighL])].rest[0], p[2]));
        return r;
    };
    CHECK(thigh(mix(coat, coat, thick)) < 0.72f);
    CHECK_NEAR(thigh(mix(thick, thick, thick)), 0.9f, 1e-3f);        // (on their own body: as they are)
    const BodyOf shirt = body(2);
    CHECK_NEAR(thigh(mix(shirt, shirt, thick)), 0.9f, 1e-3f);        // (no coat over them: as they are)
}

TEST(rigmix, a_leg_is_compared_from_the_hips)
{
    // (one file has the thigh's joint half a unit higher; the hips and the feet are at the same places)
    const BodyOf shirt = body(1);
    BodyOf high = body(1), tall = body(1);
    high.rig.bones[size_t(high.rig.boneOfRole[kThighL])].rest[1] += 0.5f;
    CHECK(sameSkeleton(shirt.rig, high.rig));
    tall.rig.bones[size_t(tall.rig.boneOfRole[kFootL])].rest[1] -= 1.0f;
    CHECK(!sameSkeleton(shirt.rig, tall.rig));   // (a leg a ninth longer: another family)
}

TEST(packparts, a_bottom_names_the_tops_it_does_not_go_with)
{
    namespace fs = std::filesystem;
    const fs::path root = test::tempDir("creator_not"), mod = root / "m";
    fs::create_directories(mod / "rig");
    std::string err;
    for (const char* n : {"One", "two", "three"}) CHECK(writeTestRig((mod / "rig" / (std::string(n) + ".gltf")).string(), TestRigOptions{}, err));
    std::ofstream(mod / "mod.ini") << "[mod]\nname = M\n\n[character]\nname = One\nrig = rig/One.gltf\ncreator = male\n\n"
                                      "[character]\nname = Two\nrig = rig/two.gltf\ncreator = male\ncreator_not = ONE, other\n\n"
                                      "[character]\nname = Three\nrig = rig/three.gltf\ncreator = male, own bottom\n";
    game::modchars::load(findModPacks({root.string()}));
    if (CHECK_EQ(game::modchars::list().size(), size_t(3))) {
        CHECK(!pp::pairWorks(0, 1));   // (named, in any case)
        CHECK(pp::pairWorks(1, 0));    // (the other way round: not said)
        CHECK(pp::pairWorks(1, 1) && pp::pairWorks(0, 0));
        CHECK(!pp::pairWorks(2, 0) && pp::pairWorks(2, 2));   // (a top with its own bottom only)
        CHECK(pp::pairWorks(0, 2));
    }
    game::modchars::load({});
}
