// A rig of three (rig_mix.h)
#include "assets/rig_mix.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace hotd::rig {

// by the picture (the add-on names its materials <body>_t<picture>; a loop's own file: hotd2_<body>_atlas, pink worms, grey veins)
int magicianArea(const ImportMaterial& m, bool head)
{
    if (!m.image) return kAreaNone;   // (the black gaps)
    if (m.name.find("_atlas") != std::string::npos) {
        double r = 0, g = 0;
        for (size_t i = 0; i + 3 < m.image->rgba.size(); i += 4)
            if (m.image->rgba[i + 3] >= 128) r += m.image->rgba[i], g += m.image->rgba[i + 1];
        return r > 1.3 * g ? kAreaWorms : kAreaVeins;
    }
    auto is = [&](const char* body, std::initializer_list<int> pictures) {
        for (int p : pictures)
            if (m.name == std::string(body) + "_t" + std::to_string(p)) return true;
        return false;
    };
    if (is("boss5", {19}) || is("boss4_hod1", {20, 21})) return kAreaHorns;
    if (head) return kAreaSkin;
    return m.creator == ImportMaterial::kSkin || is("boss5", {0}) ? kAreaFlesh : kAreaScales;
}

// HOTD2's women all wear pantyhose, painted on their legs' own pictures (the add-on counts them as skin)
bool pantyhose(const ImportMaterial& m)
{
    static const std::map<std::string, std::vector<int>> worn = {
        {"player3", {2, 16}}, {"hito_gal", {0, 1, 8}}, {"hito_gal3", {10, 11, 12}}, {"hito_galaa", {5, 8}},
        {"hito_galjk", {10, 11, 13}}, {"hito_baba", {14, 15}}, {"hito_babann", {7, 8}}};
    const size_t at = m.name.rfind("_t");
    const auto it = at == std::string::npos ? worn.end() : worn.find(m.name.substr(0, at));
    return it != worn.end() && std::any_of(it->second.begin(), it->second.end(), [&](int p) { return m.name.substr(at) == "_t" + std::to_string(p); });
}

namespace {
constexpr float kPi = 3.14159265f;
V3 sub(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
float len(const V3& a) { return std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); }

// a rigid (or scaled) transform, column-major as the file's
struct Mat4 {
    float m[16];
    V3 at(const V3& p) const { return {m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12], m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13], m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14]}; }
    V3 turn(const V3& p) const { return {m[0] * p[0] + m[4] * p[1] + m[8] * p[2], m[1] * p[0] + m[5] * p[1] + m[9] * p[2], m[2] * p[0] + m[6] * p[1] + m[10] * p[2]}; }
};
Mat4 mat(const float* m)
{
    Mat4 r;
    std::copy(m, m + 16, r.m);
    return r;
}
Mat4 mul(const Mat4& a, const Mat4& b)
{
    Mat4 r{};
    for (int c = 0; c < 4; ++c)
        for (int i = 0; i < 4; ++i)
            for (int k = 0; k < 4; ++k) r.m[c * 4 + i] += a.m[k * 4 + i] * b.m[c * 4 + k];
    return r;
}
Mat4 inverse(const Mat4& a)   // (affine)
{
    const float* m = a.m;
    const float d = m[0] * (m[5] * m[10] - m[9] * m[6]) - m[4] * (m[1] * m[10] - m[9] * m[2]) + m[8] * (m[1] * m[6] - m[5] * m[2]);
    const float q = std::abs(d) > 1e-20f ? 1 / d : 0;
    Mat4 r{};
    r.m[0] = (m[5] * m[10] - m[9] * m[6]) * q, r.m[4] = (m[8] * m[6] - m[4] * m[10]) * q, r.m[8] = (m[4] * m[9] - m[8] * m[5]) * q;
    r.m[1] = (m[9] * m[2] - m[1] * m[10]) * q, r.m[5] = (m[0] * m[10] - m[8] * m[2]) * q, r.m[9] = (m[8] * m[1] - m[0] * m[9]) * q;
    r.m[2] = (m[1] * m[6] - m[5] * m[2]) * q, r.m[6] = (m[4] * m[2] - m[0] * m[6]) * q, r.m[10] = (m[0] * m[5] - m[4] * m[1]) * q;
    const V3 t = r.turn({m[12], m[13], m[14]});
    r.m[12] = -t[0], r.m[13] = -t[1], r.m[14] = -t[2], r.m[15] = 1;
    return r;
}

int slotOfRegion(int role)
{
    switch (role) {
    case kNeck: case kHead: return kMixHead;
    case kHips: case kThighL: case kShinL: case kFootL: case kToeL: case kThighR: case kShinR: case kFootR: case kToeR: return kMixBottom;
    default: return kMixTop;
    }
}
int mostOn(const ImportSkin::Corner& c)
{
    int best = 0;
    for (int k = 1; k < 4; ++k)
        if (c.w[k] > c.w[best]) best = k;
    return c.j[best];
}

