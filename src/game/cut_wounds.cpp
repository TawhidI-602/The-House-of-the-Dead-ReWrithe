#include "game/cut_wounds.h"

#include "assets/assets.h"
#include "game/cut_stump.h"
#include "game/gallery.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <future>
#include <optional>
#include <set>
#include <string_view>
#include <vector>

namespace hotd::game {

namespace {
// whose damage each one takes (user 2026-12-29: "base syndy on the tall buff zombies" (Simon, "the buff one from chapter 1 the bridge zombie"), "and disiprin on the tall skinny zombies, and
// baba on kageo, and mrg on one of the small creatures but scaled to him"): by part class the donor's part and what the game puts
// in its place, shot by shot (part_replacement 0x11DFF0)
struct Hurt { int cls; uint32_t whole; std::array<uint32_t, 5> wounds; int of = 0; uint32_t lastWhole = 0; int lastOf = 0; };   // (of: another's, 0 the donor's; the last wound may be a third's, on his part `lastWhole`)
struct Donor { int type; std::vector<Hurt> parts; };
const Donor kSimon{16, {{8, 0x7AC, {0x7AD, 0x7AE, 0x7AF, 0x7AF}},   // (the last: the head and the arms go, the chest stays: user 2026-12-30, "her torso fully gone doesnt look good")
                        {1, 0x7A0, {0x7A1, 0x544}, 0, 0x543, 30},   // (every head's last: Samson's, only the torn jaw is left: user 2026-12-29; no torn legs: user 2026-12-29, "she should have brute qualities")
                        {2, 0x546, {0x547}, 30}, {3, 0x545, {0x7BF}, 30}, {4, 0x55C, {0x55D}, 30}, {5, 0x55B, {0x7C2}, 30}}};   // (Samson's arms: as thick as hers; Simon's are torn to a thin end)
const Donor kNeil{28, {{8, 0x45D, {0x45E, 0x45F, 0x460}}, {1, 0x7A0, {0x7A1, 0x544}, 16, 0x543, 30}, {2, 0x455, {0x456}}, {3, 0x453, {0x454}},
                       {4, 0x468, {0x469}}, {5, 0x466, {0x467}}, {10, 0x45B, {0x45C}}, {11, 0x459, {0x45A}}}};
const Donor kKageo{24, {{8, 0x963, {0x964, 0x965}}, {1, 0x7A0, {0x7A1, 0x544}, 16, 0x543, 30}, {10, 0x45B, {0x45C}, 28}, {11, 0x459, {0x45A}, 28},   // (Simon's head: user 2026-12-29, "simon for baba"; Neil's thighs, the bone out: Kageo has neither)
                         {2, 0x95B, {0x95C}}, {3, 0x959, {0x95A}}, {4, 0x96E, {0x96F}}, {5, 0x96C, {0x96D}}}};
const Donor kRubin{18, {{8, 0x57D, {0x57E, 0x57F, 0x580}}, {1, 0x451, {0x452, 0x544}, 28, 0x543, 30},   // (Neil's torn head: user 2026-12-29, "i like mr g with neil head damage")
                         {2, 0x575, {0x576}}, {3, 0x573, {0x574}}, {4, 0x587, {0x588}}, {5, 0x585, {0x586}},
                        {10, 0x57B, {0x57C}}, {11, 0x579, {0x57A}}}};
// their parts by class
struct Taker { int type; const Donor* from; std::array<std::pair<int, uint32_t>, 8> part; };
const Taker kTakers[] = {
    {52, &kNeil, {{{8, 0xA91}, {1, 0xA89}, {2, 0xA8D}, {4, 0xA93}, {3, 0xA8C}, {5, 0xA92}, {10, 0xA90}, {11, 0xA8F}}}},
    {10, &kSimon, {{{8, 0x14D2}, {1, 0x14CA}, {2, 0x14CD}, {4, 0x14D7}, {3, 0x14CE}, {5, 0x14D8}, {10, 0x14D0}, {11, 0x14D1}}}},
    {66, &kKageo, {{{8, 0xCD8}, {1, 0xCD2}, {2, 0xCD4}, {4, 0xCDC}, {3, 0xCD3}, {5, 0xCDB}, {10, 0xCD7}, {11, 0xCD6}}}},
    {5, &kRubin, {{{8, 0xABB}, {1, 0xAB3}, {3, 0xAB6}, {5, 0xAC0}, {2, 0xAB7}, {4, 0xAC1}, {11, 0xAB9}, {10, 0xABA}}}}};
const Taker* takerOf(int type)
{
    for (const Taker& t : kTakers)
        if (t.type == type) return &t;
    return nullptr;
}
// their hips reach up into the chest: under a torn one there is no gap (the others have a belly between, from the chest's own edge)
bool hipsMeet(int type) { return type == 5 || type == 66; }
const Hurt* hurtOf(const Donor& d, int cls)
{
    for (const Hurt& h : d.parts)
        if (h.cls == cls) return &h;
    return nullptr;
}
constexpr float kFine = 0.45f;                  // the longest edge, on them
constexpr float kNearer = 0.25f;                // .. and in the arcade's depth order
constexpr float kOver = 0.05f, kProud = 0.3f;   // over the skin: at least, at most
constexpr float kEnd = 0.4f;                    // a wound is at the part's end: so near it, at least
constexpr float kPast = 0.6f;                   // past the part's ends: at most (a head's spikes)
constexpr float kUnder = 0.93f;                 // .. or under it: nearer the middle than this share
constexpr float kStill = 0.7f;                  // the donor's skin is still there: at least this share of the way out
constexpr float kAround[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
constexpr float kTornOff = 0.6f;                // a chest whose skin ends below this share of it is torn off
constexpr float kSwell = 1.25f, kFoot = 0.08f;  // .. and theirs ends where the chest swells over its waist: so much wider than this far up it
constexpr float kRise = 0.35f, kLow = 0.5f, kBefore = 1.2f;                    // the flesh's height over it, the closed end's; how much nearer that is in the depth order than their skin's large polygons
constexpr float kCut = 0.35f, kCoarse = 2.5f;   // the cut's edge; the largest piece looked at in four places

using P3 = std::array<float, 3>;
using Picture = std::array<uint16_t, 5>;
Picture pictureOf(const Vertex& v)
{
    if (!(v.flags & kTextured)) return {0xFFFF, v.palette, 0, 0, 0};   // (a plain color)
    return {uint16_t(v.layer & ~(kSortMask | kSortQuadFirst | kSortQuadSecond)), v.rect[0], v.rect[1], v.rect[2], v.rect[3]};
}

struct Shape {
    std::vector<P3> corners;   // three a triangle
    std::vector<std::array<float, 2>> along;          // each triangle's first and last x
    std::vector<std::pair<const Mesh*, size_t>> of;   // each triangle's mesh, its place there
    P3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};   // (of the bulk: solidBounds)
    float ends[2] = {0, 0};                             // the first and last x of all of it
    float middle(int k) const { return (lo[size_t(k)] + hi[size_t(k)]) / 2; }
};
// the bounds of a part's bulk: what sticks out thinly (the hose of Disiprin's mask, a strand) does not move its middle
void solidBounds(Shape& s)
{
    constexpr float kThin = 0.08f;   // of the surface, at each end
    for (size_t k = 0; k < 3; ++k) {
        std::vector<std::pair<float, float>> at;   // place, surface (each triangle in 16 pieces)
        float all = 0;
        for (size_t t = 0; t + 2 < s.corners.size(); t += 3) {
            const P3 &a = s.corners[t], &b = s.corners[t + 1], &c = s.corners[t + 2];
            const float u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, v[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
            const float w = std::hypot(u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]) / 32;
            for (int i = 0; i < 4; ++i)
                for (int j = 0; j < 4 - i; ++j)
                    for (int down = 0; down < (j < 3 - i ? 2 : 1); ++down) {
                        const float x = (float(i) + (down ? 2.0f : 1.0f) / 3) / 4, y = (float(j) + (down ? 2.0f : 1.0f) / 3) / 4;
                        at.push_back({a[k] + u[k] * x + v[k] * y, w}), all += w;
                    }
        }
        if (at.empty() || all <= 0) return;
        std::sort(at.begin(), at.end());
        float low = at.front().first, high = at.back().first, sum = 0;
        for (const auto& [x, w] : at) {
            if (sum <= kThin * all) low = x;
            if (sum <= (1 - kThin) * all) high = x;
            sum += w;
        }
        const float end = (high - low) * kThin / (1 - 2 * kThin);
        s.lo[k] = std::max(s.lo[k], low - end), s.hi[k] = std::min(s.hi[k], high + end);
    }
}
Shape shapeOf(const Model& m, const std::set<Picture>* only = nullptr)   // (only: the triangles with one of these pictures)
{
    Shape s;
    for (const Mesh& me : m.meshes)
        for (size_t t = 0; t < me.vertices.size() / 3; ++t) {
            if (only && !only->count(pictureOf(me.vertices[t * 3]))) continue;
            s.of.push_back({&me, t});
            for (size_t i = 0; i < 3; ++i) {
                const Vertex& v = me.vertices[t * 3 + i];
                s.corners.push_back({v.pos[0], v.pos[1], v.pos[2]});
                for (size_t k = 0; k < 3; ++k) s.lo[k] = std::min(s.lo[k], v.pos[k]), s.hi[k] = std::max(s.hi[k], v.pos[k]);
            }
        }
    s.ends[0] = s.lo[0], s.ends[1] = s.hi[0];
    if (!only) solidBounds(s);
    for (size_t t = 0; t + 2 < s.corners.size(); t += 3) {
        const float a = s.corners[t][0], b = s.corners[t + 1][0], c = s.corners[t + 2][0], slack = 0.02f * (std::max({a, b, c}) - std::min({a, b, c})) + 1e-4f;
        s.along.push_back({std::min({a, b, c}) - slack, std::max({a, b, c}) + slack});
    }
    return s;
}

// how far out the part's skin is from the middle line (along x) of `line` at `x`, toward (dy, dz); < 0: none there
float skinFrom(const Shape& s, const Shape& line, float x, float dy, float dz, size_t* triangle = nullptr)
{
    x = std::clamp(x, line.lo[0] + 0.02f, line.hi[0] - 0.02f);
    const float cy = line.middle(1), cz = line.middle(2);
    float far = -1;
    for (size_t t = 0; t + 2 < s.corners.size(); t += 3) {
        if (x < s.along[t / 3][0] || x > s.along[t / 3][1]) continue;
        const P3 &a = s.corners[t], &b = s.corners[t + 1], &c = s.corners[t + 2];
        const float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
        const float h[3] = {dy * e2[2] - dz * e2[1], dz * e2[0], -dy * e2[0]};
        const float det = e1[0] * h[0] + e1[1] * h[1] + e1[2] * h[2];
        if (std::fabs(det) < 1e-9f) continue;
        const float o[3] = {x - a[0], cy - a[1], cz - a[2]};
        const float u = (o[0] * h[0] + o[1] * h[1] + o[2] * h[2]) / det;
        const float q[3] = {o[1] * e1[2] - o[2] * e1[1], o[2] * e1[0] - o[0] * e1[2], o[0] * e1[1] - o[1] * e1[0]};
        const float v = (dy * q[1] + dz * q[2]) / det, r = (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]) / det;
        if (u >= -0.01f && v >= -0.01f && u + v <= 1.01f && r > far && r > 0) {
            far = r;
            if (triangle) *triangle = t / 3;
        }
    }
    return far;
}
float skinAt(const Shape& s, float x, float dy, float dz, size_t* triangle = nullptr) { return skinFrom(s, s, x, dy, dz, triangle); }

using Tri = std::array<Vertex, 3>;
Vertex half(const Vertex& a, const Vertex& b)
{
    Vertex m = a;
    for (int k = 0; k < 3; ++k) m.pos[k] = (a.pos[k] + b.pos[k]) / 2;
    for (int k = 0; k < 2; ++k) m.uv[k] = (a.uv[k] + b.uv[k]) / 2;
    return m;
}
void cutFine(const Tri& t, std::vector<Tri>& out, const float* grow, int depth)
{
    float longest = 0;
    for (size_t i = 0; i < 3; ++i) {
        const float *a = t[i].pos, *b = t[(i + 1) % 3].pos;
        longest = std::max(longest, std::hypot((a[0] - b[0]) * grow[0], (a[1] - b[1]) * grow[1], (a[2] - b[2]) * grow[2]));
    }
    if (longest <= kFine || depth >= 5) return void(out.push_back(t));
    const Vertex ab = half(t[0], t[1]), bc = half(t[1], t[2]), ca = half(t[2], t[0]);
    for (const Tri& q : {Tri{t[0], ab, ca}, Tri{ab, t[1], bc}, Tri{ca, bc, t[2]}, Tri{ab, bc, ca}}) cutFine(q, out, grow, depth + 1);
}

// the depth order of a triangle: its whole polygon's (a triangle of a quad: with the quad's fourth corner)
Mesh::SortKey keyOf(const Mesh& mesh, size_t at)
{
    const Vertex* a = &mesh.vertices[at * 3];
    const Vertex* c[4] = {a, a + 1, a + 2, a + 2};
    if ((a->layer & kSortQuadFirst) && (at + 1) * 3 + 2 < mesh.vertices.size()) c[3] = a + 5;
    else if ((a->layer & kSortQuadSecond) && at > 0) c[3] = a - 2;
    const int mode = (a->layer & kSortMask) >> kSortShift;
    Mesh::SortKey k{};
    k.mode = uint8_t(mode ? mode : kSortMin);
    for (int i = 0; i < 4; ++i) std::copy_n(c[i]->pos, 3, k.p[i]);
    return k;
}
void add(Mesh& me, Tri t, Mesh::SortKey k)
{
    k.tri = uint32_t(me.vertices.size() / 3);
    me.sortKeys.push_back(k);
    for (Vertex& v : t) v.layer = uint16_t(v.layer & ~(kSortMask | kSortQuadFirst | kSortQuadSecond));
    me.vertices.insert(me.vertices.end(), t.begin(), t.end());
}

struct Torn { Model skin, flesh; bool atWaist = false; };
// where a torn-off chest ends: at the waist, before it swells (user 2026-12-30: Disiprin "still has her breasts even when her entire
// torso is gone"; MrG's blood "spreads outwards": it stood on his wide chest)
float waistOf(const Shape& to, float upTo)
{
    const float length = to.hi[0] - to.lo[0], foot = to.lo[0] + kFoot * length;
    for (float x = foot; x < upTo; x += 0.02f * length)
        for (int k = 0; k < 16; ++k) {
            const float a = float(k) * 0.39269908f, was = skinAt(to, foot, std::cos(a), std::sin(a)), now = skinAt(to, x, std::cos(a), std::sin(a));
            if (was > 0 && now > was * kSwell) return x - 0.02f * length;   // (the last of the waist)
        }
    return upTo;
}
// the torn end over it, as at the necks (cut_stump.h), or one looks into the empty body from behind
Mesh closeWaist(const Shape& to, float belt, const Vertex& meat, const Vertex& edge, float hangs)
{
    constexpr int kRound = 12;
    std::vector<P3> corners;
    for (int k = 0; k < kRound; ++k) {
        const float a = float(k) * 6.2831853f / kRound, dy = std::cos(a), dz = std::sin(a), n = std::max(skinAt(to, belt, dy, dz), 0.1f);
        corners.push_back({belt, to.middle(1) + dy * n, to.middle(2) + dz * n});
    }
    return cutStumpOver(corners, {1, 0, 0}, meat, edge, kLow, hangs);
}
// the game's two pictures of a torn end, 32 texels square: meat, and a band of it with a ragged edge (see-through beyond it)
struct TornPictures { std::optional<Vertex> meat, edge; float hangs = 0; };   // (hangs: over the hips, where nothing of the chest is left between: hipsMeet)
TornPictures tornPicturesOf(const StageData& stage, const Hurt& h, const Model& whole)
{
    std::set<Picture> own;
    for (const Mesh& me : whole.meshes)
        for (const Vertex& v : me.vertices) own.insert(pictureOf(v));
    TornPictures p;
    for (const uint32_t id : h.wounds)
        if (const auto on = stage.models.find(id); id != 0 && on != stage.models.end())
            for (const Mesh& me : on->second.meshes)
                for (const Vertex& v : me.vertices)
                    if (v.rect[2] == 32 && v.rect[3] == 32 && (v.flags & kTextured) && !own.count(pictureOf(v))) ((v.flags & kTranslucent) ? p.edge : p.meat) = v;
    return p;
}
// the donor's wound on another's part, as the game makes its own: where the donor has lost his skin theirs is cut away (a hole
// through him is a hole through them), and his torn flesh is put there, in their size
Torn torn(const Model& wounded, const Model& whole, const Model& on, int textureSet, bool limb, bool waist, const TornPictures& pictures = {})
{
    std::set<Picture> own;
    for (const Mesh& me : whole.meshes)
        for (const Vertex& v : me.vertices) own.insert(pictureOf(v));
    const Shape from = shapeOf(whole), left = shapeOf(wounded, &own), to = shapeOf(on);
    float grow[3];
    for (size_t k = 0; k < 3; ++k) grow[k] = (to.hi[k] - to.lo[k]) / std::max(from.hi[k] - from.lo[k], 0.01f);
    Torn out;

    // their skin, where the donor kept his
    // (a chest torn off: what he keeps is a strip over his belt, not as wide as he was: theirs is whole up to there, or one looks
    // into them under the flesh; user 2026-12-30: Disiprin "is missing body texture underneath the blood textures")
    static const char* const mutant = std::getenv("HOTD_SURVIVAL_MUTANT");   // (testing: nowaist)
    static const bool open = mutant && std::string_view(mutant).find("nowaist") != std::string_view::npos;
    const float end = !waist || open || left.corners.empty() ? 1.0f : (left.ends[1] - from.lo[0]) / std::max(from.hi[0] - from.lo[0], 0.01f);
    const float his = to.lo[0] + end * (to.hi[0] - to.lo[0]) * 0.9f, belt = end < kTornOff ? waistOf(to, his) : -1e9f;
    const bool off = belt > -1e9f && belt < his;   // (a chest without a waist: cut as high as the donor's)
    const auto kept = [&](const float* p) {
        if (p[0] < belt) return true;
        if (off) return false;
        const float x = from.lo[0] + (p[0] - to.lo[0]) / grow[0], y = (p[1] - to.middle(1)) / grow[1], z = (p[2] - to.middle(2)) / grow[2];
        const float n = std::max(std::hypot(y, z), 1e-4f), skin = skinAt(from, x, y / n, z / n);
        if (skin > 0) return skinFrom(left, from, x, y / n, z / n) > kStill * skin;
        for (const float* d : {kAround[0], kAround[1], kAround[2], kAround[3]})   // (beside what he has: with what is left of him there)
            if (skinFrom(left, from, x, d[0], d[1]) > 0) return true;
        return false;
    };
    Mesh skin;
    skin.textureSet = on.meshes.empty() ? -1 : on.meshes[0].textureSet, skin.variant = -1;
    const std::function<void(const Tri&, const Mesh::SortKey&, int)> cut = [&](const Tri& t, const Mesh::SortKey& k, int depth) {
        float mid[3] = {}, longest = 0;
        for (size_t i = 0; i < 3; ++i) {
            for (int c = 0; c < 3; ++c) mid[c] += t[i].pos[c] / 3;
            const float *a = t[i].pos, *b = t[(i + 1) % 3].pos;
            longest = std::max(longest, std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]));
        }
        int in = kept(mid) ? 1 : 0;
        for (const Vertex& v : t) {   // (just inside the corners: at an edge the ray may miss)
            float q[3];
            for (int c = 0; c < 3; ++c) q[c] = v.pos[c] + (mid[c] - v.pos[c]) * 0.06f;
            in += kept(q) ? 1 : 0;
        }
        if ((in == 0 || in == 4) && (longest <= kCoarse || depth >= 6)) {
            if (in) add(skin, t, k);
        } else if (longest <= kCut || depth >= 6) {
            if (in >= 2) add(skin, t, k);
        } else {
            const Vertex ab = half(t[0], t[1]), bc = half(t[1], t[2]), ca = half(t[2], t[0]);
            for (const Tri& q : {Tri{t[0], ab, ca}, Tri{ab, t[1], bc}, Tri{ca, bc, t[2]}, Tri{ab, bc, ca}}) cut(q, k, depth + 1);
        }
    };
    for (const Mesh& me : on.meshes)
        for (size_t t = 0; t < me.vertices.size() / 3; ++t) cut({me.vertices[t * 3], me.vertices[t * 3 + 1], me.vertices[t * 3 + 2]}, keyOf(me, t), 0);

    // his flesh
    std::vector<Tri> pieces;
    for (const Mesh& me : wounded.meshes)
        for (size_t t = 0; t + 2 < me.vertices.size(); t += 3)
            if (const Vertex* v = &me.vertices[t]; !own.count(pictureOf(*v))) cutFine({v[0], v[1], v[2]}, pieces, grow, 0);
    // a limb torn to its end reaches the end of theirs, whatever their lengths: no gap at the joint (user 2026-12-29: "floating gore")
    float a = 1e9f, b = -1e9f;
    for (const Tri& t : pieces)
        for (const Vertex& v : t) a = std::min(a, v.pos[0]), b = std::max(b, v.pos[0]);
    const auto natural = [&](float x) { return to.lo[0] + (x - from.lo[0]) * grow[0]; };
    const bool bare = left.corners.empty();
    const float a0 = natural(a), b0 = natural(b), a1 = limb && (bare || a <= left.ends[0] + kEnd) ? std::min(a0, to.ends[0]) : a0,
                b1 = limb && (bare || b >= left.ends[1] - kEnd) ? std::max(b0, to.ends[1]) : b0;
    const auto along = [&](float x) {
        const float n = b0 - a0 < 0.01f ? natural(x) : a1 + (natural(x) - a0) * (b1 - a1) / (b0 - a0);
        if (!off || n <= to.lo[0]) return n;
        return n < his ? to.lo[0] + (n - to.lo[0]) * (belt - to.lo[0]) / std::max(his - to.lo[0], 0.01f) : belt + (n - his) * kRise;
    };
    Mesh flesh;
    flesh.textureSet = textureSet;
    for (Tri& t : pieces) {
        float cx = 0, cy = 0, cz = 0;
        bool deep = false;
        for (Vertex& v : t) {
            const float x = along(v.pos[0]);
            float y = v.pos[1] - from.middle(1), z = v.pos[2] - from.middle(2);
            const float r = std::max(std::hypot(y, z), 1e-4f), was = skinAt(from, v.pos[0], y / r, z / r);   // (in the bulk's ends past them)
            y *= grow[1], z *= grow[2];
            const float n = std::max(std::hypot(y, z), 1e-4f), dy = y / n, dz = z / n, over = skinAt(to, off ? std::min(x, belt) : x, dy, dz);
            const float share = was > 0 ? r / was : 1.0f;   // (under his skin: as deep in theirs)
            const float at = over <= 0 ? n : share < kUnder ? over * share : over + std::clamp(r - was, kOver, kProud);
            deep = deep || share < kUnder;
            v.pos[0] = std::clamp(x, std::min(to.ends[0], to.lo[0] - kPast), std::max(to.ends[1], to.hi[0] + kPast)), v.pos[1] = to.middle(1) + dy * at, v.pos[2] = to.middle(2) + dz * at;
            // (its normal stays the polygon's, its light the dull one of the game's: Simon's torn head shines, and in small pieces they
            // caught the light one by one, white specks jumping about: user 2026-12-30, "is there stuff moving in the head wound?")
            if (const int light = (v.flags >> kLightParamShift) & 15; light == 12 || light == 13) v.flags = uint16_t((v.flags & ~(31 << kLightParamShift)) | 2 << kLightParamShift);
            v.flags = uint16_t(v.flags | kDoubleSided);
            cx += x / 3, cy += dy, cz += dz;
        }
        // on the skin: in the depth order of their polygon under it, a little nearer; deeper: its own
        Mesh::SortKey k{};
        k.mode = uint8_t(kSortMin);
        for (int i = 0; i < 4; ++i) std::copy_n(t[size_t(std::min(i, 2))].pos, 3, k.p[i]);
        const float n = std::max(std::hypot(cy, cz), 1e-4f);
        if (size_t under = 0; !deep && skinAt(to, off ? std::min(cx, belt) : cx, cy / n, cz / n, &under) > 0) {
            k = keyOf(*to.of[under].first, to.of[under].second);
            for (int i = 0; i < 4; ++i) k.p[i][1] += cy / n * kNearer, k.p[i][2] += cz / n * kNearer;
        }
        add(flesh, t, k);
    }
    if (off && !pieces.empty()) {
        const Mesh lid = closeWaist(to, belt, pictures.meat.value_or(pieces.front()[0]), pictures.edge.value_or(pieces.front()[0]), pictures.hangs);
        for (size_t t = 0; t < lid.sortKeys.size(); ++t) {
            Mesh::SortKey k = lid.sortKeys[t];
            const float x = (k.p[0][0] + k.p[1][0] + k.p[2][0]) / 3, y = (k.p[0][1] + k.p[1][1] + k.p[2][1]) / 3 - to.middle(1), z = (k.p[0][2] + k.p[1][2] + k.p[2][2]) / 3 - to.middle(2);
            const float n = std::max(std::hypot(y, z), 1e-4f);
            size_t under = 0;   // (round the skin's end: before the polygon there)
            const bool round = n > kUnder * skinAt(to, std::min(x, belt), y / n, z / n, &under);
            if (round) k = keyOf(*to.of[under].first, to.of[under].second);
            for (auto& p : k.p) p[1] += y / n * (round ? 2 * kNearer : kBefore), p[2] += z / n * (round ? 2 * kNearer : kBefore);
            add(flesh, {lid.vertices[t * 3], lid.vertices[t * 3 + 1], lid.vertices[t * 3 + 2]}, k);
        }
    }
    out.skin.meshes.push_back(std::move(skin));
    out.flesh.meshes.push_back(std::move(flesh));
    out.atWaist = off;
    out.skin.computeBounds(), out.flesh.computeBounds();
    return out;
}
} // namespace

