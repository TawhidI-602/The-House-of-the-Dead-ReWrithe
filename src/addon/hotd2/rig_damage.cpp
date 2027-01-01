// HOTD2 add-on: the wound meshes (rig_damage.h). Our own code.
#include "addon/hotd2/uv_mirror.h"
#include "addon/hotd2/rig_damage.h"
#include "addon/hotd2/cancel.h"

#include "addon/hotd2/glb.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <set>

namespace hotd::hotd2 {

namespace {

constexpr int kNodes = 16;
const char* const kRole[kNodes] = {"root",       "chest",     "head",   "upperarm_r", "forearm_r", "hand_r",
                                   "upperarm_l", "forearm_l", "hand_l", "hips",       "thigh_r",   "shin_r",
                                   "foot_r",     "thigh_l",   "shin_l", "foot_l"};
// the part a shot-off part's stump stays on (-1: none, the chest and hips are never shot off)
constexpr int kParent[kNodes] = {-1, -1, 1, 1, 3, 4, 1, 6, 7, -1, 9, 10, 11, 9, 13, 14};
constexpr double kShort = 0.815;   // a stage at most this long against the plain part is the part torn short
constexpr double kStumpShare = 0.25;

// Kageo's stages sit in their own pol file (znkage_dam.bin): their places in the damage table
struct OwnBlock {
    const char* body;
    int block;
};
constexpr OwnBlock kOwnBlock[] = {{"znkage", 12}, {"znkager", 13}, {"znkagex", 14}};

// full-length wounds HOTD2 has outside its stage table (the table has only the torn-short arm there)
struct ExtraFull {
    const char* body;
    int node, model;
};
constexpr ExtraFull kExtraFull[] = {{"znsam2", 3, 9038}, {"znsam2", 4, 9063}, {"znsam2", 6, 9035}, {"znsam2", 7, 9060}};

// hands that hold a weapon: HOTD2 changes them by the weapon's state (0: none)
struct Hand {
    const char* body;
    int node, empty, wound, stump;
};
constexpr Hand kHands[] = {{"znonoo", 5, 8887, 0, 8889},    {"znonoo", 8, 8883, 0, 8885},
                           {"znonoopa", 5, 0, 8931, 8932},  {"znonoopa", 8, 0, 8927, 8928}};

struct Tri {
    D3 p[3], n[3];
    double t[3][2];
    const Chunk* chunk = nullptr;
};
struct Part {
    std::string file;
    Model model;
    std::vector<Tri> tris;   // wound to agree with the normals; degenerate ones left out
};

D3 sub(const D3& a, const D3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
D3 add(const D3& a, const D3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
D3 scale(const D3& a, double s) { return {a[0] * s, a[1] * s, a[2] * s}; }
double dot(const D3& a, const D3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
D3 cross(const D3& a, const D3& b)
{
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
double length(const D3& v) { return std::sqrt(dot(v, v)); }

std::optional<Part> part(const CharacterBuilder& b, int mid)
{
    const auto at = b.models().find(mid);
    if (mid <= 0 || at == b.models().end()) return std::nullopt;
    const CartFiles::Pol* pol = b.files().pol(at->second.file);
    if (!pol || at->second.index < 0 || size_t(at->second.index) >= pol->entries.size()) return std::nullopt;
    const PolEntry& e = pol->entries[size_t(at->second.index)];
    std::optional<Model> m = parseModel(pol->data, e.root, e.end);
    if (!m) return std::nullopt;
    Part out;
    out.file = at->second.file;
    out.model = std::move(*m);
    for (const Chunk& c : out.model.chunks)
        for (const Strip& s : c.strips)
            for (const auto& tri : stripTriangles(s)) {
                Tri t;
                t.chunk = &c;
                for (int k = 0; k < 3; ++k) {
                    for (int a = 0; a < 3; ++a) t.p[k][size_t(a)] = tri[size_t(k)]->v[a], t.n[k][size_t(a)] = tri[size_t(k)]->v[3 + a];
                    t.t[k][0] = tri[size_t(k)]->v[6], t.t[k][1] = tri[size_t(k)]->v[7];
                }
                const D3 face = cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0]));
                if (length(face) < 1e-12) continue;
                if (dot(face, add(add(t.n[0], t.n[1]), t.n[2])) < 0) {
                    std::swap(t.p[1], t.p[2]), std::swap(t.n[1], t.n[2]);
                    std::swap(t.t[1][0], t.t[2][0]), std::swap(t.t[1][1], t.t[2][1]);
                }
                out.tris.push_back(t);
            }
    if (out.tris.empty()) return std::nullopt;
    return out;
}

double longest(const std::vector<Tri>& tris)
{
    D3 lo = tris[0].p[0], hi = lo;
    for (const Tri& t : tris)
        for (const D3& p : t.p)
            for (int a = 0; a < 3; ++a) lo[size_t(a)] = std::min(lo[size_t(a)], p[size_t(a)]), hi[size_t(a)] = std::max(hi[size_t(a)], p[size_t(a)]);
    return std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]});
}