// what each triangle of a file is made of
struct Pieces {
    std::vector<std::array<int, 3>> region;   // per corner (the file's order)
    std::vector<char> spans, body;            // corners on several parts; a plain triangle of the body (no wound, no held gun)
    std::vector<const void*> picture;
    bool all(size_t t, int r) const { return region[t][0] == r && region[t][1] == r && region[t][2] == r; }
    bool any(size_t t, int r) const { return region[t][0] == r || region[t][1] == r || region[t][2] == r; }
};
Pieces piecesOf(const MixSource& s)
{
    Pieces p;
    const size_t n = s.im->tris.size();
    p.region.resize(n), p.spans.assign(n, 0), p.body.assign(n, 1), p.picture.assign(n, nullptr);
    for (size_t t = 0; t < n; ++t) {
        for (int k = 0; k < 3; ++k) {
            const int j = mostOn(s.im->skin->corners[t * 3 + size_t(k)]);
            p.region[t][size_t(k)] = size_t(j) < s.rig->boneRegion.size() ? s.rig->boneRegion[size_t(j)] : int(kNoRole);
        }
        p.spans[t] = !p.all(t, p.region[t][0]);
        p.body[t] = s.rig->triVariant[t] < 0 && !(t < s.rig->triHeld.size() && s.rig->triHeld[t]);
        const int m = s.im->tris[t].mat;
        if (m >= 0 && size_t(m) < s.im->mats.size()) {
            const ImportMaterial& im = s.im->mats[size_t(m)];
            p.picture[t] = im.image ? static_cast<const void*>(im.image.get()) : &im;
        }
    }
    return p;
}

std::vector<int8_t> slotsOf(const MixSource& s, const Pieces& p)
{
    const size_t n = p.region.size();
    std::vector<int8_t> out(n, int8_t(kMixTop));
    auto thigh = [&](size_t t) { return p.any(t, kThighL) || p.any(t, kThighR); };
    auto between = [&](size_t t) { return p.spans[t] || (t < s.im->skin->triNode.size() && s.im->skin->triNode[t] == "belt"); };
    std::set<const void*> chest, legs, hem;
    for (size_t t = 0; t < n; ++t) {
        if (!p.body[t]) continue;
        if (between(t)) {
            if (thigh(t)) hem.insert(p.picture[t]);
        } else if (p.all(t, kChest)) chest.insert(p.picture[t]);
        else if (p.all(t, kThighL) || p.all(t, kThighR) || p.all(t, kShinL) || p.all(t, kShinR)) legs.insert(p.picture[t]);
    }
    // one picture all over (a skin): the hips stay with the legs
    bool one = false, plainHips = false;
    for (size_t t = 0; t < n; ++t)
        if (p.body[t] && ((!between(t) && p.all(t, kHips)) || (between(t) && !p.any(t, kChest)))) {
            if (!between(t)) plainHips = true;
            if (!chest.count(p.picture[t])) one = false, plainHips = false, t = n;   // (cloth of its own: no)
            else one = true;
        }
    one = one && plainHips;
    bool coat = false;   // cloth of the chest's hanging on the hips
    for (size_t t = 0; t < n; ++t) {
        const int r = slotOfRegion(p.region[t][0]);
        if (!p.body[t] || (!between(t) && r != kMixBottom)) {
            out[t] = int8_t(p.any(t, kChest) ? int(kMixTop) : r);
            continue;
        }
        const bool low = between(t) || p.all(t, kHips) || thigh(t);
        bool top = low && chest.count(p.picture[t]) != 0;
        if (one) top = top && between(t) && p.any(t, kChest);
        coat = coat || (top && p.any(t, kHips) && !p.any(t, kChest));
        if (between(t) && (p.any(t, kChest) || slotOfRegion(p.region[t][0]) == kMixTop)) top = true;
        if (between(t) && r == kMixHead) { out[t] = int8_t(kMixHead); continue; }
        out[t] = int8_t(top ? kMixTop : kMixBottom);
    }
    if (coat)   // a strap on it: a picture neither the chest nor the legs nor a hem wears
        for (size_t t = 0; t < n; ++t)
            if (p.body[t] && between(t) && p.all(t, kHips) && !chest.count(p.picture[t]) && !legs.count(p.picture[t]) && !hem.count(p.picture[t])) out[t] = int8_t(kMixTop);
    return out;
}