uint16_t cutWoundTone(int type) { return type == 52 || type == 10 ? kFleshEntry : kBloodTone; }   // (as Neil's and Simon's chests, Kageo's and Rubin's)

void cutWoundTint(Model& wound, uint16_t tone)
{
    const auto bone = [](const Vertex& v) { return v.palette == kFleshEntry && v.rect[2] == 32 && v.rect[3] == 32 && (v.rect[0] == 768 || v.rect[0] == 128 || (v.rect[0] == 224 && v.rect[1] == 832)); };
    for (Mesh& me : wound.meshes)
        for (Vertex& v : me.vertices)
            if ((v.palette == kFleshEntry || v.palette == kBloodTone) && !bone(v)) v.palette = tone;
}

// MrG's hips under his torn chest: the white emblem on them stuck out of the blood like a ball (user 2026-12-30): in their own cloth
Model plainHips(const Model& hips)
{
    Model m = hips;
    m.key = kPlainHips, m.name = "cut_hips";
    const Vertex* cloth = nullptr;
    for (const Mesh& me : m.meshes)
        for (size_t t = 0; t + 2 < me.vertices.size() && !cloth; t += 3)
            if (me.vertices[t].rect[0] != kEmblem) cloth = &me.vertices[t];
    if (!cloth) return m;
    const Tri from{cloth[0], cloth[1], cloth[2]};
    for (Mesh& me : m.meshes)
        for (size_t v = 0; v < me.vertices.size(); ++v)
            if (Vertex& e = me.vertices[v]; e.rect[0] == kEmblem) {
                const Vertex& c = from[v % 3];
                std::copy(std::begin(c.uv), std::end(c.uv), std::begin(e.uv)), std::copy(std::begin(c.rect), std::end(c.rect), std::begin(e.rect));
                e.palette = c.palette, e.flags = c.flags;
            }
    return m;
}