// distance of a point to a triangle
double pointTri(const D3& p, const D3& a, const D3& b, const D3& c)
{
    const D3 ab = sub(b, a), ac = sub(c, a), n = cross(ab, ac), w = sub(p, a);
    const double nn = std::max(dot(n, n), 1e-18);
    const double g = dot(cross(w, ac), n) / nn, h = dot(cross(ab, w), n) / nn;
    double d = g >= 0 && h >= 0 && g + h <= 1 ? std::fabs(dot(w, n)) / std::sqrt(nn) : HUGE_VAL;
    auto edge = [&](const D3& q, const D3& e) {
        const double t = std::clamp(dot(sub(p, q), e) / std::max(dot(e, e), 1e-18), 0.0, 1.0);
        d = std::min(d, length(sub(p, add(q, scale(e, t)))));
    };
    edge(a, ab), edge(a, ac), edge(b, sub(c, b));
    return d;
}

// how near a stump triangle (moved by `shift` into the parent's space) comes to the parent part
double nearness(const Tri& t, const D3& shift, const std::vector<Tri>& parent)
{
    const D3 mid = scale(add(add(t.p[0], t.p[1]), t.p[2]), 1.0 / 3);
    D3 pts[7] = {t.p[0], t.p[1], t.p[2], mid};
    for (int k = 0; k < 3; ++k) pts[4 + k] = scale(add(t.p[k], t.p[(k + 2) % 3]), 0.5);
    double best = HUGE_VAL;
    for (const D3& p : pts) {
        const D3 q = add(p, shift);
        for (const Tri& o : parent) best = std::min(best, pointTri(q, o.p[0], o.p[1], o.p[2]));
    }
    return best;
}

// the part's end at its joint: the triangles in the share of it nearest its parent
std::vector<const Tri*> stumpOf(const std::vector<Tri>& tris, bool head)
{
    D3 d{0, 0, 0};
    for (const Tri& t : tris) d = add(d, add(add(t.p[0], t.p[1]), t.p[2]));
    d = scale(d, 1.0 / double(3 * tris.size()));
    d = scale(d, 1.0 / std::max(length(d), 1e-9));   // the part runs from its joint (0) along d
    double lo = HUGE_VAL, hi = -HUGE_VAL;
    for (const Tri& t : tris)
        for (const D3& p : t.p) lo = std::min(lo, dot(p, d)), hi = std::max(hi, dot(p, d));
    double share = head ? 0.15 : kStumpShare;   // (a head's end at the neck, not the jaw)
    std::vector<const Tri*> keep;
    while (keep.size() < 4 && share <= 0.6) {
        keep.clear();
        for (const Tri& t : tris)
            if ((dot(t.p[0], d) + dot(t.p[1], d) + dot(t.p[2], d)) / 3 <= lo + share * (hi - lo)) keep.push_back(&t);
        share += 0.05;
    }
    return keep;
}

class Meshes {
public:
    Meshes(const CharacterBuilder& b, CharacterModel& m) : builder_(b), model_(m) {}

