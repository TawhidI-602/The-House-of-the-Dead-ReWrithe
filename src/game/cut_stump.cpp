#include "game/cut_stump.h"

#include "assets/assets.h"
#include "game/cut_wounds.h"
#include "game/gallery.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace hotd::game {

namespace {
using V3 = std::array<float, 3>;
V3 operator+(const V3& a, const V3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 operator-(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 operator*(const V3& a, float k) { return {a[0] * k, a[1] * k, a[2] * k}; }
float dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 cross(const V3& a, const V3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
float length(const V3& a) { return std::sqrt(dot(a, a)); }
V3 unit(const V3& a) { return a * (1 / std::max(length(a), 1e-6f)); }

// where each one ends: on which part of his, about the middle of its open end, the way it points, how far out its corners are
struct End { int type, cls; uint32_t part; V3 middle, out; float reach; };
constexpr int kMrG = 5, kSyndy = 10, kDisiprin = 52, kBaba = 66, kRubin = 18;
const End kEnds[] = {
    {kMrG, 1, 0xABB, {7.73f, 0.04f, 0}, {0.98f, 0.21f, 0}, 1.4f},      {kSyndy, 1, 0x14D2, {4.03f, -0.09f, 0}, {0.98f, 0.21f, 0}, 0.62f},
    {kDisiprin, 1, 0xA91, {3.41f, -0.03f, 0}, {1, 0, 0}, 0.75f}, {kBaba, 1, 0xCD8, {4.04f, -0.24f, 0}, {0.94f, -0.33f, 0}, 0.75f},
    {kMrG, 6, 0xAC1, {7.05f, -0.06f, -0.08f}, {1, 0, 0}, 1.25f},       {kMrG, 7, 0xAC0, {7.05f, -0.06f, 0.12f}, {1, 0, 0}, 1.25f},
    {kSyndy, 6, 0x14D7, {3.18f, -0.08f, 0.02f}, {1, 0, 0}, 0.4f}};
// the donors' pieces: a hand's stump (its meat and torn edge), a torn arm with its bone
struct Pieces { int type; uint32_t stump, bone; };
constexpr Pieces kPieces[] = {{30, 0x7C1, 0x7C2}, {kRubin, 0x584, 0x588}, {16, 0x7B6, 0x7C2}};
constexpr uint16_t kBloodEntry = 1023, kRubinRed = 11;   // (palette entries: the blood's; Rubin's neck and the bones)
constexpr uint32_t kRubinChest = 0x57D, kLubinChest = 0xAA7, kLubinTorn = 0xAAA, kMrgUpperArm = 0xAB7;

const End* endOf(int type, int cls)
{
    for (const End& e : kEnds)
        if (e.type == type && e.cls == cls) return &e;
    return nullptr;
}

// the corners of the part's open end, in order round it
std::vector<V3> ringOf(const Model& part, const End& e)
{
    std::vector<V3> ring;
    for (const Mesh& me : part.meshes)
        for (const Vertex& v : me.vertices) {
            const V3 p{v.pos[0], v.pos[1], v.pos[2]}, d = p - e.middle;
            if (std::fabs(dot(d, e.out)) > 0.12f || length(d) > e.reach) continue;
            if (std::none_of(ring.begin(), ring.end(), [&](const V3& q) { return length(q - p) < 0.02f; })) ring.push_back(p);
        }
    if (ring.size() < 3) return {};
    V3 mid{};
    for (const V3& p : ring) mid = mid + p * (1 / float(ring.size()));
    const V3 a = unit(cross(e.out, V3{0, 1, 0})), b = cross(e.out, a);
    std::sort(ring.begin(), ring.end(), [&](const V3& p, const V3& q) { return std::atan2(dot(p - mid, b), dot(p - mid, a)) < std::atan2(dot(q - mid, b), dot(q - mid, a)); });
    return ring;
}

struct Builder {
    Mesh mesh;
    void triangle(const Vertex& like, const std::array<V3, 3>& p, const std::array<std::array<float, 2>, 3>& uv)
    {
        const V3 n = unit(cross(p[1] - p[0], p[2] - p[0]));
        Mesh::SortKey k{};
        k.tri = uint32_t(mesh.vertices.size() / 3), k.mode = uint8_t(kSortMin);
        for (size_t i = 0; i < 4; ++i) std::copy(p[std::min<size_t>(i, 2)].begin(), p[std::min<size_t>(i, 2)].end(), k.p[i]);
        mesh.sortKeys.push_back(k);
        for (size_t i = 0; i < 3; ++i) {
            Vertex v = like;
            std::copy(p[i].begin(), p[i].end(), v.pos), std::copy(n.begin(), n.end(), v.normal), std::copy(uv[i].begin(), uv[i].end(), v.uv);
            v.flags = uint16_t(v.flags | kDoubleSided), v.layer = uint16_t(v.layer & ~(kSortMask | kSortQuadFirst | kSortQuadSecond));
            mesh.vertices.push_back(v);
        }
    }
};

// `meat`, `edge`: a corner of the donor's stump with each picture. The bone: a torn arm of his, its bone alone (no: none)
Mesh stumpOf(const std::vector<V3>& corners, const V3& out, const Vertex& meat, const Vertex& edge, const Model* arm, float tall = 1, float hangs = 0)
{
    std::vector<V3> ring;   // (twice the corners: a rounder edge)
    V3 mid{};
    for (size_t i = 0; i < corners.size(); ++i) {
        const V3 &a = corners[i], &b = corners[(i + 1) % corners.size()];
        ring.push_back(a), ring.push_back((a + b) * 0.5f), mid = mid + a * (1 / float(corners.size()));
    }
    float size = 0;
    for (const V3& p : ring) size += length(p - mid) / float(ring.size());
    const size_t n = ring.size();
    const auto at = [&](size_t i, float wide, float high) { return mid + (ring[i % n] - mid) * wide + out * (high * size * tall); };
    Builder make;
    const float w = float(edge.rect[2]), h = float(edge.rect[3]);
    const auto band = [&](const Vertex& like, float wide0, float high0, float wide1, float high1, float v0, float v1, float ragged) {
        for (size_t i = 0; i < n; ++i) {
            const auto tip = [&](size_t j) { return high1 + ragged * (j % 3 == 0 ? 1.0f : j % 3 == 1 ? 0.35f : 0.0f); };   // (no even crown)
            const V3 a = at(i, wide0, high0), b = at(i + 1, wide0, high0), c = at(i + 1, wide1, tip((i + 1) % n)), d = at(i, wide1, tip(i));
            const float u0 = float(i % 4) * w / 4, u1 = u0 + w / 4;
            make.triangle(like, {a, b, c}, {{{u0, v0}, {u1, v0}, {u1, v1}}});
            make.triangle(like, {a, c, d}, {{{u0, v0}, {u1, v1}, {u0, v1}}});
        }
    };
    constexpr float kIn = -0.08f, kWall = 0.45f, kCap = 0.58f, kNarrow = 0.80f;
    band(meat, 1.03f, kIn, kNarrow, kWall, 0, h / 2, 0.06f);                // the flesh, closing in from the skin's end
    for (size_t i = 0; i < n; ++i) {                                         // the meat across it
        const auto flat = [&](const V3& p) { const V3 d = p - mid; const V3 a = unit(cross(out, V3{0, 1, 0})), b = cross(out, a); return std::array<float, 2>{w / 2 + dot(d, a) / size * w * 0.45f, h / 2 + dot(d, b) / size * h * 0.45f}; };
        const V3 a = at(i, kNarrow, kWall), b = at(i + 1, kNarrow, kWall), c = mid + out * (kCap * size * tall);
        make.triangle(meat, {a, b, c}, {flat(a), flat(b), flat(c)});
    }
    band(edge, 1.05f, kIn, 1.12f, 0.55f, h / 2, h - 0.1f, 0.35f);           // the torn skin round it
    band(edge, 1.05f, 0.02f, 1.16f, -0.62f, h / 2, h - 0.1f, -0.45f);       // .. its shreds hanging down
    band(edge, 0.50f, kCap - 0.06f, 0.60f, 0.90f, h / 2, h - 0.1f, 0.30f);   // .. and torn flesh in the middle, round the bone
    if (hangs > 0) {
        band(meat, 1.04f, 0.1f, 1.09f, -hangs, 0, h / 2, 0);
        band(edge, 1.09f, -hangs + 0.15f, 1.12f, -hangs - 0.7f, h / 2, h - 0.1f, -0.4f);
    }
    if (arm) {
        V3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
        const auto isBone = [](const Vertex& v) { return v.palette == kRubinRed && v.rect[2] == 32 && v.rect[3] == 32; };
        for (const Mesh& me : arm->meshes)
            for (const Vertex& v : me.vertices)
                if (isBone(v))
                    for (size_t k = 0; k < 3; ++k) lo[k] = std::min(lo[k], v.pos[k]), hi[k] = std::max(hi[k], v.pos[k]);
        const float thick = std::max(hi[1] - lo[1], hi[2] - lo[2]) / 2;
        const V3 a = unit(cross(out, V3{0, 1, 0})), b = cross(out, a);
        for (const Mesh& me : arm->meshes)
            for (size_t t = 0; t + 2 < me.vertices.size() && thick > 0; t += 3) {
                const Vertex* v = &me.vertices[t];
                if (!isBone(v[0])) continue;
                std::array<V3, 3> p;
                std::array<std::array<float, 2>, 3> uv;
                for (size_t i = 0; i < 3; ++i) {
                    const float along = (v[i].pos[0] - lo[0]) / std::max(hi[0] - lo[0], 1e-3f), y = (v[i].pos[1] - (lo[1] + hi[1]) / 2) / thick, z = (v[i].pos[2] - (lo[2] + hi[2]) / 2) / thick;
                    p[i] = mid + out * ((0.25f + 1.05f * along) * size) + (a * y + b * z) * (0.27f * size), uv[i] = {v[i].uv[0], v[i].uv[1]};
                }
                make.triangle(v[0], p, uv);
            }
    }
    return std::move(make.mesh);
}

// Disiprin's chest with a shorter neck: what is between the collar and the neck's end drawn together, as wide as it is there
constexpr uint32_t kDisiprinChest = 0xA91;
Model lowNeck(const Model& chest)
{
    const V3 foot{2.90f, 0.05f, 0}, end{4.03f, -0.09f, 0}, up = unit(end - foot);
    const float tall = length(end - foot);
    constexpr float kLeft = 0.45f, kWider = 0.35f, kNeck = 0.95f;   // (so much of its length stays; .. its reach from the middle)
    Model m = chest;
    const auto drawn = [&](float* pos) {
        const V3 p{pos[0], pos[1], pos[2]}, d = p - foot;
        const float a = dot(d, up);
        const V3 side = d - up * a;
        if (a <= 0 || length(side) > kNeck) return;
        const V3 q = foot + up * (a * kLeft) + side * (1 + kWider * std::min(a / tall, 1.0f));
        std::copy(q.begin(), q.end(), pos);
    };
    for (Mesh& me : m.meshes) {
        for (Vertex& v : me.vertices) drawn(v.pos);
        for (Mesh::SortKey& k : me.sortKeys)
            for (auto& corner : k.p) drawn(corner);
    }
    m.computeBounds();
    return m;
}

int setOf(const StageData& stage, int area)
{
    int set = -1;
    for (size_t i = 0; i < stage.textureSets.size(); ++i)
        if (stage.textureSets[i].romArea == area) set = int(i);
    return set;
}
void put(StageData& stage, int type, int cls, Mesh mesh, int set)
{
    Model m;
    mesh.textureSet = set;
    m.key = cutStumpModel(type, cls), m.name = "cut_stump", m.preferredVariant = set;
    m.meshes.push_back(std::move(mesh));
    if (cls == 1 && type != kLubin) cutWoundTint(m, cutWoundTone(type));
    m.computeBounds();
    stage.models.insert_or_assign(m.key, std::move(m));
}
const Model* modelOf(const StageData& stage, uint32_t id)
{
    const auto it = stage.models.find(id);
    return it != stage.models.end() ? &it->second : nullptr;
}
} // namespace

Mesh cutStumpOver(const std::vector<std::array<float, 3>>& corners, const std::array<float, 3>& out, const Vertex& meat, const Vertex& edge, float tall, float hangs) { return stumpOf(corners, out, meat, edge, nullptr, tall, hangs); }

uint32_t cutStumpModel(int type, int cls) { return endOf(type, cls) || (type == kLubin && cls == 1) ? cutWoundModel(type, cls, kStumpStep) : 0; }
int cutStumpOn(int cls) { return cls == 1 ? 8 : cls == 6 ? 4 : 5; }
int cutStumpDonor(int type, int cls) { return type == kLubin ? kRubin : cutWoundDonor(type, cls, kStumpStep); }
bool cutNeckShows(int type, uint32_t chest) { return type == kLubin && chest >= kLubinChest && chest < kLubinTorn; }
uint32_t cutLowNeck(int type, uint32_t chest)
{
    if (type != kDisiprin) return 0;
    for (int step = 0; step < 3; ++step)
        if (chest == (step == 0 ? kDisiprinChest : cutSkinModel(kDisiprin, 8, step))) return cutSkinModel(kDisiprin, 1, kStumpStep - step);
    return 0;
}
bool cutArmGone(int type, int cls, uint32_t model) { return type == kMrG && (cls == 4 || cls == 6 || (cls == 0 && model == kMrgUpperArm)); }

void cutStumpsAddModels(StageData& stage)
{
    for (const uint32_t chest : {kDisiprinChest, cutSkinModel(kDisiprin, 8, 1), cutSkinModel(kDisiprin, 8, 2)})
        if (const Model* whole = modelOf(stage, chest)) {
            Model low = lowNeck(*whole);
            low.key = cutLowNeck(kDisiprin, chest);
            stage.models.insert_or_assign(low.key, std::move(low));
        }
    for (const End& e : kEnds) {
        const int donor = cutStumpDonor(e.type, e.cls), set = setOf(stage, galleryLook(donor).area);
        const Model* part = modelOf(stage, cutLowNeck(e.type, e.part) ? cutLowNeck(e.type, e.part) : e.part);
        for (const Pieces& from : kPieces) {
            const Model* stump = modelOf(stage, from.stump);
            if (from.type != donor || !part || !stump || set < 0) continue;
            const Vertex *meat = nullptr, *edge = nullptr;   // (first the torn edge's picture, then the meat's)
            for (const Mesh& me : stump->meshes)
                for (const Vertex& v : me.vertices) {
                    if (v.palette != kBloodEntry) continue;
                    if (!edge) edge = &v;
                    if (v.rect[0] != edge->rect[0] && !meat) meat = &v;
                }
            const std::vector<V3> ring = ringOf(*part, e);
            if (!meat || !edge || ring.empty()) continue;
            put(stage, e.type, e.cls, stumpOf(ring, unit(e.out), *meat, *edge, modelOf(stage, from.bone)), set);
        }
    }
    // Lubin: the red end of Rubin's neck, a little wider than his own under it
    const Model *rubin = modelOf(stage, kRubinChest), *lubin = modelOf(stage, kLubinChest);
    const int set = setOf(stage, galleryLook(kRubin).area);
    if (!rubin || !lubin || set < 0) return;
    Builder make;
    constexpr float kWider = 1.03f;
    const V3 mid{4.2f, 0, 0};
    for (const Mesh& me : rubin->meshes)
        for (size_t t = 0; t + 2 < me.vertices.size(); t += 3) {
            const Vertex* v = &me.vertices[t];
            if (v[0].palette != kRubinRed) continue;
            std::array<V3, 3> p;
            std::array<std::array<float, 2>, 3> uv;
            for (size_t i = 0; i < 3; ++i) p[i] = mid + (V3{v[i].pos[0], v[i].pos[1], v[i].pos[2]} - mid) * kWider, uv[i] = {v[i].uv[0], v[i].uv[1]};
            make.triangle(v[0], p, uv);
        }
    if (!make.mesh.vertices.empty()) put(stage, kLubin, 1, std::move(make.mesh), set);
}

} // namespace hotd::game
