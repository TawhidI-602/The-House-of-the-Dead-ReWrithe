// HOTD2 add-on: the corpses-hotd2 member (corpses_member.h). Each corpse is a civilian's rig posed at the last frame of
// one of its death clips, laid on a flat floor, mirrored into HOTD1's space and put onto HOTD1's corpse (long axis, head
// on HOTD1's eyes, floor, HOTD1's length). HOTD1's own blood pool polygons stay, under the export's material name, so
// the game draws them with its own picture. Our own code.
#include "addon/hotd2/uv_mirror.h"
#include "addon/hotd2/corpses_member.h"

#include "addon/hotd2/character.h"
#include "addon/hotd2/character_passes.h"
#include "addon/hotd2/no_children.h"
#include "addon/hotd2/still_figure.h"
#include "util/file64.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

namespace hotd::hotd2 {

namespace {

// the civilians the pack already puts on HOTD1's male researchers; poses picked by eye from the death clips' last
// frames to match each HOTD1 corpse, without a waist gap
struct Corpse {
    uint32_t id;
    const char* name;   // HOTD1's arcade model
    const char* body;
    const char* clip;   // by its label, family and place (the motion number after them is the cartridge's own)
};
constexpr Corpse kCorpses[] = {
    {0x5E4, "sitai_ken_a_o05e4", "hito_man", "death_people_19_"},
    {0x5E5, "sitai_ken_aa_o05e5", "hito_man", "death_people_19_"},
    {0x5E6, "sitai_ken_b_o05e6", "hito_man2", "death_people_45_"},
    {0x5E7, "sitai_ken_bb_o05e7", "hito_man2", "death_people_45_"},
    {0x5E8, "sitai_ken_c_o05e8", "hito_manbest", "death_people_24_"},
    {0x5E9, "sitai_ken_cc_o05e9", "hito_manbest", "death_people_24_"},
};

struct Posed {
    std::vector<StillPrim> prims;
    V3 head{0, 0, 0};   // the head joint
};

// the rotation that lays the points down on a floor from the way they are: the body turns, as a stiff body falling on
// the floor would, until its middle rests over its contacts
M3 settle(const std::vector<V3>& a)
{
    V3 c{0, 0, 0};
    for (const V3& v : a) c = c + v;
    c = (1.0 / double(a.size())) * c;
    std::vector<V3> p(a.size()), q(a.size());
    for (size_t i = 0; i < a.size(); ++i) p[i] = a[i] - c;
    M3 m;
    double step = 0.02;
    for (int it = 0; it < 4000; ++it) {
        double lo = 1e300;
        for (size_t i = 0; i < p.size(); ++i) q[i] = m * p[i], lo = std::min(lo, q[i][1]);
        V3 d{0, 0, 0};
        size_t near = 0;
        for (const V3& v : q)
            if (v[1] < lo + 0.02) d = d + v, ++near;
        d = (-1.0 / double(near)) * d;   // from the contacts to under the middle: it tips that way
        const double n = std::sqrt(d[0] * d[0] + d[2] * d[2]);
        if (n < 1e-3 || step < 1e-5) break;
        const V3 ax{d[2] / n, 0, -d[0] / n};
        const M3 k{{{0, -ax[2], ax[1]}, {ax[2], 0, -ax[0]}, {-ax[1], ax[0], 0}}};
        const M3 kk = k * k;
        M3 turn;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                turn.m[i][j] = (i == j ? 1.0 : 0.0) + std::sin(step) * k.m[i][j] + (1 - std::cos(step)) * kk.m[i][j];
        const M3 t = turn * m;
        double tl = 1e300;
        for (const V3& v : p) tl = std::min(tl, (t * v)[1]);
        if (tl > lo + 1e-7) m = t;   // (the middle sinks: the lowest corner is nearer to it)
        else step *= 0.5;
    }
    return m;
}

// the body's mesh and belt at the clip's last frame, mirrored into HOTD1's space and settled on the floor
bool pose(const CharacterModel& model, const std::string& clipName, Posed& out, std::string& found, std::string& err)
{
    const auto clip = std::find_if(model.clips.begin(), model.clips.end(), [&](const CharClip& c) { return c.name.rfind(clipName, 0) == 0; });
    if (clip == model.clips.end() || clip->frames < 1) {
        err = model.body + " has no clip " + clipName;
        return false;
    }
    found = clip->name;
    const std::vector<Affine> world = worldOf(model, clipLocals(model, *clip, size_t(clip->frames - 1)));
    out.prims = skinned(model, world);

    std::vector<V3> all;
    for (const StillPrim& p : out.prims) all.insert(all.end(), p.p.begin(), p.p.end());
    if (all.empty()) {
        err = model.body + " has no mesh";
        return false;
    }
    const M3 lay = settle(all);
    for (StillPrim& p : out.prims) {
        for (V3& v : p.p) v = lay * v;
        for (V3& v : p.n) {
            v = lay * v;
            v = (1.0 / std::max(length(v), 1e-9)) * v;
        }
    }
    const auto head = std::find_if(model.nodes.begin(), model.nodes.end(), [](const CharNode& n) { return n.name == "02_head"; });
    if (head == model.nodes.end()) {
        err = model.body + " has no head";
        return false;
    }
    V3 h = world[size_t(head - model.nodes.begin())].t;
    h[0] = -h[0];
    out.head = lay * h;
    return true;
}

// centre (x, z), the unit long axis (x, z) pointing to the head's end, and the length along it
struct Lie {
    double cx = 0, cz = 0, ax = 1, az = 0, length = 0;
};
Lie lie(const std::vector<V3>& p, const V3& head)
{
    Lie l;
    for (const V3& v : p) l.cx += v[0], l.cz += v[2];
    l.cx /= double(p.size()), l.cz /= double(p.size());
    double xx = 0, xz = 0, zz = 0;
    for (const V3& v : p) {
        const double x = v[0] - l.cx, z = v[2] - l.cz;
        xx += x * x, xz += x * z, zz += z * z;
    }
    const double angle = 0.5 * std::atan2(2 * xz, xx - zz);   // of the largest eigenvector
    l.ax = std::cos(angle), l.az = std::sin(angle);
    if ((head[0] - l.cx) * l.ax + (head[2] - l.cz) * l.az < 0) l.ax = -l.ax, l.az = -l.az;
    double lo = 1e300, hi = -1e300;
    for (const V3& v : p) {
        const double s = (v[0] - l.cx) * l.ax + (v[2] - l.cz) * l.az;
        lo = std::min(lo, s), hi = std::max(hi, s);
    }
    l.length = hi - lo;
    return l;
}

struct Hotd1Corpse {
    std::vector<V3> body;   // every corner but the pool's
    std::vector<StillPool> pool;
    V3 head{0, 0, 0};       // the eyes
    double floor = 0;
};

bool hotd1Corpse(Hotd1Data& h1, uint32_t id, Hotd1Corpse& out)
{
    const H1Model* m = h1.model(id);
    if (!m) return false;
    std::map<std::string, StillPool> pools;                        // (by name: the export's primitive order)
    std::map<std::string, std::pair<V3, size_t>> eyes;
    for (const H1Triangle& t : m->tris) {
        const std::string& name = m->materials[size_t(t.material)].name;
        const bool pool = name.size() > 4 && name.compare(name.size() - 4, 4, "-c85") == 0;
        for (int k = 0; k < 3; ++k) {
            const V3 v{t.p[k][0], t.p[k][1], t.p[k][2]};
            if (pool) {
                StillPool& p = pools[name];
                p.material = name;
                p.p.push_back(v);
                p.uv.push_back(t.uv[k][0]), p.uv.push_back(1.f - t.uv[k][1]);
                continue;
            }
            out.body.push_back(v);
            if (name.rfind("colour_311", 0) == 0) {
                auto& e = eyes.emplace(name, std::make_pair(V3{0, 0, 0}, size_t(0))).first->second;
                e.first = e.first + v, ++e.second;
            }
        }
    }
    if (out.body.empty() || eyes.empty()) return false;
    out.head = (1.0 / double(eyes.begin()->second.second)) * eyes.begin()->second.first;
    out.floor = 1e300;
    for (const V3& v : out.body) out.floor = std::min(out.floor, v[1]);
    for (auto& [name, p] : pools) out.pool.push_back(std::move(p));
    return true;
}

struct Placement {
    double scale = 1, turn = 0;   // degrees
};

bool writeCorpse(const CharacterModel& model, const Posed& posed, const Hotd1Corpse& h1, uint32_t id,
                 bool pool, const std::filesystem::path& path, Placement& at, std::string& err)
{
    std::vector<V3> all;
    for (const StillPrim& p : posed.prims) all.insert(all.end(), p.p.begin(), p.p.end());
    const Lie a = lie(h1.body, h1.head), b = lie(all, posed.head);
    const double k = std::min(std::max(a.length / b.length, 0.85), 1.2);
    const double angle = std::atan2(a.az, a.ax) - std::atan2(b.az, b.ax);   // HOTD2's axis onto HOTD1's
    const double ca = std::cos(angle), sa = std::sin(angle);
    const M3 r{{{ca, 0, -sa}, {0, 1, 0}, {sa, 0, ca}}};
    double y0 = 1e300;
    for (const V3& v : all) y0 = std::min(y0, v[1]);
    const V3 origin{b.cx, y0, b.cz};
    // the head on HOTD1's head: HOTD1 lays the head in the pool, the body away from it
    const V3 hd = k * (r * (posed.head - origin));
    const V3 move{h1.head[0] - hd[0], h1.floor, h1.head[2] - hd[2]};
    at = {k, angle * 180.0 / 3.14159265358979323846};

    std::vector<StillPrim> placed = posed.prims;
    for (StillPrim& p : placed) {
        for (V3& v : p.p) v = k * (r * (v - origin)) + move;
        for (V3& v : p.n) v = r * v;
    }
    char name[32];
    std::snprintf(name, sizeof name, "corpse_%x", unsigned(id));
    return writeStill(model, placed, pool ? h1.pool : std::vector<StillPool>(), name, path, err);
}

} // namespace

BuildResult corpsesMember(const Cart& cart, Hotd1Data& h1, const std::filesystem::path& root, const Progress& progress,
                          std::vector<std::string>& notes, std::string& err)
{
    std::error_code ec;
    std::filesystem::create_directories(root / "models", ec);
    if (ec) {
        err = "cannot make the member's models folder: " + ec.message();
        return BuildResult::Failed;
    }
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    CharacterBuilder builder(cart, files);
    std::string ini = "; HOTD2 civilians in HOTD2's own death poses as HOTD1's dead civilians (built from your own HOTD2 copy;\r\n"
                      "; never share). The blood variants keep HOTD1's own pool polygons.\r\n[mod]\r\n"
                      "name = Dead Civilians\r\nauthor = ReWrithe\r\nversion = 1\r\ntype = models\r\nmodels = both\r\n"
                      "lighting = source\r\n";
    const int total = int(std::size(kCorpses));
    for (int i = 0; i < total; ++i) {
        const Corpse& c = kCorpses[i];
        if (progress && !progress(i, total, c.name)) return BuildResult::Cancelled;
        if (isChildBody(c.body)) {
            err = std::string("a child's body is in the corpse list: ") + c.body;
            return BuildResult::Failed;
        }
        const Body* body = builder.body(c.body);
        if (!body) {
            err = std::string("the cartridge has no body ") + c.body;
            return BuildResult::Failed;
        }
        CharacterModel model;
        CharacterStats stats;
        if (!builder.build(*body, model, stats, err)) return BuildResult::Failed;
        skinWaist(model);
        if (!chestUnderHips(model, err)) return BuildResult::Failed;
        redBlood(model);
        labelClips(model);   // (the clips are named by what they show)
        model = bakeMirrors(model);
        Posed posed;
        std::string clip;
        if (!pose(model, c.clip, posed, clip, err)) return BuildResult::Failed;
        Hotd1Corpse old;
        if (!hotd1Corpse(h1, c.id, old)) {
            err = std::string("HOTD1's corpse cannot be read: ") + c.name;
            return BuildResult::Failed;
        }
        // the arcade models keep HOTD1's pool polygons; the PC models' take none (the PC version draws its pools itself).
        // Both lie where the arcade's corpse does: only HOTD1's arcade files are read here
        size_t tris = 0;
        for (const StillPool& p : old.pool) tris += p.p.size() / 3;
        for (const bool pool : {true, false}) {
            const char* models = pool ? "arcade" : "pc";
            char file[64];
            std::snprintf(file, sizeof file, "corpse_%04x_%s.glb", unsigned(c.id), models);
            Placement at;
            if (!writeCorpse(model, posed, old, c.id, pool, root / "models" / file, at, err)) return BuildResult::Failed;
            char text[512];
            std::snprintf(text, sizeof text,
                          "\r\n[model]\r\n; %s <- HOTD2 %s, last frame of %s (x%.2f, turned %.0f deg, %zu pool triangles of HOTD1)\r\n"
                          "id = %x\r\nfile = models\\%s\r\nmodels = %s\r\n",
                          c.name, c.body, clip.c_str(), at.scale, at.turn, pool ? tris : size_t(0), unsigned(c.id), file, models);
            ini += text;
        }
        files.dropCache();
    }
    const std::u8string u = (root / "mod.ini").u8string();
    std::FILE* f = hotd::fopenLong(std::string(u.begin(), u.end()), "wb");
    const bool ok = f && std::fwrite(ini.data(), 1, ini.size(), f) == ini.size();
    if (!f || std::fclose(f) != 0 || !ok) {
        err = "cannot write the member's mod.ini";
        return BuildResult::Failed;
    }
    return BuildResult::Ok;
}

} // namespace hotd::hotd2