    // one mesh, wholly on `joint`, the part's points moved to `offset` (the role's joint)
    void add(const std::string& node, const std::string& mesh, const std::vector<const Tri*>& tris, const std::string& file,
             const D3& offset, int joint)
    {
        ExtraMesh x;
        x.node = node, x.mesh = mesh;
        for (const Tri* s : tris) {
            const int m = material(file, *s->chunk);
            if (x.groups.size() <= size_t(m)) x.groups.resize(size_t(m) + 1);
            const D3 g = cross(sub(s->p[1], s->p[0]), sub(s->p[2], s->p[0]));
            Triangle t;
            for (int k = 0; k < 3; ++k) {
                const double l = length(s->n[k]);
                t.n[size_t(k)] = l > 1e-6 ? scale(s->n[k], 1.0 / std::max(l, 1e-12)) : scale(g, 1.0 / std::max(length(g), 1e-12));
                t.p[size_t(k)] = ::hotd::hotd2::add(s->p[k], offset);
                t.uv[k][0] = float(s->t[k][0]), t.uv[k][1] = float(1.0 - s->t[k][1]);
                t.joint[k] = joint;
            }
            x.groups[size_t(m)].push_back(t);
        }
        model_.extra.push_back(std::move(x));
    }

private:
    int material(const std::string& pol, const Chunk& c)
    {
        const BlendMode mode = blendMode(c);
        std::array<double, 3> tint;
        for (int i = 0; i < 3; ++i) tint[size_t(i)] = std::round(std::clamp(double(c.diffuse[size_t(i)]), 0.0, 1.0) * 1000) / 1000;
        const int texture = c.texture >= 0 && c.texture < 0x10000 ? int(c.texture) : -1;
        const std::string key = pol + "|" + std::to_string(texture) + "|" + Glb::nums(tint.data(), 3) + "|" +
                                blendName(mode.kind) + Glb::num(mode.alpha) + (mode.ignoreTexAlpha ? "i" : "") +
                                (mirrorAxes(c)[0] ? "u" : "") + (mirrorAxes(c)[1] ? "v" : "");
        const auto have = materials_.find(key);
        if (have != materials_.end()) return have->second;
        const std::string stem = pol.substr(0, pol.size() - std::min<size_t>(4, pol.size()));
        CharMaterial mat;
        mat.name = "dmg_" + stem + "_t" + std::to_string(texture);
        if (texture >= 0) mat.mirror = mirrorAxes(c);
        // (blood = wound: the engine draws these pictures' blood in the player's Blood Color)
        mat.extras = ",\"extras\":{\"hotd2_blend\":" + Glb::str(blendName(mode.kind)) + ",\"hotd2_alpha\":" + Glb::num(mode.alpha) +
                     ",\"blood\":\"wound\"}";
        if (std::none_of(c.strips.begin(), c.strips.end(), [](const Strip& s) { return (s.ctrl & 3) >= 2; }))
            mat.extras += ",\"doubleSided\":true";
        std::optional<Image> img;
        if (texture >= 0) img = builder_.files().texture(pol, texture);
        if (img) {
            applyRenderAlpha(*img, tint, mode);
            mat.image = int(model_.images.size());
            model_.images.push_back({"dmg_" + stem + "_" + std::to_string(texture), std::move(*img)});
            if (mode.kind != BlendMode::Opaque) mat.extras += ",\"alphaMode\":\"BLEND\"";
        } else {
            double f[4] = {0, 0, 0, 1};
            for (int i = 0; i < 3; ++i) f[i] = std::clamp(double(c.diffuse[size_t(i)]), 0.0, 1.0);
            mat.factor = ",\"baseColorFactor\":" + Glb::nums(f, 4);
        }
        const int at = int(model_.materials.size());
        model_.materials.push_back(std::move(mat));
        materials_[key] = at;
        return at;
    }

    const CharacterBuilder& builder_;
    CharacterModel& model_;
    std::map<std::string, int> materials_;
};

// the damage table's block for this body: its own place, else the block whose models are all in the body's pol files
// (several: the one whose first chest stage follows the body's chest model)
std::optional<DamageBlock> blockOf(const CharacterBuilder& b, const std::string& body, const std::vector<SkelNode>& nodes)
{
    const std::vector<DamageBlock> blocks = b.tables().damage();
    for (const OwnBlock& own : kOwnBlock)
        if (body == own.body)
            return size_t(own.block) < blocks.size() ? std::optional<DamageBlock>(blocks[size_t(own.block)]) : std::nullopt;
    std::set<std::string> files;
    for (const SkelNode& n : nodes) {
        const auto at = b.models().find(int(n.model));
        if (at != b.models().end()) files.insert(at->second.file);
    }
    std::optional<DamageBlock> best;
    int off = 0;
    for (const DamageBlock& block : blocks) {
        bool any = false, all = true;
        for (const auto& row : block)
            for (int m : row) {
                if (m <= 2) continue;
                const auto at = b.models().find(m);
                any = true;
                all = all && at != b.models().end() && files.count(at->second.file);
            }
        if (!any || !all) continue;
        const int d = std::abs(block[1][0] - int(nodes[1].model));
        if (!best || d < off) best = block, off = d;
    }
    return best;
}