// Baba's under the torn chest: their closed top, a pale lid never seen before, showed as a line round the flesh (user 2026-12-30:
// "theres a empty seam"): gone, the flesh hangs into them
Model openHips(const Model& hips)
{
    constexpr float kTop = -0.2f;
    Model m = hips;
    m.key = kOpenHips, m.name = "cut_hips";
    for (Mesh& me : m.meshes) {
        std::vector<Vertex> kept;
        std::vector<Mesh::SortKey> keys;
        for (size_t t = 0; t + 2 < me.vertices.size(); t += 3) {
            const Vertex* v = &me.vertices[t];
            if (std::min({v[0].pos[0], v[1].pos[0], v[2].pos[0]}) < kTop) continue;
            if (t / 3 < me.sortKeys.size()) keys.push_back(me.sortKeys[t / 3]), keys.back().tri = uint32_t(kept.size() / 3);
            kept.insert(kept.end(), v, v + 3);
        }
        me.vertices = std::move(kept), me.sortKeys = std::move(keys);
    }
    return m;
}

std::vector<int> cutWoundDonors(int type)
{
    std::vector<int> all;
    if (type == kLubin) return {cutStumpDonor(type, 1)};   // (his neck: cut_stump.h)
    const auto one = [&all](int d) { if (d != 0 && std::find(all.begin(), all.end(), d) == all.end()) all.push_back(d); };
    if (const Taker* t = takerOf(type)) {
        one(t->from->type);
        for (const Hurt& h : t->from->parts) one(h.of), one(h.lastOf);
    }
    return all;
}