// a waistband from above: per direction round the hips its height and half width (from the hips' joint)
constexpr int kRim = 24;
struct Rim { bool ok = false; float y[kRim] = {}, r[kRim] = {}; };
float around(float x, float z)
{
    const float a = std::atan2(x, z) / (2 * kPi) * float(kRim);
    return a < 0 ? a + float(kRim) : a;
}
Rim waistband(const std::vector<std::array<V3, 3>>& tris)
{
    Rim m;
    std::vector<V3> pts;
    for (const auto& t : tris)
        for (int i = 0; i <= 12; ++i)
            for (int j = 0; i + j <= 12; ++j) {
                const float a = float(i) / 12, b = float(j) / 12, c = 1 - a - b;
                V3 p;
                for (size_t k = 0; k < 3; ++k) p[k] = t[0][k] * a + t[1][k] * b + t[2][k] * c;
                if (std::hypot(p[0], p[2]) > 1e-3f) pts.push_back(p);
            }
    if (pts.empty()) return m;
    float wide = 0;
    for (const V3& p : pts) wide = std::max(wide, std::hypot(p[0], p[2]));
    for (int i = 0; i < kRim; ++i)
        for (float w = 0.5f; w < float(kRim); w *= 1.5f) {
            float y = -1e30f, r = 0;
            auto in = [&](const V3& p) {
                float d = std::fabs(around(p[0], p[2]) - float(i));
                return std::min(d, float(kRim) - d) < w && std::hypot(p[0], p[2]) > 0.2f * wide;
            };
            for (const V3& p : pts)
                if (in(p)) y = std::max(y, p[1]);
            if (y < -1e29f) continue;
            for (const V3& p : pts)
                if (in(p) && p[1] > y - 0.05f * wide) r = std::max(r, std::hypot(p[0], p[2]));
            m.y[i] = y, m.r[i] = r;
            break;
        }
    m.ok = true;
    return m;
}
// a draw's own colors: of its pictures' skin / other texels (each picture by the area it covers) the median brightness, and the mean
// color of the texels near it
void typical(const ImportModel& im, const std::map<int, double>& mats, int tag, MixedRig::Draw& d)
{
    struct Bin { double n = 0, c[3] = {0, 0, 0}; };
    std::vector<Bin> bins[3] = {std::vector<Bin>(256), std::vector<Bin>(256), std::vector<Bin>(256)};
    double all[3] = {0, 0, 0};
    for (const auto& [m, area] : mats) {
        if (m < 0 || !im.mats[size_t(m)].image) continue;
        const std::vector<uint8_t>& px = im.mats[size_t(m)].image->rgba;
        const double w = area / double(std::max<size_t>(1, px.size() / 4));
        for (size_t i = 0; i + 3 < px.size(); i += 4) {
            if (px[i + 3] < 128) continue;
            const int k = tag == ImportMaterial::kSkin || (tag == ImportMaterial::kTexels && px[i + 3] == 254) ? 0 : tag == ImportMaterial::kTexels && px[i + 3] != 255 && px[i + 3] != 250 ? (px[i + 3] == 251 ? 2 : -1) : 1;
            if (k < 0) continue;
            Bin& b = bins[k][size_t((px[i] * 299 + px[i + 1] * 587 + px[i + 2] * 114) / 1000)];
            b.n += w, all[k] += w;
            for (int c = 0; c < 3; ++c) b.c[c] += w * px[i + size_t(c)];
        }
    }
    for (int k = 0; k < 3; ++k) {
        d.area[k] = all[k];
        if (all[k] <= 0) continue;
        double at = 0;
        int mid = 0;
        for (; mid < 255 && (at += bins[k][size_t(mid)].n) < all[k] / 2; ++mid) {}
        d.ref[k] = std::max(0.01f, float(mid) / 255.0f);
        Bin s;
        for (int i = std::max(0, mid - 12); i <= std::min(255, mid + 12); ++i) {
            s.n += bins[k][size_t(i)].n;
            for (int c = 0; c < 3; ++c) s.c[c] += bins[k][size_t(i)].c[c];
        }
        if (s.n > 0) d.own[k] = int(s.c[0] / s.n) << 16 | int(s.c[1] / s.n) << 8 | int(s.c[2] / s.n);
    }
}
}   // namespace

std::vector<int8_t> mixSlots(const MixSource& s)
{
    return s.im && s.rig && s.im->skin ? slotsOf(s, piecesOf(s)) : std::vector<int8_t>();
}

bool sameSkeleton(const RigModel& a, const RigModel& b)
{
    if (a.bones.size() != b.bones.size() || a.bones.empty()) return false;
    for (size_t i = 0; i < a.bones.size(); ++i)
        if (a.bones[i].name != b.bones[i].name || a.bones[i].parent != b.bones[i].parent || a.bones[i].role != b.bones[i].role) return false;
    auto way = [](const RigModel& m, int from, int to, V3& v) {
        const int i = m.boneOfRole[size_t(from)], j = m.boneOfRole[size_t(to)];
        if (i < 0 || j < 0) return false;
        v = sub(m.bones[size_t(j)].rest, m.bones[size_t(i)].rest);
        return true;
    };
    const int pairs[][2] = {{kHips, kHead}, {kHips, kFootL}, {kHips, kFootR}, {kUpperArmL, kHandL}, {kUpperArmR, kHandR}};
    for (const auto& q : pairs) {
        V3 u, v;
        if (!way(a, q[0], q[1], u) || !way(b, q[0], q[1], v)) return false;
        const float lu = len(u), lv = len(v), dot = u[0] * v[0] + u[1] * v[1] + u[2] * v[2];
        if (dot < 0.985f * lu * lv) return false;   // (10 degrees)
        const bool arm = q[0] == kUpperArmL || q[0] == kUpperArmR;   // (the arms come whole with the top)
        if (!arm && std::fabs(lu - lv) > 0.05f * std::max(lu, lv)) return false;
    }
    return true;
}