struct Stages {
    std::vector<Part> full;   // in hit order
    std::optional<Part> torn, empty;
};

} // namespace

bool addDamage(const CharacterBuilder& builder, const Body& body, CharacterModel& model, int& wounds, std::string& err)
{
    std::vector<SkelNode> nodes;
    if (!readSkeleton(builder.tables().block(), body.root, nodes, err)) return false;
    if (nodes.size() != kNodes || model.world.size() != kNodes) {
        err = body.name + ": not the 16-node body the wounds are made for";
        return false;
    }
    const std::optional<DamageBlock> block = blockOf(builder, body.name, nodes);
    std::vector<std::optional<Part>> parts(kNodes);
    for (int i = 0; i < kNodes; ++i) checkCancel(), parts[size_t(i)] = part(builder, int(nodes[size_t(i)].model));
    Meshes meshes(builder, model);
    const size_t before = model.extra.size();
    for (int i = 1; i < kNodes; ++i) {
        checkCancel();
        if (!parts[size_t(i)]) continue;
        const Part& plain = *parts[size_t(i)];
        const std::string role = kRole[i];
        Stages st;
        if (block) {
            const double base = longest(plain.tris);
            for (int m : (*block)[size_t(i)]) {
                if (m <= 2) continue;
                std::optional<Part> p = part(builder, m);
                if (!p) continue;
                if (longest(p->tris) < kShort * base) st.torn = std::move(p);   // (the last short one: the end state)
                else st.full.push_back(std::move(*p));
            }
            if (st.full.empty())
                for (const ExtraFull& x : kExtraFull)
                    if (body.name == x.body && x.node == i)
                        if (std::optional<Part> p = part(builder, x.model)) st.full.push_back(std::move(*p));
        }
        for (const Hand& h : kHands) {
            if (body.name != h.body || h.node != i) continue;
            st = {};
            if (std::optional<Part> p = part(builder, h.wound)) st.full.push_back(std::move(*p));
            st.torn = part(builder, h.stump);
            st.empty = part(builder, h.empty);
        }
        auto all = [](const Part& p) {
            std::vector<const Tri*> v;
            for (const Tri& t : p.tris) v.push_back(&t);
            return v;
        };
        const D3 off = {double(float(model.world[size_t(i)][0])), double(float(model.world[size_t(i)][1])),
                        double(float(model.world[size_t(i)][2]))};
        const std::string mesh = "damage_" + role;
        if (st.empty) meshes.add("empty_" + role, mesh, all(*st.empty), st.empty->file, off, i);
        for (size_t k = 0; k < st.full.size() && k < 3; ++k)
            meshes.add((k ? "damage" + std::to_string(k + 1) + "_" : std::string("damage_")) + role, mesh, all(st.full[k]),
                       st.full[k].file, off, i);
        if (st.torn) meshes.add("damageshort_" + role, mesh, all(*st.torn), st.torn->file, off, i);

        const int up = kParent[i];
        if (up < 0) continue;
        const Part& from = st.full.empty() ? plain : st.full[0];
        std::vector<const Tri*> keep = stumpOf(from.tris, i == 2);
        // no open gap: an end that stays off the parent part takes the part's triangles that do reach it as well
        if (!keep.empty() && parts[size_t(up)]) {
            const D3 shift = sub(off, {double(float(model.world[size_t(up)][0])), double(float(model.world[size_t(up)][1])),
                                       double(float(model.world[size_t(up)][2]))});
            std::vector<double> dist;
            double nearest = HUGE_VAL, got = HUGE_VAL;
            for (const Tri& t : from.tris) {
                dist.push_back(nearness(t, shift, parts[size_t(up)]->tris));
                nearest = std::min(nearest, dist.back());
                if (std::find(keep.begin(), keep.end(), &t) != keep.end()) got = std::min(got, dist.back());
            }
            if (got > nearest + 0.1)
                for (size_t k = 0; k < from.tris.size(); ++k)
                    if (dist[k] <= nearest + 0.1 && std::find(keep.begin(), keep.end(), &from.tris[k]) == keep.end())
                        keep.push_back(&from.tris[k]);
        }
        if (!keep.empty()) meshes.add("stump_" + role, "stump_" + role, keep, from.file, off, up);
    }
    wounds = int(model.extra.size() - before);
    return true;
}

} // namespace hotd::hotd2
