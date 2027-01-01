// HOTD2 add-on: wound_fit.h. The way of game/cut_wounds.cpp (the cut creatures'), on the add-on's bodies.
#include "addon/hotd2/wound_fit.h"

#include "addon/hotd2/cancel.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <set>

namespace hotd::hotd2 {

namespace {

constexpr size_t kNodes = 16;
const char* const kRole[kNodes] = {"root", "chest", "head", "upperarm_r", "forearm_r", "hand_r", "upperarm_l", "forearm_l",
                                   "hand_l", "hips", "thigh_r", "shin_r", "foot_r", "thigh_l", "shin_l", "foot_l"};
// the lengths below in shares of the part's thickness
constexpr double kFine = 0.18, kCut = 0.12, kCoarse = 0.6;   // the longest edge of the flesh; of the skin at a wound's rim; looked at whole
constexpr double kOver = 0.015, kProud = 0.09;               // the flesh over the skin: at least, at most
constexpr double kStill = 0.7, kUnder = 0.93;                // the donor's skin is still there; a point is under it
constexpr double kLastStill = 0.93;                          // a part's last stage: skin only where the donor's is whole
constexpr double kTornOff = 0.6;                             // skin that ends below this share: the part is torn off

double dot(const D3& a, const D3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
D3 sub(const D3& a, const D3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
D3 cross(const D3& a, const D3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
D3 unit(const D3& a)
{
    const double l = std::sqrt(dot(a, a));
    return l > 1e-9 ? D3{a[0] / l, a[1] / l, a[2] / l} : D3{0, 1, 0};
}

// a part's own frame: x along it (from its joint to the next one, up in the trunk and the head), z ahead
struct Frame {
    D3 at, x, y, z;
    D3 in(const D3& p) const { const D3 d = sub(p, at); return {dot(d, x), dot(d, y), dot(d, z)}; }
    D3 dir(const D3& d) const { return {dot(d, x), dot(d, y), dot(d, z)}; }
    D3 outDir(const D3& v) const
    {
        D3 o;
        for (size_t k = 0; k < 3; ++k) o[k] = x[k] * v[0] + y[k] * v[1] + z[k] * v[2];
        return o;
    }
    D3 out(const D3& p) const { D3 o = outDir(p); for (size_t k = 0; k < 3; ++k) o[k] += at[k]; return o; }
};
Frame frameOf(const CharacterModel& m, int node)
{
    Frame f;
    f.at = m.world[size_t(node)];
    const bool limb = node >= 3 && node != 9 && node != 5 && node != 8 && node != 12 && node != 15;
    f.x = limb ? unit(sub(m.world[size_t(node) + 1], f.at)) : D3{0, 1, 0};
    const D3 ahead{0, 0, 1};
    const double k = dot(ahead, f.x);
    f.z = unit({ahead[0] - k * f.x[0], ahead[1] - k * f.x[1], ahead[2] - k * f.x[2]});
    f.y = cross(f.z, f.x);
    return f;
}

int regionOf(const Triangle& t)   // (as the engine's: the joint of most corners)
{
    int j[3];
    for (int k = 0; k < 3; ++k) j[k] = t.weight[k] >= 0.5f ? t.joint[k] : t.joint2[k];
    return j[1] == j[2] ? j[1] : j[0];
}

struct Piece {
    Triangle t;     // in the part's frame
    int material = -1;
};
std::vector<Piece> partOf(const Groups& groups, const Frame& f, int node)   // node < 0: all of them
{
    std::vector<Piece> out;
    for (size_t m = 0; m < groups.size(); ++m)
        for (const Triangle& s : groups[m]) {
            if (node >= 0 && regionOf(s) != node) continue;
            Piece p{s, int(m)};
            for (size_t k = 0; k < 3; ++k) p.t.p[k] = f.in(s.p[k]), p.t.n[k] = f.dir(s.n[k]);
            out.push_back(p);
        }
    return out;
}

struct Shape {
    std::vector<std::array<D3, 3>> tris;
    D3 lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9};   // of the bulk: what sticks out thinly left out
    double ends[2] = {1e9, -1e9};
    double middle(size_t k) const { return (lo[k] + hi[k]) / 2; }
    double thick() const { return std::max(0.01, ((hi[1] - lo[1]) + (hi[2] - lo[2])) / 2); }
};
Shape shapeOf(const std::vector<Piece>& ps, const std::function<bool(int)>& only = {})
{
    Shape s;
    for (const Piece& p : ps)
        if (!only || only(p.material)) s.tris.push_back(p.t.p);
    for (const auto& t : s.tris)
        for (const D3& p : t) s.ends[0] = std::min(s.ends[0], p[0]), s.ends[1] = std::max(s.ends[1], p[0]);
    for (size_t k = 0; k < 3; ++k) {
        std::vector<std::pair<double, double>> at;
        double all = 0, sum = 0;
        for (const auto& t : s.tris) {
            const D3 c = cross(sub(t[1], t[0]), sub(t[2], t[0]));
            const double w = std::sqrt(dot(c, c)) / 20;
            for (int i = 0; i <= 3; ++i)
                for (int j = 0; j <= 3 - i; ++j) at.push_back({t[0][k] + (t[1][k] - t[0][k]) * i / 3 + (t[2][k] - t[0][k]) * j / 3, w}), all += w;
        }
        if (at.empty()) continue;
        std::sort(at.begin(), at.end());
        s.lo[k] = at.front().first, s.hi[k] = at.back().first;
        for (const auto& [x, w] : at) {
            if (sum <= 0.03 * all) s.lo[k] = x;
            if (sum <= 0.97 * all) s.hi[k] = x;
            sum += w;
        }
    }
    return s;
}

// how far out the skin is from the middle line of `line` at x, toward (dy, dz); < 0: none there
double skinFrom(const Shape& s, const Shape& line, double x, double dy, double dz)
{
    x = std::clamp(x, line.lo[0] + 0.01, line.hi[0] - 0.01);
    const D3 o{x, line.middle(1), line.middle(2)}, d{0, dy, dz};
    double far = -1;
    for (const auto& t : s.tris) {
        const D3 a = sub(t[1], t[0]), b = sub(t[2], t[0]), h = cross(d, b);
        const double det = dot(a, h);
        if (std::fabs(det) < 1e-12) continue;
        const D3 w = sub(o, t[0]), q = cross(w, a);
        const double u = dot(w, h) / det, v = dot(d, q) / det, r = dot(b, q) / det;
        if (u >= -0.01 && v >= -0.01 && u + v <= 1.01 && r > far && r > 0) far = r;
    }
    return far;
}

Triangle quarter(const Triangle& t, int which)
{
    const auto half = [&](size_t a, size_t b, size_t to, Triangle& o) {
        for (size_t k = 0; k < 3; ++k) o.p[to][k] = (t.p[a][k] + t.p[b][k]) / 2, o.n[to][k] = (t.n[a][k] + t.n[b][k]) / 2;
        for (int k = 0; k < 2; ++k) o.uv[to][k] = (t.uv[a][k] + t.uv[b][k]) / 2;
        // the joints: the two corners' own when they are the same pair, else the nearer half's
        o.joint[to] = t.joint[a], o.joint2[to] = t.joint2[a], o.weight[to] = t.weight[a];
        if (t.joint[a] == t.joint[b] && t.joint2[a] == t.joint2[b]) o.weight[to] = (t.weight[a] + t.weight[b]) / 2;
    };
    const auto keep = [&](size_t a, Triangle& o) {
        o.p[a] = t.p[a], o.n[a] = t.n[a], o.joint[a] = t.joint[a], o.joint2[a] = t.joint2[a], o.weight[a] = t.weight[a];
        o.uv[a][0] = t.uv[a][0], o.uv[a][1] = t.uv[a][1];
    };
    Triangle o = t;
    if (which == 3) half(0, 1, 0, o), half(1, 2, 1, o), half(2, 0, 2, o);
    else {
        const size_t a = size_t(which), b = (a + 1) % 3, c = (a + 2) % 3;
        keep(a, o), half(a, b, b, o), half(a, c, c, o);
    }
    return o;
}
double longest(const Triangle& t, const D3& grow = {1, 1, 1})
{
    double l = 0;
    for (size_t i = 0; i < 3; ++i) {
        const D3 d = sub(t.p[i], t.p[(i + 1) % 3]);
        l = std::max(l, std::sqrt(d[0] * d[0] * grow[0] * grow[0] + d[1] * d[1] * grow[1] * grow[1] + d[2] * d[2] * grow[2] * grow[2]));
    }
    return l;
}

// "harold_t4" and "dmg_harold_t4": the same picture
std::string pictureOf(const std::string& material)
{
    const size_t at = material.rfind("_t");
    return at == std::string::npos ? material : material.substr(at);
}

// a donor's material in the model's list (each once)
int broughtOver(const CharacterModel& donor, CharacterModel& model, int m)
{
    const CharMaterial& from = donor.materials[size_t(m)];
    // (one name can stand for several pictures: Bob's t13 is bright, with a clear edge, and dark: the first one, the chest's dark
    // one, was taken for all: dim wounds on a black patch)
    const auto same = [&](const CharMaterial& c) {
        if (c.name != from.name || c.extras != from.extras || c.factor != from.factor || (c.image < 0) != (from.image < 0)) return false;
        return from.image < 0 || model.images[size_t(c.image)].picture.rgba == donor.images[size_t(from.image)].picture.rgba;
    };
    for (size_t i = 0; i < model.materials.size(); ++i)
        if (same(model.materials[i])) return int(i);
    CharMaterial c = from;
    if (c.image >= 0) model.images.push_back(donor.images[size_t(c.image)]), c.image = int(model.images.size()) - 1;
    model.materials.push_back(std::move(c));
    return int(model.materials.size()) - 1;
}
std::string meshName(int stage, const std::string& role) { return (stage == 1 ? std::string("damage_") : "damage" + std::to_string(stage) + "_") + role; }
void put(ExtraMesh& mesh, const Frame& f, Triangle t, int m)   // (from the part's frame)
{
    for (size_t k = 0; k < 3; ++k) t.p[k] = f.out(t.p[k]), t.n[k] = unit(f.outDir(t.n[k]));
    if (mesh.groups.size() <= size_t(m)) mesh.groups.resize(size_t(m) + 1);
    mesh.groups[size_t(m)].push_back(t);
}
} // namespace

bool fitWounds(const CharacterModel& donor, CharacterModel& model, const std::vector<WoundPick>& picks, std::string& err)
{
    if (donor.world.size() != kNodes || model.world.size() != kNodes) {
        err = model.body + ": wounds go from one 16-node body to another";
        return false;
    }
    const auto material = [&](int m) { return broughtOver(donor, model, m); };
    for (const WoundPick& pick : picks) {
        checkCancel();
        const std::string role = kRole[pick.node];
        const std::string name = meshName(pick.from, role);
        const auto hurt = std::find_if(donor.extra.begin(), donor.extra.end(), [&](const ExtraMesh& x) { return x.node == name; });
        if (hurt == donor.extra.end()) {
            err = donor.body + ": no " + name;
            return false;
        }
        const Frame df = frameOf(donor, pick.node), mf = frameOf(model, pick.node);
        const std::vector<Piece> whole = partOf(donor.parts, df, pick.node), torn = partOf(hurt->groups, df, -1), on = partOf(model.parts, mf, pick.node);
        if (whole.empty() || torn.empty() || on.empty()) {
            err = model.body + ": no " + role;
            return false;
        }
        std::set<std::string> own;
        for (const Piece& p : whole) own.insert(pictureOf(donor.materials[size_t(p.material)].name));
        const auto isOwn = [&](int m) { return own.count(pictureOf(donor.materials[size_t(m)].name)) != 0; };
        const Shape from = shapeOf(whole), left = shapeOf(torn, isOwn), to = shapeOf(on);
        const double size = to.thick();
        D3 grow;
        for (size_t k = 0; k < 3; ++k) grow[k] = (to.hi[k] - to.lo[k]) / std::max(from.hi[k] - from.lo[k], 0.01);

        // the body's skin where the donor kept his (a part torn off: all of it below what he has left)
        const double end = left.tris.empty() ? 1.0 : (left.ends[1] - from.lo[0]) / std::max(from.hi[0] - from.lo[0], 0.01);
        const double belt = pick.to != 3 && end < kTornOff ? to.lo[0] + end * (to.hi[0] - to.lo[0]) * 0.9 : -1e9;
        const double still = pick.to == 3 ? kLastStill : kStill;
        const auto kept = [&](const D3& p) {
            if (p[0] < belt) return true;
            const double x = from.lo[0] + (p[0] - to.lo[0]) / grow[0], y = (p[1] - to.middle(1)) / grow[1], z = (p[2] - to.middle(2)) / grow[2];
            const double n = std::max(std::hypot(y, z), 1e-6), skin = skinFrom(from, from, x, y / n, z / n);
            if (skin > 0) return skinFrom(left, from, x, y / n, z / n) > still * skin;
            return skinFrom(left, from, x, 1, 0) > 0 || skinFrom(left, from, x, -1, 0) > 0 || skinFrom(left, from, x, 0, 1) > 0 || skinFrom(left, from, x, 0, -1) > 0;
        };
        ExtraMesh mesh;
        mesh.node = meshName(pick.to, role), mesh.mesh = "damage_" + role;
        const auto put = [&](const Triangle& t, int m) { hotd2::put(mesh, mf, t, m); };
        const std::function<void(const Triangle&, int, int)> skin = [&](const Triangle& t, int m, int depth) {
            D3 mid{0, 0, 0};
            for (const D3& p : t.p) for (size_t k = 0; k < 3; ++k) mid[k] += p[k] / 3;
            int in = kept(mid) ? 1 : 0;
            for (const D3& p : t.p) {
                D3 q;
                for (size_t k = 0; k < 3; ++k) q[k] = p[k] + (mid[k] - p[k]) * 0.06;
                in += kept(q) ? 1 : 0;
            }
            const double l = longest(t);
            if ((in == 0 || in == 4) && (l <= kCoarse * size || depth >= 6)) { if (in) put(t, m); }
            else if (l <= kCut * size || depth >= 6) { if (in >= 2) put(t, m); }
            else for (int q = 0; q < 4; ++q) skin(quarter(t, q), m, depth + 1);
        };
        for (const Piece& p : on) skin(p.t, p.material, 0);

        // the donor's flesh in its size: as deep under the skin as in him, never farther off it than kProud
        const std::function<void(const Triangle&, int, int)> flesh = [&](const Triangle& t, int m, int depth) {
            if (longest(t, grow) > kFine * size && depth < 5) {
                for (int q = 0; q < 4; ++q) flesh(quarter(t, q), m, depth + 1);
                return;
            }
            Triangle o = t;
            for (size_t k = 0; k < 3; ++k) {
                const double x = std::clamp(to.lo[0] + (t.p[k][0] - from.lo[0]) * grow[0], std::min(to.ends[0], to.lo[0]), std::max(to.ends[1], to.hi[0]) + 0.15 * size);
                double y = t.p[k][1] - from.middle(1), z = t.p[k][2] - from.middle(2);
                const double r = std::max(std::hypot(y, z), 1e-6), was = skinFrom(from, from, t.p[k][0], y / r, z / r);
                y *= grow[1], z *= grow[2];
                const double n = std::max(std::hypot(y, z), 1e-6), over = skinFrom(to, to, x, y / n, z / n);
                const double share = was > 0 ? r / was : 1.0, scaled = (grow[1] + grow[2]) / 2;
                const double at = over <= 0 ? n : share < kUnder ? over * share : over + std::clamp((r - was) * scaled, kOver * size, kProud * size);
                o.p[k] = {x, to.middle(1) + y / n * at, to.middle(2) + z / n * at};
                o.joint[k] = pick.node, o.joint2[k] = 0, o.weight[k] = 1.f;
            }
            put(o, m);
        };
        for (const Piece& p : torn)
            if (!isOwn(p.material)) flesh(p.t, material(p.material), 0);
        model.extra.push_back(std::move(mesh));
    }
    return true;
}

bool tearOff(const CharacterModel& donor, CharacterModel& model, const TornTop& top, std::string& err)
{
    const auto find = [&](const std::string& end) {
        for (size_t i = 0; i < donor.materials.size(); ++i)
            if (const std::string& n = donor.materials[i].name; n.rfind("dmg_", 0) == 0 && pictureOf(n) == end) return int(i);
        return -1;
    };
    const int flesh = find(top.flesh), spikes = find(top.spikes);
    if (flesh < 0 || spikes < 0 || donor.world.size() != kNodes || model.world.size() != kNodes) {
        err = donor.body + ": no torn flesh";
        return false;
    }
    const Frame f = frameOf(model, top.node);
    const std::vector<Piece> on = partOf(model.parts, f, top.node);
    const Shape to = shapeOf(on);
    if (to.tris.empty()) {
        err = model.body + ": no " + kRole[top.node];
        return false;
    }
    const double size = to.thick(), cut = to.lo[0] + top.share * (to.hi[0] - to.lo[0]);
    ExtraMesh mesh;
    mesh.node = meshName(top.stage, kRole[top.node]), mesh.mesh = std::string("damage_") + kRole[top.node];
    // his skin up to the cut
    const std::function<void(const Triangle&, int, int)> skin = [&](const Triangle& t, int m, int depth) {
        int in = 0;
        for (const D3& p : t.p) in += p[0] <= cut - 0.06 * size ? 1 : 0;   // (the flesh begins lower: no rim of skin over it)
        if (in == 3) put(mesh, f, t, m);
        else if (in == 0) return;
        else if (depth >= 7 || longest(t) <= 0.05 * size) { if (in >= 2) put(mesh, f, t, m); }
        else for (int q = 0; q < 4; ++q) skin(quarter(t, q), m, depth + 1);
    };
    for (const Piece& p : on) skin(p.t, p.material, 0);

    constexpr int kSides = 24;
    constexpr double kTurn = 2 * 3.14159265358979323846;
    const int fleshOn = broughtOver(donor, model, flesh), spikesOn = broughtOver(donor, model, spikes);
    const auto edge = [&](int side, double x, double wider) {   // the skin's outline there, or a little out of it
        const double a = kTurn * double(side % kSides) / kSides, y = std::cos(a), z = std::sin(a);
        double r = skinFrom(to, to, std::min(x, cut), y, z);
        if (r <= 0) r = size / 2;
        return D3{x, to.middle(1) + y * (r + wider), to.middle(2) + z * (r + wider)};
    };
    const auto corner = [&](Triangle& t, size_t k, const D3& p, const D3& n, double u, double v) {
        t.p[k] = p, t.n[k] = n, t.uv[k][0] = float(u), t.uv[k][1] = float(v);
        t.joint[k] = top.node, t.joint2[k] = 0, t.weight[k] = 1.f;
    };
    const auto both = [&](const Triangle& t, int m) {   // (seen from either side)
        put(mesh, f, t, m);
        Triangle b = t;
        std::swap(b.p[1], b.p[2]), std::swap(b.uv[1][0], b.uv[2][0]), std::swap(b.uv[1][1], b.uv[2][1]);
        put(mesh, f, b, m);
    };
    // two rings of torn flesh, the inner one higher: spikes up out of it and down over the skin
    for (int ring = 0; ring < 2; ++ring) {
        const double low = cut - (ring ? 0.10 : 0.26) * size, high = cut + (ring ? 0.30 : 0.16) * size, out = (ring ? -0.10 : 0.07) * size;
        constexpr double kRepeats = 4;
        for (int s = 0; s < kSides; ++s) {
            const D3 a = edge(s, low, out), b = edge(s + 1, low, out), c = edge(s + 1, high, out), d = edge(s, high, out);
            const D3 n = unit({0, a[1] - to.middle(1), a[2] - to.middle(2)});
            const double u0 = kRepeats * s / kSides + 0.37 * ring, u1 = kRepeats * (s + 1) / kSides + 0.37 * ring;
            Triangle t{};
            corner(t, 0, a, n, u0, 1), corner(t, 1, b, n, u1, 1), corner(t, 2, c, n, u1, 0), both(t, spikesOn);
            corner(t, 0, a, n, u0, 1), corner(t, 1, c, n, u1, 0), corner(t, 2, d, n, u0, 0), both(t, spikesOn);
        }
    }
    // flesh over all of it, a little raised in the middle
    const D3 mid{cut + 0.10 * size, to.middle(1), to.middle(2)}, up{1, 0, 0};
    const auto flat = [&](const D3& p, int axis) { return (p[size_t(axis)] - to.middle(size_t(axis))) / size * 2; };
    for (int s = 0; s < kSides; ++s) {
        const D3 a = edge(s, cut, -0.02 * size), b = edge(s + 1, cut, -0.02 * size);
        Triangle t{};
        corner(t, 0, mid, up, 0, 0), corner(t, 1, a, up, flat(a, 1), flat(a, 2)), corner(t, 2, b, up, flat(b, 1), flat(b, 2));
        both(t, fleshOn);
    }
    model.extra.push_back(std::move(mesh));
    return true;
}

} // namespace hotd::hotd2