int cutWoundDonor(int type, int cls, int step)
{
    const Taker* t = takerOf(type);
    const Hurt* h = t ? hurtOf(*t->from, cls) : nullptr;
    if (h && h->lastOf != 0 && step > 1 && step >= cutWoundSteps(type, cls)) return h->lastOf;
    return h && h->of != 0 ? h->of : t ? t->from->type : 0;
}

int cutWoundSteps(int type, int cls)
{
    const Taker* t = takerOf(type);
    const Hurt* h = t ? hurtOf(*t->from, cls) : nullptr;
    return h ? int(std::count_if(h->wounds.begin(), h->wounds.end(), [](uint32_t id) { return id != 0; })) : 0;
}

void cutWoundsAddModels(StageData& stage)
{
    if (stage.source != Source::Arcade) return;
    const uint64_t t0 = SDL_GetTicksNS();
    int made = 0;
    const auto creature = [&stage](const Taker& t) {
        std::vector<Model> out;
        for (const auto& [cls, part] : t.part) {
            const Hurt* h = hurtOf(*t.from, cls);
            const auto on = stage.models.find(part);
            if (!h || on == stage.models.end()) continue;
            for (int step = 1; step <= int(h->wounds.size()) && h->wounds[size_t(step - 1)]; ++step) {
                const auto hurt = stage.models.find(h->wounds[size_t(step - 1)]);
                const int whose = cutWoundDonor(t.type, cls, step), area = galleryLook(whose).area;
                const auto whole = stage.models.find(h->lastOf != 0 && whose == h->lastOf ? h->lastWhole : h->whole);
                int set = -1;
                for (size_t i = 0; i < stage.textureSets.size(); ++i)
                    if (stage.textureSets[i].romArea == area) set = int(i);
                if (set < 0 || hurt == stage.models.end() || whole == stage.models.end()) continue;
                TornPictures pictures = cls == 8 ? tornPicturesOf(stage, *h, whole->second) : TornPictures{};
                if (t.type == 66) pictures.hangs = 2.4f;   // (user 2026-12-30: Baba, "missing body texture under the torso blood wound so theres an empty seam")
                Torn m = torn(hurt->second, whole->second, on->second, set, cls != 1 && cls != 8, cls == 8, pictures);
                if (m.atWaist && hipsMeet(t.type))   // (what was left of the chest showed through the flesh: user 2026-12-30, "the back texture is still there")
                    for (Mesh& me : m.skin.meshes) me.vertices.clear(), me.sortKeys.clear();
                if (cls == 1) cutWoundTint(m.flesh, cutWoundTone(t.type));
                m.skin.key = cutSkinModel(t.type, cls, step), m.skin.name = "cut_skin", m.skin.preferredVariant = on->second.preferredVariant;
                m.flesh.key = cutWoundModel(t.type, cls, step), m.flesh.name = "cut_wound", m.flesh.preferredVariant = set;
                out.push_back(std::move(m.skin)), out.push_back(std::move(m.flesh));
            }
        }
        if (const auto hips = stage.models.find(kMrgHips); t.type == 5 && hips != stage.models.end()) out.push_back(plainHips(hips->second));
        if (const auto hips = stage.models.find(kBabaHips); t.type == 66 && hips != stage.models.end()) out.push_back(openHips(hips->second));
        return out;
    };
    std::vector<std::future<std::vector<Model>>> work;   // (the stage is only read till all are made)
    for (const Taker& t : kTakers) work.push_back(std::async(std::launch::async, creature, std::cref(t)));
    std::vector<std::vector<Model>> all;
    for (auto& w : work) all.push_back(w.get());
    for (auto& models : all)
        for (Model& m : models) stage.models.emplace(m.key, std::move(m)), ++made;
    cutStumpsAddModels(stage);
    SDL_Log("cut wounds: %d models in %.1f ms", made, double(SDL_GetTicksNS() - t0) / 1e6);
}

} // namespace hotd::game