bool mixRigs(const MixSource src[kMixSlots], const MixShape& shape, const RigOptions& opt, MixedRig& out, std::string& err)
{
    out = MixedRig{};
    for (int s = 0; s < kMixSlots; ++s) {
        if (!src[s].im || !src[s].rig || !src[s].im->skin) { err = "no rig"; return false; }
        if (!sameSkeleton(*src[0].rig, *src[s].rig)) { err = "another skeleton"; return false; }
        out.meshOf[s] = -1;
        for (int q = 0; q < s && out.meshOf[s] < 0; ++q)
            if (src[q].rig == src[s].rig) out.meshOf[s] = out.meshOf[q];
        if (out.meshOf[s] < 0) out.slotOf[out.meshes] = s, out.meshOf[s] = out.meshes++;
    }
    // the skeleton: each joint where its own slot's body has it on its parent (the head: where the top's neck ends)
    const RigModel& r0 = *src[0].rig;
    const size_t n = r0.bones.size();
    auto ownerOf = [&](size_t j) {
        const int s = slotOfRegion(r0.boneRegion[j]), p = r0.bones[j].parent;
        return s == kMixHead && (p < 0 || slotOfRegion(r0.boneRegion[size_t(p)]) != kMixHead) ? int(kMixTop) : r0.boneRegion[j] == kNoRole ? int(kMixBottom) : s;
    };
    std::vector<Mat4> rest(n), back[kMixSlots];
    for (int s = 0; s < kMixSlots; ++s)
        for (size_t j = 0; j < n; ++j) back[s].push_back(inverse(mat(src[s].im->skin->joints[j].rest)));
    for (int b : r0.order) {
        const size_t j = size_t(b), o = size_t(ownerOf(j));
        const Mat4 own = mat(src[o].im->skin->joints[j].rest);
        const int p = r0.bones[j].parent;
        rest[j] = p < 0 ? own : mul(rest[size_t(p)], mul(back[o][size_t(p)], own));
    }
    ImportModel im;
    auto skin = std::make_shared<ImportSkin>();
    skin->joints = src[kMixBottom].im->skin->joints;
    skin->clips = src[kMixBottom].im->skin->clips;   // (the legs' own: a standing idle fits them)
    for (size_t j = 0; j < n; ++j) std::copy(rest[j].m, rest[j].m + 16, skin->joints[j].rest);
    for (ImportSkin::Joint& j : skin->joints) {   // (their nodes' own way on the parent, for a clip)
        if (j.parent < 0) std::copy(j.rest, j.rest + 16, j.local);
        else {
            const Mat4 l = mul(inverse(mat(skin->joints[size_t(j.parent)].rest)), mat(j.rest));
            std::copy(l.m, l.m + 16, j.local);
        }
    }
    const int hips = r0.boneOfRole[kHips], head = r0.boneOfRole[kHead];
    if (hips < 0 || head < 0) { err = "no hips or head"; return false; }

    // the waist: the top's belt laid into another body's trousers
    Pieces pieces[kMixSlots];
    std::vector<int8_t> slots[kMixSlots];
    for (int s = 0; s < kMixSlots; ++s) pieces[s] = piecesOf(src[s]), slots[s] = slotsOf(src[s], pieces[s]);
    // a head in the material its body is made of (a metal man's) has no hair: the hair color stays off it (user 2026-12-29)
    std::map<int, int> onHead;   // (material: its triangles on the head less the others)
    for (size_t t = 0; t < slots[kMixHead].size(); ++t) onHead[src[kMixHead].im->tris[t].mat] += slots[kMixHead][t] == kMixHead ? 1 : -1;
    const auto headTag = [&](int m) {
        const int tag = m >= 0 ? int(src[kMixHead].im->mats[size_t(m)].creator) : int(ImportMaterial::kKeep);
        return tag == ImportMaterial::kCloth && onHead[m] < 0 ? int(ImportMaterial::kKeep) : tag;
    };
    const Pieces& pt = pieces[kMixTop];
    const bool other = out.meshOf[kMixTop] != out.meshOf[kMixBottom] && !shape.keepBelt;
    auto inJoint = [&](int s, size_t t, int k, int joint) {
        const float* p = src[s].im->tris[t].p[k];
        const float* h = src[s].im->skin->joints[size_t(joint)].rest;
        return V3{p[0] - h[12], p[1] - h[13], p[2] - h[14]};
    };
    auto inHips = [&](int s, size_t t, int k) { return inJoint(s, t, k, hips); };
    auto waistBelt = [&](size_t t) { return pt.body[t] && slots[kMixTop][t] == kMixTop && pt.any(t, kChest) && pt.any(t, kHips); };
    Rim rim;
    bool ownCloth = false;   // the top has cloth of its own on the hips: the laid belt is a lining under it
    if (other) {
        std::vector<std::array<V3, 3>> band;
        const Pieces& pb = pieces[kMixBottom];
        for (size_t t = 0; t < pb.region.size(); ++t)
            if (pb.body[t] && slots[kMixBottom][t] == kMixBottom && pb.all(t, kHips)) band.push_back({inHips(kMixBottom, t, 0), inHips(kMixBottom, t, 1), inHips(kMixBottom, t, 2)});
        if (band.empty())   // (a skirt whose waist hangs between the hips and the thighs)
            for (size_t t = 0; t < pb.region.size(); ++t)
                if (pb.body[t] && slots[kMixBottom][t] == kMixBottom && pb.any(t, kHips)) band.push_back({inHips(kMixBottom, t, 0), inHips(kMixBottom, t, 1), inHips(kMixBottom, t, 2)});
        rim = waistband(band);
    }
    for (size_t t = 0; t < pt.region.size(); ++t) ownCloth = ownCloth || (pt.body[t] && slots[kMixTop][t] == kMixTop && pt.all(t, kHips));
    // the top's cloth over the hips (a coat), as it stands: another body's trousers stay inside it
    std::vector<std::array<V3, 3>> coat;
    if (ownCloth && out.meshOf[kMixTop] != out.meshOf[kMixBottom])
        for (size_t t = 0; t < pt.region.size(); ++t)
            if (pt.body[t] && slots[kMixTop][t] == kMixTop && !pt.any(t, kChest) && (pt.any(t, kHips) || pt.any(t, kThighL) || pt.any(t, kThighR)))
                coat.push_back({inHips(kMixTop, t, 0), inHips(kMixTop, t, 1), inHips(kMixTop, t, 2)});
    // how far out it is at this height, that way round the hips (-1: it does not hang there)
    auto outTo = [](const std::vector<std::array<V3, 3>>& cloth, float dx, float dz, float y, bool farthest) {
        float out2 = -1;
        for (const auto& t : cloth) {   // (the way out from the axis: o + s * (dx, 0, dz))
            const V3 e1 = sub(t[1], t[0]), e2 = sub(t[2], t[0]);
            const V3 p{-dz * e2[1], dz * e2[0] - dx * e2[2], dx * e2[1]};   // (d x e2)
            const float d = e1[0] * p[0] + e1[1] * p[1] + e1[2] * p[2];
            if (std::fabs(d) < 1e-9f) continue;
            const V3 q{-t[0][0], y - t[0][1], -t[0][2]};
            const V3 r{q[1] * e1[2] - q[2] * e1[1], q[2] * e1[0] - q[0] * e1[2], q[0] * e1[1] - q[1] * e1[0]};
            const float u = (q[0] * p[0] + q[1] * p[1] + q[2] * p[2]) / d, v = (dx * r[0] + dz * r[2]) / d, s = (e2[0] * r[0] + e2[1] * r[1] + e2[2] * r[2]) / d;
            if (u >= -0.02f && v >= -0.02f && u + v <= 1.02f && s > 0 && (out2 < 0 || (s < out2) != farthest)) out2 = s;
        }
        return out2;
    };
    auto coatAt = [&](float dx, float dz, float y) { return outTo(coat, dx, dz, y, false); };
    // the coat's own body's trousers on the hips and each thigh: what fits under it however he sits; another's are no thicker there
    std::map<int, std::vector<std::array<V3, 3>>> fits;
    if (!coat.empty())
        for (size_t t = 0; t < pt.region.size(); ++t) {
            const int r = pt.region[t][0];
            if (!pt.body[t] || slots[kMixTop][t] != kMixBottom || !pt.all(t, r) || (r != kHips && r != kThighL && r != kThighR)) continue;
            const float* j = src[kMixTop].im->skin->joints[size_t(r0.boneOfRole[size_t(r)])].rest;
            std::array<V3, 3> q;
            for (size_t k = 0; k < 3; ++k)
                for (size_t i = 0; i < 3; ++i) q[k][i] = src[kMixTop].im->tris[t].p[k][i] - j[12 + i];
            fits[r].push_back(q);
        }
    const float tall = std::fabs(rest[size_t(head)].m[13] - rest[size_t(hips)].m[13]);

    // the neck: the edge of the head's neck, per direction round it, and a corner of the head's plain skin to paint the sleeve with
    constexpr int kNeck = 16;
    struct Neck { bool ok = false; int tag = 0; uint32_t tri = 0; int corner = 0; float cx = 0, cz = 0; V3 at[kNeck]; } neck;
    if (shape.neck && out.meshOf[kMixHead] != out.meshOf[kMixTop]) {
        const MixSource& hsrc = src[kMixHead];
        const float* hj = hsrc.im->skin->joints[size_t(head)].rest;
        const Pieces& ph = pieces[kMixHead];
        auto tagOf = [&](size_t t) {
            return headTag(hsrc.im->tris[t].mat);
        };
        bool tagged = false;
        for (size_t t = 0; t < ph.region.size() && !tagged; ++t) tagged = slots[kMixHead][t] == kMixHead && (tagOf(t) == ImportMaterial::kSkin || tagOf(t) == ImportMaterial::kTexels);
        std::vector<V3> low;
        float best = 1e30f;
        for (size_t t = 0; t < ph.region.size(); ++t) {
            if (slots[kMixHead][t] != kMixHead || !ph.body[t] || (tagged && tagOf(t) != ImportMaterial::kSkin && tagOf(t) != ImportMaterial::kTexels)) continue;
            const ImportModel::Tri& q = hsrc.im->tris[t];
            for (int i = 0; i <= 6; ++i)
                for (int j = 0; i + j <= 6; ++j) {
                    V3 p;
                    for (size_t c = 0; c < 3; ++c) p[c] = (q.p[0][c] * float(i) + q.p[1][c] * float(j) + q.p[2][c] * float(6 - i - j)) / 6 - hj[12 + c];
                    if (p[1] < 0.05f * tall && std::hypot(p[0], p[2]) < 0.22f * tall) low.push_back(p);
                }
            // (its paint: a corner on plain skin, near the neck, as bright as the most of it)
            const ImportMaterial* mt = q.mat >= 0 ? &hsrc.im->mats[size_t(q.mat)] : nullptr;
            if (!mt || !mt->image || mt->image->width <= 0) continue;
            for (int c = 0; c < 3; ++c) {
                const int w = mt->image->width, h = mt->image->height;
                const int x = std::clamp(int((q.t[c][0] - std::floor(q.t[c][0])) * float(w)), 0, w - 1), y = std::clamp(int((1 - (q.t[c][1] - std::floor(q.t[c][1]))) * float(h)), 0, h - 1);
                const uint8_t* px = &mt->image->rgba[(size_t(y) * size_t(w) + size_t(x)) * 4];
                if (px[3] < 128 || (tagged && tagOf(t) == ImportMaterial::kTexels && px[3] != 254)) continue;
                const float dy = std::fabs(q.p[c][1] - hj[13]) / tall, l = float(px[0] * 299 + px[1] * 587 + px[2] * 114) / 255000.0f;
                const float score = dy * 2 + std::fabs(l - 0.45f);
                if (score < best) best = score, neck.tri = uint32_t(t), neck.corner = c, neck.tag = tagOf(t);
            }
        }
        if (!low.empty() && best < 1e29f) {
            // (round the neck's joint: a face made as a mask has its skin in front only)
            float edge[kNeck], out2[kNeck];   // (per direction: its height, how far out; -1: only hair there)
            int have = 0;
            for (int i = 0; i < kNeck; ++i) {
                // (the widest ring just over the lowest edge there: a neck may end in a point)
                float y = 1e30f;
                edge[i] = 0, out2[i] = -1;
                for (int pass = 0; pass < 2; ++pass)
                    for (const V3& p : low) {
                        const float a = around(p[0] - neck.cx, p[2] - neck.cz) * float(kNeck) / float(kRim), d = std::fabs(a - float(i)), r = std::hypot(p[0] - neck.cx, p[2] - neck.cz);
                        if (std::min(d, float(kNeck) - d) >= 0.75f || r < 0.03f * tall) continue;
                        if (r > 0.13f * tall) continue;   // (wider: the jaw)
                        if (pass == 0) y = std::min(y, p[1]);
                        else if (p[1] < y + 0.09f * tall && r > out2[i]) out2[i] = r, edge[i] = p[1];
                    }
                have += out2[i] > 0;
            }
            neck.ok = have >= 3;
            for (int i = 0; i < kNeck && neck.ok; ++i) {
                float y = edge[i], r = out2[i];
                if (r <= 0) {   // (between the nearest ones round it)
                    int l = 1, n2 = 1;
                    while (out2[(i + kNeck - l) % kNeck] <= 0) ++l;
                    while (out2[(i + n2) % kNeck] <= 0) ++n2;
                    const int a = (i + kNeck - l) % kNeck, c = (i + n2) % kNeck;
                    const float f = float(l) / float(l + n2);
                    y = edge[a] * (1 - f) + edge[c] * f, r = out2[a] * (1 - f) + out2[c] * f;
                }
                const float t = float(i) * 2 * kPi / float(kNeck);
                neck.at[size_t(i)] = {neck.cx + r * std::sin(t), y, neck.cz + r * std::cos(t)};
            }
        }
    }

    // the triangles, mesh by mesh, slot by slot
    const float bw = std::clamp(shape.build, 0.5f, 2.0f), hs = std::clamp(shape.head, 0.5f, 2.0f);
    const V3 headAt{rest[size_t(head)].m[12], rest[size_t(head)].m[13], rest[size_t(head)].m[14]};
    std::vector<uint32_t> fromFile;   // per corner (the files' order): the mesh's own
    auto put = [&](int s, size_t t, bool laid) {
        ImportModel::Tri q = src[s].im->tris[t];
        q.mat = -1;   // (the mesh has its pictures)
        for (int k = 0; k < 3; ++k) {
            const ImportSkin::Corner& c = src[s].im->skin->corners[t * 3 + size_t(k)];
            V3 p{q.p[k][0], q.p[k][1], q.p[k][2]};
            if (laid && pt.region[t][size_t(k)] == kHips) {
                V3 v = inHips(s, t, k);
                const float a = around(v[0], v[2]), f = a - std::floor(a), was = std::max(1e-4f, std::hypot(v[0], v[2]));
                const int i = int(a) % kRim, i2 = (i + 1) % kRim;
                float m = 0.95f * std::min(rim.r[i], rim.r[i2]) / was;
                if (ownCloth) m = std::min(m, 0.97f);
                const float y = rim.y[i] * (1 - f) + rim.y[i2] * f - 0.06f * tall;
                const float* h = src[s].im->skin->joints[size_t(hips)].rest;
                p = {v[0] * m + h[12], y + h[13], v[2] * m + h[14]};
            }
            V3 o{0, 0, 0}, nr{0, 0, 0};
            const V3 fn{q.n[k][0], q.n[k][1], q.n[k][2]};
            bool onHead = false;
            for (int w = 0; w < 4; ++w) {
                if (c.w[w] <= 0) continue;
                const Mat4 m = mul(rest[c.j[w]], back[s][c.j[w]]);
                const V3 a = m.at(p), b = m.turn(fn);
                for (size_t i = 0; i < 3; ++i) o[i] += c.w[w] * a[i], nr[i] += c.w[w] * b[i];
                onHead = onHead || (c.w[w] > 0.5f && slotOfRegion(r0.boneRegion[c.j[w]]) == kMixHead);
            }
            if (s == kMixBottom && !coat.empty())
                if (const auto own = fits.find(pieces[s].region[t][size_t(k)]); own != fits.end()) {
                    const Mat4& j = rest[size_t(r0.boneOfRole[size_t(own->first)])];
                    const float vx = o[0] - j.m[12], vz = o[2] - j.m[14], y = o[1] - j.m[13], far2 = std::hypot(vx, vz);
                    // (whole down to the coat's hem and a little on, as before from half the thigh)
                    const float w = own->first == kHips ? 1.0f : std::clamp((y + 0.65f * tall) / (0.35f * tall), 0.0f, 1.0f);
                    if (const float c2 = far2 > 1e-4f ? outTo(own->second, vx / far2, vz / far2, y, true) : -1.0f; c2 > 0 && far2 > c2 && w > 0) {
                        const float q2 = 1 - w * (1 - c2 / far2);
                        o[0] = j.m[12] + vx * q2, o[2] = j.m[14] + vz * q2;
                    }
                }
            if (s == kMixBottom && !coat.empty()) {
                const int r = pieces[s].region[t][size_t(k)];
                const float hx = rest[size_t(hips)].m[12], hy = rest[size_t(hips)].m[13], hz = rest[size_t(hips)].m[14];
                const float vx = o[0] - hx, vz = o[2] - hz, far2 = std::hypot(vx, vz);
                if ((r == kHips || r == kThighL || r == kThighR) && far2 > 1e-4f)
                    // (a thigh swings: more room)
                    if (const float c2 = coatAt(vx / far2, vz / far2, o[1] - hy), in = (r == kHips ? 0.022f : 0.06f) * tall; c2 > 0 && far2 > c2 - in) {
                        const float q2 = std::max(0.3f * far2, c2 - in) / far2;
                        o[0] = hx + vx * q2, o[2] = hz + vz * q2;
                    }
            }
            if (onHead && hs != 1)
                for (size_t i = 0; i < 3; ++i) o[i] = headAt[i] + (o[i] - headAt[i]) * hs;
            q.p[k][0] = o[0] * bw, q.p[k][1] = o[1], q.p[k][2] = o[2] * bw;
            for (int i = 0; i < 3; ++i) q.n[k][i] = nr[size_t(i)];
            skin->corners.push_back(c);
        }
        im.tris.push_back(q);
        const std::vector<uint32_t>& loops = src[s].im->skin->triLoop;   // (a loop attachment keeps its frame: rig::hideLoopFrames)
        skin->triLoop.push_back(t < loops.size() ? loops[t] : 0);
        // (a gun hung on the hand from a file of its own is held as one of the rig's own is: put away with the game's empty hand)
        const std::string nd = t < src[s].im->skin->triNode.size() ? src[s].im->skin->triNode[t] : std::string();
        const bool hung = nd.rfind("attach.", 0) == 0 && (pieces[s].region[t][0] == kHandL || pieces[s].region[t][0] == kHandR);
        skin->triNode.push_back(hung ? "gun" : laid ? "belt" : t < src[s].im->skin->triNode.size() ? src[s].im->skin->triNode[t] : std::string());
        for (uint32_t k = 0; k < 3; ++k) fromFile.push_back(uint32_t(t) * 3 + k);
    };
    // the sleeve: from just inside the neck's edge (on the head) to a ring in the collar (on the chest)
    const int chestBone = r0.boneOfRole[kChest];
    // the head's own surface from its joint: the sleeve's top stays inside it (hair over a face mask's neck)
    std::vector<std::array<V3, 3>> over;
    if (neck.ok)
        for (size_t t = 0; t < slots[kMixHead].size(); ++t)
            if (slots[kMixHead][t] == kMixHead && pieces[kMixHead].body[t]) over.push_back({inJoint(kMixHead, t, 0, head), inJoint(kMixHead, t, 1, head), inJoint(kMixHead, t, 2, head)});
    auto sleeve = [&] {
        V3 ring[2][kNeck];
        for (int i = 0; i < kNeck; ++i) {
            const V3& p = neck.at[size_t(i)];
            const float dx = p[0] - neck.cx, dz = p[2] - neck.cz;
            const float y = p[1] + 0.03f * tall, r = std::hypot(dx, dz), a = float(i) * 2 * kPi / float(kNeck);
            const float surf = outTo(over, std::sin(a), std::cos(a), y, true), k = surf > 0 && r > 1e-5f ? std::min(0.94f, 0.92f * surf / r) : 0.94f;
            ring[0][i] = {headAt[0] + (neck.cx + dx * k) * hs, headAt[1] + y * hs, headAt[2] + (neck.cz + dz * k) * hs};
            ring[1][i] = {headAt[0] + (neck.cx + dx * 0.86f) * hs, headAt[1] - 0.32f * tall, headAt[2] + (neck.cz + dz * 0.86f) * hs};
        }
        for (int i = 0; i < kNeck; ++i) {
            const int n2 = (i + 1) % kNeck;
            const std::pair<int, int> c[6] = {{0, i}, {0, n2}, {1, n2}, {0, i}, {1, n2}, {1, i}};
            for (int t = 0; t < 2; ++t) {
                ImportModel::Tri q{};
                q.mat = -1, q.hasN = true;
                for (int k = 0; k < 3; ++k) {
                    const auto& [low2, at] = c[t * 3 + k];
                    const V3& p = ring[low2][at];
                    const float nx = p[0] - headAt[0] - neck.cx * hs, nz = p[2] - headAt[2] - neck.cz * hs, l = std::max(1e-5f, std::hypot(nx, nz));
                    q.p[k][0] = p[0] * bw, q.p[k][1] = p[1], q.p[k][2] = p[2] * bw;
                    q.n[k][0] = nx / l, q.n[k][1] = 0, q.n[k][2] = nz / l;
                    skin->corners.push_back({{uint16_t(low2 ? chestBone : head), 0, 0, 0}, {1, 0, 0, 0}});
                    fromFile.push_back(neck.tri * 3 + uint32_t(neck.corner));
                }
                im.tris.push_back(q);
                skin->triLoop.push_back(0);
                skin->triNode.push_back("neck");
            }
        }
    };
    for (int m = 0; m < out.meshes; ++m) {
        out.firstTri.push_back(uint32_t(im.tris.size()));
        for (int s = 0; s < kMixSlots; ++s) {
            if (out.meshOf[s] != m) continue;
            // the shoes: the pictures worn mostly on the feet
            std::map<const void*, std::pair<int, int>> worn;   // (triangles: on the feet, all)
            auto onFeet = [&](size_t t) {
                for (int r : pieces[s].region[t])
                    if (r != kFootL && r != kFootR && r != kToeL && r != kToeR) return false;
                return true;
            };
            for (size_t t = 0; s == kMixBottom && t < pieces[s].region.size(); ++t)
                if (pieces[s].body[t]) worn[pieces[s].picture[t]].first += onFeet(t), ++worn[pieces[s].picture[t]].second;
            auto shoe = [&](size_t t) {
                const auto it = worn.find(pieces[s].picture[t]);
                return !shape.bareFeet && it != worn.end() && 2 * it->second.first > it->second.second;
            };
            auto areaOf = [&](int mt) { return shape.magician && mt >= 0 ? magicianArea(src[s].im->mats[size_t(mt)], s == kMixHead) : int(kAreaNone); };
            for (int part = 0; part < 16 * (shape.magician ? int(kAreas) : 1); ++part) {
                const int tag = part & 3, area = part >> 4;
                const bool over = (part & 4) != 0;   // (a coat's hanging part)
                const bool shoes = (part & 8) != 0;
                if (shoes && s != kMixBottom) continue;
                if (over && (s != kMixTop || !ownCloth)) continue;
                const uint32_t at = uint32_t(im.tris.size());
                std::map<int, double> used;
                auto of = [&](size_t t) {
                    const int mt = src[s].im->tris[t].mat;
                    if (slots[s][t] != s || shoe(t) != shoes || areaOf(mt) != area) return false;
                    const int own = mt >= 0 && !pantyhose(src[s].im->mats[size_t(mt)]) ? int(src[s].im->mats[size_t(mt)].creator) : int(ImportMaterial::kKeep);
                    if (area) return (own == ImportMaterial::kKeep ? int(ImportMaterial::kCloth) : own) == tag;   // (his loops and the glow under his muscles have none)
                    return (s == kMixHead ? headTag(mt) : own) == tag;
                };
                for (size_t t = 0; t < slots[s].size(); ++t) {
                    if (!of(t) || (s == kMixTop && ownCloth && (pt.body[t] && !pt.any(t, kChest) && slotOfRegion(pt.region[t][0]) == kMixBottom && slotOfRegion(pt.region[t][1]) == kMixBottom && slotOfRegion(pt.region[t][2]) == kMixBottom)) != over) continue;
                    const auto& q = src[s].im->tris[t];
                    const V3 a = sub(V3{q.p[1][0], q.p[1][1], q.p[1][2]}, V3{q.p[0][0], q.p[0][1], q.p[0][2]}), b = sub(V3{q.p[2][0], q.p[2][1], q.p[2][2]}, V3{q.p[0][0], q.p[0][1], q.p[0][2]});
                    used[q.mat] += len(V3{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]});
                    const bool lay = s == kMixTop && other && rim.ok && waistBelt(t);
                    if (!lay || ownCloth) put(s, t, false);
                    if (lay) put(s, t, true);
                }
                if (s == kMixHead && neck.ok && neck.tag == tag) sleeve();
                if (im.tris.size() == at) continue;
                MixedRig::Draw d;
                d.mesh = m, d.slot = s, d.tag = tag, d.part = area, d.over = over, d.shoes = shoes, d.first = at - out.firstTri.back(), d.count = uint32_t(im.tris.size()) - at;
                if (tag != ImportMaterial::kKeep) typical(*src[s].im, used, tag, d);
                out.draws.push_back(d);
            }
        }
        if (im.tris.size() - out.firstTri.back() > src[out.slotOf[m]].im->tris.size()) { err = "more triangles than its file has"; return false; }
    }
    out.firstTri.push_back(uint32_t(im.tris.size()));
    for (int s : {int(kMixTop), int(kMixBottom)}) {
        double cloth = 0, bare = 0;   // (a bracelet is no shirt)
        for (const MixedRig::Draw& d : out.draws)
            if (d.slot == s && d.tag != ImportMaterial::kKeep) cloth += d.area[1], bare += d.area[0];
        for (MixedRig::Draw& d : out.draws)
            if (d.slot == s) d.bare = bare > 8 * cloth;
    }
    if (bw != 1)
        for (ImportSkin::Joint& j : skin->joints) j.rest[12] *= bw, j.rest[14] *= bw;
    im.skin = skin;
    if (!buildRig(im, opt, kGameForwardZ, out.model, err)) return false;
    // (the conversion turns each triangle over, here and in the mesh alike: corners 1 and 2 change places in both)
    auto turned = [](size_t c) { return c / 3 * 3 + (c % 3 ? 3 - c % 3 : 0); };
    out.from.resize(fromFile.size());
    for (size_t c = 0; c < out.from.size(); ++c) out.from[c] = uint32_t(turned(fromFile[turned(c)]));
    return true;
}

void growPose(const RigModel& rig, float height, std::vector<float>& mats)
{
    const int f[2] = {rig.boneOfRole[kFootL], rig.boneOfRole[kFootR]};
    if (height == 1 || f[0] < 0 || f[1] < 0 || mats.size() < rig.bones.size() * 12) return;
    V3 at{0, 0, 0};
    for (int b : f) {
        const float* q = &mats[size_t(b) * 12];
        const V3& r = rig.bones[size_t(b)].rest;
        for (int k = 0; k < 3; ++k) at[size_t(k)] += (q[k * 3] * r[0] + q[k * 3 + 1] * r[1] + q[k * 3 + 2] * r[2] + q[9 + k]) / 2;
    }
    for (size_t b = 0; b < rig.bones.size(); ++b) {
        float* q = &mats[b * 12];
        for (int k = 0; k < 9; ++k) q[k] *= height;
        for (size_t k = 0; k < 3; ++k) q[9 + k] = at[k] + (q[9 + k] - at[k]) * height;
    }
}

} // namespace hotd::rig
