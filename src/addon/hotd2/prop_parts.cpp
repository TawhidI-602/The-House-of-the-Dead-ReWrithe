// HOTD2 add-on: the thrown and held things of the zombies (prop_parts.h). Our own code.
#include "addon/hotd2/prop_parts.h"

#include "addon/hotd2/character.h"
#include "addon/hotd2/mesh.h"
#include "addon/hotd2/part_fit.h"
#include "addon/hotd2/part_tris.h"
#include "addon/hotd2/part_glb.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace hotd::hotd2 {

namespace {

// HOTD1 space from HOTD2's: a signed permutation
const M3 kSame{};
const M3 kFist{{{0, -1, 0}, {0, 0, 1}, {-1, 0, 0}}};    // arm -y -> +x, the held blade +z -> +y
const M3 kFlying{{{0, 0, 1}, {1, 0, 0}, {0, 1, 0}}};    // long y -> long z, thin x -> thin y

constexpr uint32_t kAxeHeld[] = {0x5BB, 0x5DA};
constexpr uint32_t kFlightFirst = 0x5BC, kFlightLast = 0x5D9;   // HOTD1's 30 turning frames
// HOTD2's models by where the cartridge keeps them (the cartridge's model table numbers them differently from the PC
// port's, whose numbers the file names keep)
struct Source {
    int model;        // the PC port's number
    const char* pol;
    int index;
};
constexpr Source kAxe{585, "znonoo.bin", 0};

struct Prop {
    uint32_t id;      // HOTD1
    Source source;    // HOTD2
    const M3* turn;
    bool fist;        // a hand on its wrist joint: the part of each near the origin (not the blade)
    const char* what;
};
const Prop kProps[] = {
    {0x175, {8079, "zsass.bin", 16}, &kFlying, false, "Drake's thrown knife (zsass's)"},
    {0x182, {8095, "zsass.bin", 32}, &kFist, true, "Drake's right hand with the knife (zsass)"},
    {0x180, {8091, "zsass.bin", 28}, &kFist, true, "Drake's left hand with the knife (zsass)"},
    {0x183, {7883, "znonoo.bin", 37}, &kFist, false, "Drake's right hand, the knife thrown"},
    {0x181, {7879, "znonoo.bin", 33}, &kFist, false, "Drake's left hand, the knife thrown"},
};

struct Thing {
    std::string pol;
    std::shared_ptr<Model> data;   // owns the chunks the triangles point at
    std::vector<PartTri> tris;
};

bool load(const CharacterBuilder& b, const Source& src, Thing& out)
{
    out.data = loadModel(b, src.pol, src.index);
    if (!out.data) return false;
    out.pol = src.pol;
    out.tris = partTriangles(*out.data);
    return !out.tris.empty();
}

std::vector<V3> points(Hotd1Data& h1, uint32_t id)
{
    std::vector<V3> v;
    if (const H1Model* m = h1.model(id))
        for (const H1Triangle& t : m->tris)
            for (const auto& p : t.p) v.push_back({p[0], p[1], p[2]});
    return v;
}

struct Box {
    V3 lo{0, 0, 0}, hi{0, 0, 0};
    V3 mid() const { return 0.5 * (lo + hi); }
};

// of the points (only those with |y| < 1.2 for a fist)
Box bounds(const std::vector<V3>& v, bool nearJoint = false)
{
    Box b;
    bool any = false;
    for (const V3& p : v) {
        if (nearJoint && !(std::fabs(p[1]) < 1.2)) continue;
        for (size_t a = 0; a < 3; ++a) {
            b.lo[a] = any ? std::min(b.lo[a], p[a]) : p[a];
            b.hi[a] = any ? std::max(b.hi[a], p[a]) : p[a];
        }
        any = true;
    }
    return b;
}

// the rotation and move taking points a onto points b, vertex by vertex (the polar part of their covariance)
bool rigid(const std::vector<V3>& a, const std::vector<V3>& b, M3& r, V3& t)
{
    if (a.empty() || a.size() != b.size()) return false;
    V3 ca{0, 0, 0}, cb{0, 0, 0};
    for (size_t i = 0; i < a.size(); ++i) ca = ca + a[i], cb = cb + b[i];
    ca = (1.0 / double(a.size())) * ca, cb = (1.0 / double(b.size())) * cb;
    M3 x;
    for (auto& row : x.m)
        for (double& v : row) v = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        const V3 p = a[i] - ca, q = b[i] - cb;
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k) x.m[j][k] += q[size_t(j)] * p[size_t(k)];
    }
    for (int it = 0; it < 100; ++it) {   // Newton's iteration for the polar rotation, scaled
        const double d = det(x);
        if (!(std::fabs(d) > 1e-30)) return false;
        const double g = 1.0 / std::cbrt(std::fabs(d));
        const M3 y = transpose(inverse(x));
        double moved = 0;
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k) {
                const double n = 0.5 * (g * x.m[j][k] + y.m[j][k] / g);
                moved = std::max(moved, std::fabs(n - x.m[j][k]));
                x.m[j][k] = n;
            }
        if (moved < 1e-13) break;
    }
    r = x;
    t = cb - r * ca;
    double worst = 0;
    for (size_t i = 0; i < a.size(); ++i) worst = std::max(worst, length(r * a[i] + t - b[i]));
    return det(r) > 0 && worst < 0.02;
}

