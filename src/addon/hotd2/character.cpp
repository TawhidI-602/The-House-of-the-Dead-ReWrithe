// HOTD2 add-on: the character GLB (character.h).
#include "addon/hotd2/character.h"
#include "addon/hotd2/uv_mirror.h"
#include "addon/hotd2/cancel.h"

#include "addon/hotd2/belts.h"
#include "addon/hotd2/body_data.h"
#include "addon/hotd2/glb.h"
#include "addon/hotd2/judgment.h"
#include "addon/hotd2/lining.h"
#include "addon/hotd2/rest_pose.h"
#include "addon/hotd2/waist.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <set>

namespace hotd::hotd2 {

namespace {

constexpr double kAngle = 2 * 3.14159265358979323846 / 65536.0;

// node roles of the 16-node humanoid skeleton; the figure faces -Z, so -X is its right side
const char* const kHumanoid[16] = {"root",       "chest",     "head",   "R_upperarm", "R_forearm", "R_hand",
                                   "L_upperarm", "L_forearm", "L_hand", "hips",       "R_thigh",   "R_shin",
                                   "R_foot",     "L_thigh",   "L_shin", "L_foot"};
const int kHumanoidParents[16] = {-1, 0, 1, 1, 3, 4, 1, 6, 7, 0, 9, 10, 11, 9, 13, 14};

// hair worn on top of the body's own parts, by place in HOTD2's attachment table (the civilians' heads are face masks:
// the front half only). One look per body; HOTD2 picks per stage event. No hats or glasses, no children.
struct Worn {
    const char* body;
    int place;
};
const Worn kAttach[] = {{"hito_man", 62},    {"hito_man2", 61},   {"hito_manbest", 62}, {"hito_mario", 64},
                        {"hito_mario2", 67}, {"hito_marioaa", 64}, {"hito_gal", 46},    {"hito_galjk", 45},
                        {"hito_galjkaa", 45}, {"hito_galaa", 46},  {"hito_gal3", 45},   {"hito_baba", 36},
                        {"hito_babann", 36}, {"hito_buru", 62}};

double round3(double x)
{
    char b[64];
    std::snprintf(b, sizeof b, "%.3f", x);
    return std::strtod(b, nullptr);
}
D3 cross(const D3& a, const D3& b, const D3& c)
{
    const D3 u{b[0] - a[0], b[1] - a[1], b[2] - a[2]}, v{c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    return {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
}
double length(const D3& v) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

struct Quat {
    double x, y, z, w;
};
Quat mul(const Quat& a, const Quat& b)
{
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
// the engine's rotation Rx Ry Rz (row vectors) as a column-vector quaternion: qZ qY qX
Quat engineQuat(int rx, int ry, int rz)
{
    const double a = rz * kAngle, b = ry * kAngle, c = rx * kAngle;
    return mul(mul({0, 0, std::sin(a / 2), std::cos(a / 2)}, {0, std::sin(b / 2), 0, std::cos(b / 2)}),
               {std::sin(c / 2), 0, 0, std::cos(c / 2)});
}

// a material: one per (pol file, picture, color, sides, render state)
struct Key {
    std::string pol;
    int texture = -1;
    std::array<double, 4> color{1, 1, 1, 1};
    bool doubleSided = false;
    BlendMode mode;
    std::array<bool, 2> mirror{false, false};
    bool operator==(const Key& o) const
    {
        return pol == o.pol && texture == o.texture && color == o.color && doubleSided == o.doubleSided && mode == o.mode &&
               mirror == o.mirror;
    }
};
int materialOf(std::vector<Key>& keys, const std::string& pol, const Chunk& c)
{
    Key k;
    k.pol = pol;
    k.texture = c.texture >= 0 && c.texture < 0x10000 ? int(c.texture) : -1;
    for (int i = 0; i < 4; ++i) k.color[size_t(i)] = round3(std::min(std::max(double(c.diffuse[size_t(i)]), 0.0), 1.0));
    k.doubleSided = std::none_of(c.strips.begin(), c.strips.end(), [](const Strip& s) { return (s.ctrl & 3) >= 2; });
    k.mode = blendMode(c);
    if (k.texture >= 0) k.mirror = mirrorAxes(c);
    const auto at = std::find(keys.begin(), keys.end(), k);
    if (at != keys.end()) return int(at - keys.begin());
    keys.push_back(k);
    return int(keys.size()) - 1;
}
std::vector<Triangle>& groupOf(Groups& g, int material)
{
    if (g.size() <= size_t(material)) g.resize(size_t(material) + 1);
    return g[size_t(material)];
}

// normals to length 1 (a missing one: the face's)
void unitNormals(Triangle& t, const D3& face)
{
    const double fl = std::max(length(face), 1e-12);
    for (D3& n : t.n) {
        const double l = length(n);
        for (int i = 0; i < 3; ++i) n[size_t(i)] = l > 1e-6 ? n[size_t(i)] / std::max(l, 1e-12) : face[size_t(i)] / fl;
    }
}

std::array<double, 3> averageColor(const Image& img, const float uv[3][2])
{
    std::array<double, 3> sum{0, 0, 0};
    for (int k = 0; k < 3; ++k) {
        auto wrap = [](float v) {
            const float m = std::fmod(v, 1.0f);
            return m < 0 ? m + 1.0f : m;
        };
        const int x = int(std::min(std::max(double(wrap(uv[k][0]) * float(img.w - 1)), 0.0), double(img.w - 1)));
        const int y = int(std::min(std::max(double(wrap(uv[k][1]) * float(img.h - 1)), 0.0), double(img.h - 1)));
        for (int c = 0; c < 3; ++c) sum[size_t(c)] += img.rgba[4 * (size_t(y) * size_t(img.w) + size_t(x)) + size_t(c)];
    }
    for (double& s : sum) s = s / 3 / 255.0;
    return sum;
}

} // namespace

namespace {

// the cartridge as the builder reads it
class CartBodyData : public BodyData {
public:
    CartBodyData(const Tables& tables, CartFiles& files, const std::map<int, FilePart>& models,
                 const std::vector<Attachment>& attach, const std::vector<std::string>& motNames)
        : tables_(tables), files_(files), models_(models), attach_(attach), motNames_(motNames), block_(tables.block())
    {
    }
    const MemView& memory() const override { return block_; }
    const std::map<int, FilePart>& models() const override { return models_; }
    std::vector<Attachment> attachments() const override { return attach_; }
    std::vector<Belt> belts(int type) const override { return beltsOf(tables_, type, models_); }
    const CartFiles::Pol* pol(const std::string& file) override { return files_.pol(file); }
    std::optional<Image> texture(const std::string& file, int index) override { return files_.texture(file, index); }
    const char* pictureTag() const override { return "_naomi"; }
    bool motions(const Body& body, std::vector<std::pair<CharClip, Motion>>& clips, std::string& err) override;

private:
    const Tables& tables_;
    CartFiles& files_;
    const std::map<int, FilePart>& models_;
    const std::vector<Attachment>& attach_;
    const std::vector<std::string>& motNames_;
    FlatView block_;
};

// a motion as a clip's channels: every node's turn, the root's place
void channelsOf(const std::vector<SkelNode>& nodes, const Motion& m, CharClip& c)
{
    const size_t F = size_t(m.frames);
    for (size_t i = 0; i < nodes.size(); ++i) {
        const int slot = nodes[i].slot;
        if (slot < 0 || slot >= m.nodes) continue;
        ClipChannel ch;
        ch.node = int(i);
        std::vector<float>& q = ch.values;
        q.resize(4 * F);
        for (size_t f = 0; f < F; ++f) {
            const int16_t* r = &m.rot[(f * size_t(m.nodes) + size_t(slot)) * 3];
            const Quat v = engineQuat(r[0], r[1], r[2]);
            const float x[4] = {float(v.x), float(v.y), float(v.z), float(v.w)};
            float d = 0;
            for (int k = 0; k < 4 && f; ++k) d += x[k] * q[4 * (f - 1) + size_t(k)];
            for (int k = 0; k < 4; ++k) q[4 * f + size_t(k)] = d < 0 ? -x[k] : x[k];
        }
        c.channels.push_back(std::move(ch));
        if (i == 0) c.channels.push_back({0, false, std::vector<float>(m.root.begin(), m.root.begin() + std::ptrdiff_t(3 * F))});
    }
}

bool CartBodyData::motions(const Body& body, std::vector<std::pair<CharClip, Motion>>& clips, std::string& err)
{
    std::map<std::string, std::vector<uint8_t>> motFiles;
    std::map<std::string, std::vector<int>> motIds;
    std::optional<Motion> flap;   // the hung tree's motion
    const std::vector<std::string> families = body.family.empty() ? motionFamiliesFor(body.name) : std::vector<std::string>{body.family};
    for (const std::string& family : families)
        for (const MotionAt& at : familyMotions(family)) {
            checkCancel();
            auto f = motFiles.find(at.file);
            if (f == motFiles.end()) {
                std::optional<std::vector<uint8_t>> data = files_.motFile(at.file);
                if (!data) {
                    err = at.file + " is not on the cartridge";
                    return false;
                }
                f = motFiles.emplace(at.file, std::move(*data)).first;
                const auto n = std::find(motNames_.begin(), motNames_.end(), at.file);
                if (n != motNames_.end()) motIds[at.file] = tables_.motionIdsOfFile(int(n - motNames_.begin()) + 1);
            }
            const std::vector<uint8_t>& d = f->second;
            auto u32 = [&](size_t a) { return uint32_t(d[a]) | uint32_t(d[a + 1]) << 8 | uint32_t(d[a + 2]) << 16 | uint32_t(d[a + 3]) << 24; };
            if (d.size() < 4) continue;
            const size_t count = u32(0) / 4, k = size_t(at.block);
            if (k >= count || 4 * count > d.size()) continue;
            const size_t start = u32(4 * k), end = k + 1 < count ? u32(4 * k + 4) : d.size();
            if (start >= end || end > d.size()) continue;
            std::optional<Motion> m = parseMotion(d.data() + start, end - start);
            if (m && body.hung && at.place == body.hungPlace && m->nodes == body.hungSlots) flap = m;
            if (!m || m->nodes != body.slots || at.place < body.firstPlace || at.place > body.lastPlace) continue;
            CharClip c;
            c.family = family, c.place = at.place, c.frames = m->frames;
            const std::vector<int>& ids = motIds[at.file];
            if (k < ids.size()) c.id = ids[k], c.ticks = tables_.ticks(ids[k]);
            clips.push_back({std::move(c), std::move(*m)});
        }
    if (body.hung || body.lift != 0)
        for (auto& [c, m] : clips) hangMotion(m, flap ? &*flap : nullptr, body.hung ? body.hungSlots : 0, body.lift);
    return true;
}

} // namespace

CharacterBuilder::CharacterBuilder(const Cart& cart, CartFiles& files)
    : files_(files), tables_(cart), models_(tables_.models()), attach_(tables_.attachments()), bodies_(listBodies(tables_)),
      motNames_(tables_.motNames())
{
    setUpJudgment(bodies_);
}

const Body* CharacterBuilder::body(const std::string& name) const
{
    for (const Body& b : bodies_)
        if (b.name == name) return &b;
    return nullptr;
}

bool CharacterBuilder::build(const Body& body, CharacterModel& model, CharacterStats& stats, std::string& err)
{
    CartBodyData data(tables_, files_, models_, attach_, motNames_);
    return buildBody(data, body, model, stats, err);
}

bool buildBody(BodyData& data, const Body& body, CharacterModel& model, CharacterStats& stats, std::string& err)
{
    stats = {};
    model = {};
    model.body = body.name;
    std::vector<SkelNode> nodes;
    if (!readSkeleton(data.memory(), body.root, nodes, err)) return false;
    const size_t own = nodes.size();   // (the nodes after these: the hung tree's)
    bool humanoid = own == 16;
    for (size_t i = 0; humanoid && i < own; ++i) humanoid = nodes[i].parent == kHumanoidParents[i];
    if (body.hung) {
        std::vector<SkelNode> hung;
        if (!readSkeleton(data.memory(), body.hung, hung, err)) return false;
        hangTree(nodes, hung, body.hungOn, body.slots);
    }
    const size_t N = nodes.size();
    // ---- the motions
    std::vector<std::pair<CharClip, Motion>> clips;
    if (!data.motions(body, clips, err)) return false;
    const std::map<int, FilePart>& models = data.models();
    const std::vector<Attachment> attach = data.attachments();

    // ---- nodes (rest: no turns; the root at the height of the first clip's first frame)
    const D3 restRoot{0.0, clips.empty() ? 0.0 : double(clips[0].second.root[1]), 0.0};
    std::vector<D3>& world = model.world;
    for (size_t i = 0; i < N; ++i) {
        CharNode node;
        node.translation = i ? D3{nodes[i].offset[0], nodes[i].offset[1], nodes[i].offset[2]} : restRoot;
        node.parent = nodes[i].parent;
        D3 w = node.translation;
        if (node.parent >= 0)
            for (int k = 0; k < 3; ++k) w[size_t(k)] += world[size_t(node.parent)][size_t(k)];
        world.push_back(w);
        char name[32];
        std::snprintf(name, sizeof name, "%02d_%s", int(i), i >= own ? "wing" : humanoid ? kHumanoid[i] : "node");
        node.name = name;
        for (size_t k = 0; k < N; ++k)
            if (nodes[k].parent == int(i)) node.children.push_back(int(k));
        node.extras = "\"hotd2_model\":" + std::to_string(nodes[i].model) + ",\"hotd2_slot\":" + std::to_string(nodes[i].slot) +
                      ",\"hotd2_flags\":" + std::to_string(nodes[i].flags);
        model.nodes.push_back(std::move(node));
    }
    stats.nodes = int(N);

    // ---- meshes, grouped by material
    std::vector<Key> keys;
    Groups &parts = model.parts, &beltParts = model.belt;
    std::vector<std::pair<int, uint32_t>> pieces;
    for (size_t i = 0; i < N; ++i) pieces.push_back({int(i), nodes[i].model});
    for (const Worn& w : kAttach)
        if (body.name == w.body && size_t(w.place) < attach.size() && size_t(attach[size_t(w.place)].node) < N)
            pieces.push_back({attach[size_t(w.place)].node, uint32_t(attach[size_t(w.place)].model)});
    // what HOTD2 draws with a part by its program alone: Rogan's long coat (user 2027-01-01: "rogan is missing his coat"): the
    // actor's drawing 0x0C090D04 adds model 0x139D to slot 1, the chest, of body type 72
    constexpr uint32_t kRogansCoat = 0x139D;
    if (body.name == "logan" && models.count(int(kRogansCoat)) && models.at(int(kRogansCoat)).file == "logan.bin")
        for (size_t i = 0; i < N; ++i)
            if (nodes[i].slot == 1) pieces.push_back({int(i), kRogansCoat});
    std::vector<Belt> belts = data.belts(body.type);
    if (body.hung)
        for (Belt& b : data.belts(body.hungType)) {
            b.ownJoint += int(own);
            for (auto& [at, corner] : b.corners) corner.joint += int(own);
            belts.push_back(std::move(b));
        }
    std::set<uint32_t> bent;
    for (const Belt& b : belts) bent.insert(uint32_t(b.model));
    for (const auto& [node, mid] : pieces) {
        checkCancel();
        // (a skirt that IS the hips' model: HOTD2 bends that one, there is no stiff copy: the belt node has it)
        const auto part = mid ? models.find(int(mid)) : models.end();
        if (part == models.end() || bent.count(mid)) continue;
        const CartFiles::Pol* pol = data.pol(part->second.file);
        std::optional<Model> m;
        if (pol && part->second.index >= 0 && size_t(part->second.index) < pol->entries.size()) {
            const PolEntry& e = pol->entries[size_t(part->second.index)];
            m = parseModel(pol->data, e.root, e.end);
        }
        if (!m) continue;
        ++stats.parts;
        const D3 o = world[size_t(node)];
        const auto apart = liningShifts(*m);
        int number = -1;
        for (const Chunk& c : m->chunks) {
            const int material = materialOf(keys, part->second.file, c);
            std::vector<Triangle>& group = groupOf(parts, material);
            for (const Strip& s : c.strips)
                for (const auto& tri : stripTriangles(s)) {
                    ++number;
                    D3 p[3], n[3];
                    double t[3][2];
                    const auto shift = apart.find(number);
                    for (int k = 0; k < 3; ++k) {
                        for (int a = 0; a < 3; ++a) {
                            p[k][size_t(a)] = tri[size_t(k)]->v[a];
                            if (shift != apart.end()) p[k][size_t(a)] += shift->second[size_t(k)][size_t(a)];
                            n[k][size_t(a)] = tri[size_t(k)]->v[3 + a];
                        }
                        t[k][0] = tri[size_t(k)]->v[6], t[k][1] = tri[size_t(k)]->v[7];
                    }
                    D3 face = cross(p[0], p[1], p[2]);
                    if (length(face) < 1e-12) continue;
                    int order[3] = {0, 1, 2};
                    double sum = 0;
                    for (int a = 0; a < 3; ++a) sum += face[size_t(a)] * (n[0][size_t(a)] + n[1][size_t(a)] + n[2][size_t(a)]);
                    if (sum < 0) {   // wind so the face's front agrees with its normals
                        order[1] = 2, order[2] = 1;
                        face = {-face[0], -face[1], -face[2]};
                    }
                    Triangle out;
                    for (int k = 0; k < 3; ++k) {
                        out.n[size_t(k)] = n[order[k]];
                        for (int a = 0; a < 3; ++a) out.p[size_t(k)][size_t(a)] = p[order[k]][size_t(a)] + o[size_t(a)];
                        out.uv[k][0] = float(t[order[k]][0]), out.uv[k][1] = float(1.0 - t[order[k]][1]);
                        out.joint[k] = node;
                    }
                    unitNormals(out, face);
                    group.push_back(out);
                }
        }
    }
    // HOTD2's belts: each corner on its part's joint (their own mesh `belt`: never hidden with a part the game swaps)
    for (const BeltPiece& piece : beltPieces([&](const std::string& f) { return data.pol(f); }, belts, models)) {
        const int material = materialOf(keys, piece.file, piece.chunk);
        std::vector<Triangle>& group = groupOf(beltParts, material);
        for (const auto& tri : piece.triangles) {
            D3 p[3], n[3];
            bool inside = true;
            for (int k = 0; k < 3; ++k) {
                const BeltPoint& c = tri[size_t(k)];
                inside = inside && size_t(c.joint) < N && size_t(c.ownJoint) < N;
                if (!inside) continue;
                double at[3], way[3];
                beltPlace(c, world.data(), beltRowsAstray(body.name), at, way);
                for (int a = 0; a < 3; ++a) p[k][size_t(a)] = at[a], n[k][size_t(a)] = way[a];
            }
            if (!inside) continue;
            D3 face = cross(p[0], p[1], p[2]);
            int order[3] = {0, 1, 2};
            double sum = 0;
            for (int a = 0; a < 3; ++a) sum += face[size_t(a)] * (n[0][size_t(a)] + n[1][size_t(a)] + n[2][size_t(a)]);
            if (sum < 0) {
                order[1] = 2, order[2] = 1;
                face = {-face[0], -face[1], -face[2]};
            }
            Triangle out;
            for (int k = 0; k < 3; ++k) {
                const BeltPoint& v = tri[size_t(order[k])];
                out.p[size_t(k)] = p[order[k]];
                out.n[size_t(k)] = n[order[k]];
                out.uv[k][0] = v.uv[0], out.uv[k][1] = float(1.0 - double(v.uv[1]));
                out.joint[k] = v.joint;
            }
            unitNormals(out, face);
            group.push_back(out);
        }
    }

    // ---- materials and pictures
    std::vector<int> pictures(keys.size(), -1);
    std::map<std::string, int> textures;
    for (size_t m = 0; m < keys.size(); ++m) {
        checkCancel();
        const Key& k = keys[m];
        const std::string stem = k.pol.substr(0, k.pol.size() - std::min<size_t>(4, k.pol.size()));
        const std::array<double, 3> tint{k.color[0], k.color[1], k.color[2]};
        const bool opaque = k.mode.kind == BlendMode::Opaque;
        CharMaterial mat;
        mat.name = k.texture >= 0 ? stem + "_t" + std::to_string(k.texture) : "color";
        mat.mirror = k.mirror;
        mat.extras = ",\"extras\":{\"hotd2_blend\":" + Glb::str(blendName(k.mode.kind)) + ",\"hotd2_alpha\":" + Glb::num(k.mode.alpha) + "}";
        if (k.doubleSided) mat.extras += ",\"doubleSided\":true";
        if (k.texture >= 0) {
            // the engine draws the picture alone: the material's color is baked into it; alpha as HOTD2's render state
            const std::string key = k.pol + "|" + std::to_string(k.texture) + "|" + Glb::nums(tint.data(), 3) + "|" +
                                    blendName(k.mode.kind) + Glb::num(k.mode.alpha) + (k.mode.ignoreTexAlpha ? "i" : "");
            auto have = textures.find(key);
            std::optional<Image> img;
            if (have == textures.end() && (img = data.texture(k.pol, k.texture))) {
                applyRenderAlpha(*img, tint, k.mode);
                const std::string tag = stem + "_" + std::to_string(k.texture) +
                                        (tint == std::array<double, 3>{1, 1, 1} ? "" : "_tint") + data.pictureTag() +
                                        (opaque ? "" : std::string("_") + blendName(k.mode.kind));
                have = textures.emplace(key, int(model.images.size())).first;
                model.images.push_back({tag, std::move(*img)});
            }
            if (have != textures.end()) {
                mat.image = have->second;
                if (!opaque) {
                    mat.extras += ",\"alphaMode\":\"BLEND\"";
                    const double f[4] = {1, 1, 1, k.mode.alpha};
                    if (k.mode.alpha < 1.0) mat.factor = ",\"baseColorFactor\":" + Glb::nums(f, 4);
                }
                pictures[m] = mat.image;
            }
        } else {
            const double f[4] = {k.color[0], k.color[1], k.color[2], std::min(std::max(opaque ? 1.0 : k.mode.alpha, 0.0), 1.0)};
            mat.factor = ",\"baseColorFactor\":" + Glb::nums(f, 4);
            if (!opaque) mat.extras += ",\"alphaMode\":\"BLEND\"";
        }
        model.materials.push_back(std::move(mat));
    }
    stats.textures = int(textures.size());

    for (const auto& group : parts) stats.triangles += int(group.size());
    for (const auto& group : beltParts) stats.belts += int(group.size());
    stats.triangles += stats.belts;
    // a body HOTD2 has no waist belt for: a plain band between chest (node 1) and hips (node 9)
    if (humanoid && std::none_of(belts.begin(), belts.end(), [](const Belt& b) { return b.number == 0; })) {
        std::vector<Point> chest, hips;
        std::array<double, 3> sum{0, 0, 0};
        int colors = 0;
        for (size_t m = 0; m < parts.size(); ++m)
            for (const Triangle& t : parts[m]) {
                if (t.joint[0] == 1) chest.insert(chest.end(), t.p.begin(), t.p.end());
                if (t.joint[0] == 9) {
                    hips.insert(hips.end(), t.p.begin(), t.p.end());
                    if (pictures[m] >= 0) {
                        const std::array<double, 3> c = averageColor(model.images[size_t(pictures[m])].picture, t.uv);
                        for (int a = 0; a < 3; ++a) sum[size_t(a)] += c[size_t(a)];
                        ++colors;
                    }
                }
            }
        const Band band = waistBand(chest, hips);
        if (!band.pos.empty()) {
            double col[4] = {0.3, 0.3, 0.3, 1.0};
            for (int a = 0; a < 3 && colors; ++a) col[a] = sum[size_t(a)] / colors;
            CharMaterial mat;
            mat.name = "waist_band";
            mat.factor = ",\"baseColorFactor\":" + Glb::nums(col, 4);
            model.bandMaterial = int(model.materials.size());
            model.materials.push_back(std::move(mat));
            for (size_t i = 0; i < band.pos.size(); i += 3) {
                Triangle t;
                for (int k = 0; k < 3; ++k) {
                    t.p[size_t(k)] = band.pos[i + size_t(k)], t.n[size_t(k)] = band.nrm[i + size_t(k)];
                    t.uv[k][0] = t.uv[k][1] = 0;
                    t.joint[k] = band.ring[i + size_t(k)] == 0 ? 1 : 9;
                }
                model.band.push_back(t);
            }
            stats.triangles += int(band.pos.size() / 3);
        }
    }

    // ---- clips
    for (auto& [c, m] : clips) {
        checkCancel();
        channelsOf(nodes, m, c);
        char name[96];
        if (c.id < 0) std::snprintf(name, sizeof name, "%s_%03d", c.family.c_str(), c.place);
        else std::snprintf(name, sizeof name, "%s_%02d_m%d", c.family.c_str(), c.place, c.id);
        c.name = name;
        model.clips.push_back(std::move(c));
    }
    stats.clips = int(model.clips.size());
    if (body.hung) restFromClip(model, own);
    return true;
}

std::optional<CharClip> CharacterBuilder::motionClip(const Body& body, int id) const
{
    const std::map<int, FilePart> all = tables_.motions();
    const auto at = all.find(id);
    std::vector<SkelNode> nodes;
    std::string err;
    if (at == all.end() || !readSkeleton(tables_.block(), body.root, nodes, err)) return std::nullopt;
    const std::optional<std::vector<uint8_t>> file = files_.motFile(at->second.file);
    const size_t k = size_t(at->second.index);
    if (!file || file->size() < 4 * (k + 1)) return std::nullopt;
    const auto u32 = [&](size_t a) { return uint32_t((*file)[a]) | uint32_t((*file)[a + 1]) << 8 | uint32_t((*file)[a + 2]) << 16 | uint32_t((*file)[a + 3]) << 24; };
    const size_t count = u32(0) / 4;
    if (k >= count || 4 * count > file->size()) return std::nullopt;
    const size_t start = u32(4 * k), end = k + 1 < count ? u32(4 * k + 4) : file->size();
    if (start >= end || end > file->size()) return std::nullopt;
    const std::optional<Motion> m = parseMotion(file->data() + start, end - start);
    if (!m || m->nodes != body.slots) return std::nullopt;
    CharClip c;
    c.id = id, c.frames = m->frames, c.ticks = tables_.ticks(id);
    channelsOf(nodes, *m, c);
    return c;
}

bool CharacterBuilder::write(const Body& body, const std::string& path, CharacterStats& stats, std::string& err)
{
    CharacterModel model;
    return build(body, model, stats, err) && writeCharacterGlb(model, path, err);
}

} // namespace hotd::hotd2