std::string hex(uint32_t v)
{
    char s[16];
    std::snprintf(s, sizeof s, "%x", v);
    return s;
}

// takes [model] section `id` out of the ini and its file out of the folder
void dropSection(std::string& ini, uint32_t id, const std::filesystem::path& member)
{
    const std::string head = "\r\n[model]\r\n", line = "\r\nid = " + hex(id) + "\r\n";
    for (size_t at = ini.find(head); at != std::string::npos; at = ini.find(head, at + 1)) {
        size_t end = ini.find("\r\n[", at + head.size());
        if (end == std::string::npos) end = ini.size();
        const std::string section = ini.substr(at, end - at) + "\r\n";
        if (section.find(line) == std::string::npos) continue;
        const size_t file = section.find("file = models\\");
        if (file != std::string::npos) {
            const size_t from = file + 14;
            std::error_code ec;
            std::filesystem::remove(member / "models" / section.substr(from, section.find('\r', from) - from), ec);
        }
        ini.erase(at, end - at);
        return;
    }
}

} // namespace

bool propSections(const CharacterBuilder& builder, Hotd1Data& h1, const std::filesystem::path& member, std::string& ini,
                  std::string& err)
{
    std::error_code ec;
    std::filesystem::create_directories(member / "models", ec);

    auto emit = [&](uint32_t id, const Source& src, const Thing& thing, const M3& r, const V3& t, const std::string& what) {
        const std::string file = "prop_" + hex(id) + "_h2_" + std::to_string(src.model) + ".glb";
        if (!writePartGlb(member / "models" / file, builder.files(), thing.pol, thing.tris, r, t, "prop_" + hex(id), err))
            return false;
        dropSection(ini, id, member);
        ini += "\r\n[model]\r\n; HOTD2 model " + std::to_string(src.model) + " (" + thing.pol + ") -> HOTD1 " + hex(id) + ": " +
               what + "\r\nid = " + hex(id) + "\r\nfile = models\\" + file + "\r\n";
        return true;
    };
    auto read = [&](const Source& src, Thing& thing) {
        if (load(builder, src, thing)) return true;
        err = "HOTD2 model " + std::to_string(src.model) + " cannot be read from the cartridge";
        return false;
    };

    // the axe: its head where HOTD1's head is; the flight frames turned as HOTD1's own frames turn
    Thing axe;
    if (!read(kAxe, axe)) return false;
    const double top = bounds(corners(axe.tris)).hi[1];
    for (const uint32_t id : kAxeHeld) {
        const std::vector<V3> p = points(h1, id);
        if (p.empty()) continue;
        if (!emit(id, kAxe, axe, kSame, V3{0, bounds(p).hi[1] - top, 0}, "Cyril's axe")) return false;
    }
    const std::vector<V3> first = points(h1, kFlightFirst);
    if (!first.empty()) {
        const V3 t0{0, bounds(first).hi[1] - top, 0};
        for (uint32_t id = kFlightFirst; id <= kFlightLast; ++id) {
            M3 r;
            V3 t;
            if (!rigid(first, points(h1, id), r, t)) {
                err = "HOTD1's flying axe frame " + hex(id) + " is not its first frame turned";
                return false;
            }
            if (!emit(id, kAxe, axe, r, r * t0 + t, "the flying axe, frame " + std::to_string(id - kFlightFirst))) return false;
        }
    }
    for (const Prop& prop : kProps) {
        const std::vector<V3> q = points(h1, prop.id);
        if (q.empty()) continue;
        Thing thing;
        if (!read(prop.source, thing)) return false;
        std::vector<V3> p = corners(thing.tris);
        for (V3& v : p) v = *prop.turn * v;
        const V3 t = bounds(q, prop.fist).mid() - bounds(p, prop.fist).mid();
        if (!emit(prop.id, prop.source, thing, *prop.turn, t, prop.what)) return false;
    }
    return true;
}

} // namespace hotd::hotd2
