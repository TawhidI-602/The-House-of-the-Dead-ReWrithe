// HOTD2 add-on: the per-part zombies (zombie_parts.h). Our own code.
#include "addon/hotd2/zombie_parts.h"
#include "addon/hotd2/cancel.h"

#include "addon/hotd2/character.h"
#include "addon/hotd2/part_fit.h"
#include "addon/hotd2/part_tris.h"
#include "addon/hotd2/part_glb.h"
#include "addon/hotd2/petit_turn.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <set>
#include <string_view>

namespace hotd::hotd2 {

namespace {

constexpr int kShift = 6;   // the prototype's body numbers are THOTD.EXE's: the arcade tables hold 6 entries before them

// every HOTD1 humanoid zombie family, in the order the HOTD2 bodies are shared out; `parts`: replaced part by part
// (the rest get whole rigs: rigs_member.cpp)
struct Family {
    int body;
    const char* name;
    bool parts;
    const char* fixed = nullptr;   // paired by role, not by build
};
constexpr Family kFamilies[] = {
    {5, "zonbichana"}, {6, "zonbisan"}, {10, "zonbimana"}, {18, "miiraa"}, {22, "neil"}, {23, "siriru"}, {25, "haris"},
    {26, "gilmoa"}, {27, "bentry"}, {39, "bentryb"}, {41, "harisb"}, {45, "bentryc"}, {47, "tetuman"}, {51, "kageo2"},
    {52, "gilmoab"}, {55, "miiraab"}, {56, "kageo2b"}, {57, "gilmoac"}, {59, "bentryd"}, {65, "harisc"}, {66, "bentrye"},
    {67, "kageo2c"}, {68, "gilmoad"}, {71, "harisd"}, {80, "miiraac"}, {83, "bentryf"}, {33, "lubin", true, "znonoo"},
    // the little ones by HOTD2's own three little ones (user 2026-12-28: "make sure they are right and accurate to the actual hotd2
    // little creatures"): the knife thrower Drake as Mickey, the ones with the blades as Lance
    {31, "dreik", true, "zsass"}, {53, "moody", true, "zslman"}, {86, "moodyb", true, "zslman"}, {87, "moodyc", true, "zslman"},
    // Rubin, the clawed one: HOTD2's claw zombie (Randy), its own claws (the user, 12-24: wrong textures on him)
    {12, "semusimana", true, "zstin"}};
constexpr const char* kHotd2[] = {"znassb", "znchain", "zndina", "zngold", "znnick", "znnickb", "znsam2", "znsam2b",
                                  "znjikken1", "znjoe", "znkage", "znkager", "znkagex", "znken", "znebi2", "znebi3",
                                  "znebi4", "znele", "znonoo", "znonoopa", "zsass", "zslman", "zstin"};
// the background zombies (types 41-43): 11 parts, no standing frame of their own (petit_turn.h)
constexpr struct { const char* family; const char* body; } kPetit[] = {{"petit", "znsam2"}, {"petit2", "znsam2b"},
                                                                       {"petit3", "znsam2"}};   // (Vincent is David as Ivan is: the user, 2026-12-30)

// Ebitan B (type 4), upper body only: Kageo J, the orange Kageo without legs (the user, 2026-12-30), as the arcade makes
// him: the body of znkager with a torn belly in place of the hips (its program's 0x0C065E9A). Ebitan B's arms and head
// are Ebitan A's models and his chest and hips sit in the same spaces, so the parts are fitted on Ebitan A's body.
constexpr const char* kEbitan = "ebita";
constexpr int kEbitanBody = 3;
constexpr const char* kKageoJ = "znkager";
constexpr int kTornBelly = 8466;
struct HalfPart {
    Role role;
    const char* name;   // HOTD1's model
    int wound;          // 0: whole, 1 / 2: HOTD2's first / second wounded model of the part (they follow it on the cartridge)
};
constexpr HalfPart kEbitanB[] = {
    {kHead, "ebita_aata_CT00a", 0},      {kHead, "ebita_bata_CT00a", 1},      {kHead, "ebita_cata_CT00a", 2},
    {kChest, "ebitb_amun_CT00a", 0},     {kChest, "ebitb_bmun_CT00a", 1},     {kChest, "ebitb_cmun_CT00a", 2},
    {kHips, "ebitb_akos_CT00a", 0},      {kHips, "ebitb_bkos_CT00a", 0},      {kHips, "ebitb_ckos_CT00a", 0},
    {kUpperArmL, "ebita_akal_CT00a", 0}, {kUpperArmR, "ebita_akar_CT00a", 0}, {kUpperArmR, "ebita_bkar_CT00a", 1},
    {kUpperArmR, "ebita_ckar_CT00a", 2}, {kForearmL, "ebita_audl_CT00a", 0},  {kForearmR, "ebita_audr_CT00a", 0},
    {kForearmR, "ebita_budr_CT00a", 1},  {kForearmR, "ebita_cudr_CT00a", 2},  {kHandR, "ebita_ater_CT00a", 0},
    {kHandR, "ebita_bter_CT00a", 1},     {kHandL, "ebita_abul_CT00a", 0},     {kHandL, "ebita_btel_CT00a", 1}};
constexpr const char* kEbitanBHidden[] = {"ebitb_asip_CT00a", "ebitb_maki_CT00a"};   // the tail of his spine, his wrap

// Ebitan A's parts are named in their own way: their roles by the 18-node zombie tree
Role ebitanRole(size_t node)
{
    constexpr Role k[] = {kRoles, kChest, kHead, kUpperArmR, kForearmR, kHandR, kUpperArmL, kForearmL, kHandL, kHips,
                          kThighR, kShinR, kFootR, kRoles, kThighL, kShinL, kFootL, kRoles};
    return node < std::size(k) ? k[node] : kRoles;
}

// this file also holds another zombie's costume (blue sleeves): as a wounded forearm one won the choice below by its
// new pictures, so here a wounded version must keep one of the part's own
constexpr const char* kTwoCostumes = "znonoo.bin";

struct Look {   // one set of triangles that can stand for a part: its own, a damaged one
    int model = 0;
    std::shared_ptr<Model> data;   // owns the chunks the triangles point at
    std::vector<PartTri> tris;
};
struct Part {
    int node = 0;
    std::string pol;
    Look look;
    std::vector<V3> pts;
    V3 world{0, 0, 0};
};

double longest(const std::vector<V3>& v, V3* lowest = nullptr, V3* highest = nullptr)
{
    V3 lo = v[0], hi = v[0];
    for (const V3& p : v)
        for (size_t a = 0; a < 3; ++a) lo[a] = std::min(lo[a], p[a]), hi[a] = std::max(hi[a], p[a]);
    if (lowest) *lowest = lo;
    if (highest) *highest = hi;
    return std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]});
}

std::set<int64_t> pictures(const std::vector<PartTri>& tris)
{
    std::set<int64_t> s;
    for (const PartTri& t : tris) s.insert(t.chunk->texture);
    return s;
}

bool shares(const std::vector<PartTri>& tris, const std::set<int64_t>& own)
{
    for (const int64_t t : pictures(tris))
        if (own.count(t)) return true;
    return false;
}

// HOTD2 model `id` as a look
bool load(const CharacterBuilder& b, int id, Look& out, std::string& pol)
{
    const auto at = b.models().find(id);
    if (at == b.models().end()) return false;
    out.data = loadModel(b, at->second.file, at->second.index);
    if (!out.data) return false;
    pol = at->second.file;
    out.model = id;
    out.tris = partTriangles(*out.data);
    return !out.tris.empty();
}

struct Body2 {
    std::vector<Part> all;                            // every node with a model
    std::map<Role, size_t> parts;                     // the humanoid roles
    std::map<int, std::vector<Look>> variants;        // node -> its damaged versions
};

// HOTD2 body `name` and, with `damage`, the other models of its pol files that sit in a part's space
bool hotd2Body(const CharacterBuilder& b, const std::string& name, bool damage, Body2& out, std::string& err)
{
    const Body* body = b.body(name);
    std::vector<SkelNode> nodes;
    if (!body || !readSkeleton(b.tables().block(), body->root, nodes, err)) return false;
    std::vector<V3> world(nodes.size());
    for (size_t i = 0; i < nodes.size(); ++i) {
        V3 o{0, 0, 0};
        if (i) o = {nodes[i].offset[0], nodes[i].offset[1], nodes[i].offset[2]};
        world[i] = nodes[i].parent >= 0 ? o + world[size_t(nodes[i].parent)] : o;
        Part p;
        if (!nodes[i].model || !load(b, int(nodes[i].model), p.look, p.pol)) continue;
        p.node = int(i);
        p.pts = corners(p.look.tris);
        p.world = world[i];
        const Role role = hotd2Role(int(i));
        if (role != kRoles) out.parts[role] = out.all.size();
        out.all.push_back(std::move(p));
    }
    if (!damage) return true;
    std::vector<std::string> pols;
    for (const Part& p : out.all)
        if (std::find(pols.begin(), pols.end(), p.pol) == pols.end()) pols.push_back(p.pol);
    const std::vector<std::string> names = b.tables().polNames();
    std::set<int> base;
    for (const Part& p : out.all) base.insert(p.look.model);
    for (const std::string& pol : pols) {
        const auto file = std::find(names.begin(), names.end(), pol);
        if (file == names.end()) continue;
        for (const int id : b.tables().modelIdsOfFile(int(file - names.begin()) + 1)) {
            Look v;
            std::string in;
            if (id <= 0 || base.count(id) || !load(b, id, v, in) || in != pol) continue;
            const std::vector<V3> pts = corners(v.tris);
            V3 lo, hi;
            longest(pts, &lo, &hi);
            double best = 1e30;
            int node = -1;
            for (const Part& p : out.all) {
                if (p.pol != pol) continue;
                V3 blo, bhi;
                longest(p.pts, &blo, &bhi);
                double ext = 1e-3, below = 0, above = 0;
                for (size_t a = 0; a < 3; ++a) {
                    ext = std::max(ext, bhi[a] - blo[a]);
                    below = std::max(below, std::fabs(lo[a] - blo[a]));
                    above = std::max(above, std::fabs(hi[a] - bhi[a]));
                }
                const double d = (below + above) / ext;
                const double ratio = double(v.tris.size()) / double(p.look.tris.size());
                if (ratio >= 0.4 && ratio <= 2.5 && d < 0.7 && d < best) best = d, node = p.node;
            }
            if (node >= 0) out.variants[node].push_back(std::move(v));
        }
    }
    return true;
}

struct Names {   // HOTD1's models by name, as the export lists them
    std::map<std::string, uint32_t> byName;
    std::map<uint32_t, std::string> byId;
    explicit Names(Hotd1Data& h1)
    {
        for (const uint32_t id : h1.modelIds()) {
            checkCancel();
            const H1Model* m = h1.model(id);
            if (!m || m->name.empty()) continue;
            byName.emplace(m->name, id);
            byId.emplace(id, m->name);
        }
    }
};

std::vector<V3> vertices(Hotd1Data& h1, uint32_t id)
{
    std::vector<V3> v;
    if (const H1Model* m = h1.model(id))
        for (const H1Triangle& t : m->tris)
            for (const auto& p : t.p) v.push_back({p[0], p[1], p[2]});
    return v;
}

// HOTD1 body `body`'s parts by name, posed standing
bool h1Parts(Hotd1Data& h1, const Names& names, int body, const std::string& prefix, std::vector<H1Part>& out)
{
    std::vector<Frame3> frames;
    if (body >= h1.bodyCount() || !standingFrames(h1, body, frames)) return false;
    const std::vector<H1Node>& nodes = h1.body(body);
    for (size_t i = 0; i < nodes.size(); ++i) {
        // (Moody's second and third kind: the arm's machine is no model of the body, the game draws its frames there)
        const auto machine = names.byName.find(prefix + "_katar_01");
        const uint32_t model = !nodes[i].model && i == 3 && machine != names.byName.end() ? machine->second : nodes[i].model;
        const auto name = names.byId.find(model);
        if (!model || name == names.byId.end()) continue;
        out.push_back({model, name->second, prefix == kEbitan ? ebitanRole(i) : roleOf(name->second, prefix), frames[i]});
    }
    return !out.empty();
}

struct Placed {   // one HOTD1 part replaced
    uint32_t id = 0;
    std::string name;
    size_t part = 0;       // in Body2::all
    const Look* look = nullptr;
    Fit fit;
    uint32_t as = 0;       // not 0: another frame of that part (the same file)
};

struct Built {
    std::vector<Placed> placed;
    std::vector<uint32_t> hidden;
    std::map<Role, Fit> fits;
    double scale = 1;
};

// the parts of HOTD2 body `b2` onto HOTD1 body `body` (buildpack.py build_humanoid)
// ownHands: its hands whatever HOTD1's hold (the little ones: their blades and claws are their hands')
bool fitBody(Hotd1Data& h1, const Names& names, Body2& b2, int body, const std::string& prefix, bool damage, bool ownHands, Built& out)
{
    std::vector<H1Part> parts;
    if (!h1Parts(h1, names, body, prefix, parts)) return false;
    M3 c = bodyAxes(parts);
    std::map<Role, std::vector<const H1Part*>> byRole;
    for (const H1Part& p : parts)
        if (p.role != kRoles) byRole[p.role].push_back(&p);
    std::map<Role, V3> pos1, pos2;
    for (const auto& [role, items] : byRole) pos1[role] = items[0]->frame.p;
    for (const auto& [role, i] : b2.parts) pos2[role] = b2.all[i].world;
    const double s = bodyScale(pos1, pos2);
    out.scale = s;
    const M3 turn = hotd2BodyFrame(pos2);
    c = c * transpose(turn);
    std::map<Role, V3> toes;
    for (const H1Part& p : parts)
        for (const char side : {'l', 'r'})
            if (p.role == kRoles && p.name.find(std::string("saki") + side) != std::string::npos)
                toes[side == 'l' ? kFootL : kFootR] = p.frame.p;
    for (const auto& [role, items] : byRole) {   // (the map runs in the fitting order: a forearm before its hand)
        if (!b2.parts.count(role)) continue;
        const std::vector<V3> dst = vertices(h1, items[0]->id);
        FitInput in;
        in.role = role;
        in.pts = &b2.all[b2.parts[role]].pts;
        in.frame = items[0]->frame;
        in.c = c, in.b2 = turn, in.scale = s;
        in.h1 = &pos1, in.h2 = &pos2, in.dst = &dst;
        if (toes.count(role)) in.toe = &toes[role];
        const Role arm = role == kHandL ? kForearmL : role == kHandR ? kForearmR : kRoles;
        if (arm != kRoles && out.fits.count(arm)) in.parentFrame = &byRole[arm][0]->frame, in.parentRot = &out.fits[arm].rot;
        out.fits[role] = skeletonFit(in);
    }
    bool upright = true;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) upright &= std::fabs(turn.m[i][j] - (i == j ? 1 : 0)) <= 0.1;
    if (upright && out.fits.count(kHips) && out.fits.count(kChest)) {
        Part& hips = b2.all[b2.parts[kHips]];
        closeWaist(hips.look.tris, b2.all[b2.parts[kChest]].look.tris, out.fits[kHips], out.fits[kChest],
                   byRole[kHips][0]->frame, byRole[kChest][0]->frame);
        hips.pts = corners(hips.look.tris);
    }
    std::set<uint32_t> done;
    auto add = [&](uint32_t id, const std::string& name, size_t part, const Look& look, const Fit& fit) {
        if (done.insert(id).second) out.placed.push_back({id, name, part, &look, fit});
    };
    for (const auto& [role, items] : byRole) {
        if (!out.fits.count(role)) continue;
        const size_t at = b2.parts[role];
        const Part& part = b2.all[at];
        const Fit& fit = out.fits[role];
        for (const H1Part* item : items) {
            const std::vector<V3> dst = vertices(h1, item->id);
            if (!ownHands && (role == kHandL || role == kHandR)) {   // a weapon hand: left as HOTD1's
                const double e1 = longest(dst), e2 = longest(part.pts) * s;
                if (e1 > 1.8 * e2 || e1 < 0.45 * e2) continue;
            }
            add(item->id, item->name, at, part.look, fit);
            // a part drawn from a run of models, one a frame (<part>_01 .. _50: Moody's machine arm), and his stretched forearm
            if (const size_t cut = item->name.rfind("_0"); cut != std::string::npos && cut + 3 <= item->name.size())
                for (const auto& [name, id] : names.byName)
                    if (name.size() > cut + 1 && name.compare(0, cut + 1, item->name, 0, cut + 1) == 0 && name[cut + 1] >= '0' && name[cut + 1] <= '9' && done.insert(id).second)
                        out.placed.push_back({id, name, at, &part.look, fit, item->id});
            for (const char* nobi : {"nobi1", "nobi2"})
                if (const auto it = names.byName.find(item->name + nobi); it != names.byName.end() && done.insert(it->second).second)
                    out.placed.push_back({it->second, it->first, at, &part.look, fit, item->id});
            if (!damage) continue;
            // HOTD1's damage models of this part (wounded, the stump) get HOTD2's, placed as the part is
            const std::set<int64_t> base = pictures(part.look.tris);
            const double len = longest(part.pts);
            std::string plain = item->name;
            for (size_t z; (z = plain.find("00a")) != std::string::npos;) plain.erase(z, 3);
            for (const auto& [name, id] : names.byName) {
                if (name.rfind(item->name + "_dam", 0) != 0 && name.rfind(plain + "_dam", 0) != 0 &&
                    name != item->name + "_DD" && name != item->name + "_DD2")
                    continue;
                const bool stump = name.find("_DD") != std::string::npos;
                const Look* pick = nullptr;
                size_t bestNew = 0;
                double bestLen = 0;
                const bool own = part.pol == kTwoCostumes && !stump &&
                                 std::any_of(b2.variants[part.node].begin(), b2.variants[part.node].end(), [&](const Look& v) {
                                     return longest(corners(v.tris)) >= 0.85 * len && shares(v.tris, base);
                                 });
                for (const Look& v : b2.variants[part.node]) {
                    if (own && !shares(v.tris, base)) continue;
                    const double l = longest(corners(v.tris));
                    if ((l < 0.85 * len) != stump) continue;
                    size_t fresh = 0;
                    for (const int64_t t : pictures(v.tris)) fresh += base.count(t) ? 0 : 1;
                    const bool better = !pick || (stump ? l < bestLen
                                                        : fresh > bestNew || (fresh == bestNew && std::fabs(l - len) < std::fabs(bestLen - len)));
                    if (better) pick = &v, bestNew = fresh, bestLen = l;
                }
                if (pick) add(id, name, at, *pick, fit);
            }
        }
    }
    // HOTD1 pieces HOTD2's one-piece parts already have: the toes, coat tails
    std::set<std::string> hiddenNames;
    for (const H1Part& p : parts)
        if (p.role == kRoles && (p.name.find("saki") != std::string::npos || p.name.find("armer") != std::string::npos))
            out.hidden.push_back(p.id), hiddenNames.insert(p.name);
    for (const auto& [name, id] : names.byName)
        for (const std::string& h : hiddenNames)
            if (name.rfind(h + "_", 0) == 0) out.hidden.push_back(id);
    std::sort(out.hidden.begin(), out.hidden.end());
    out.hidden.erase(std::unique(out.hidden.begin(), out.hidden.end()), out.hidden.end());
    out.hidden.erase(std::remove_if(out.hidden.begin(), out.hidden.end(), [&](uint32_t id) { return done.count(id) != 0; }),
                     out.hidden.end());
    return true;
}

double build(const std::vector<V3>& v)   // width over height
{
    V3 lo, hi;
    longest(v, &lo, &hi);
    return (hi[0] - lo[0]) / std::max(hi[1] - lo[1], 1e-6);
}

std::string hex(uint32_t v)
{
    char s[12];
    std::snprintf(s, sizeof s, "%x", unsigned(v));
    return s;
}

struct Writer {
    const CharacterBuilder& builder;
    const std::filesystem::path folder;
    std::string& ini;
    std::string& err;
    std::set<uint32_t> done;
    std::map<uint32_t, std::string> files;

    // model `id` drawn as `as` is
    void same(uint32_t id, uint32_t as, const std::string& comment)
    {
        const auto f = files.find(as);
        if (f == files.end() || !done.insert(id).second) return;
        ini += "\r\n[model]\r\n; " + comment + "\r\nid = " + hex(id) + "\r\nfile = models\\" + f->second + "\r\n";
    }
    bool part(const std::string& label, const std::string& name, uint32_t id, const std::string& pol,
              const std::vector<PartTri>& tris, const Fit& fit, const std::string& comment, const PartExtra* extra = nullptr)
    {
        if (done.count(id)) return true;
        std::string low = name;
        for (char& c : low) c = c == ' ' ? '_' : char(c >= 'A' && c <= 'Z' ? c + 32 : c);
        const std::string file = label + "_" + low + "_o" + hex(id) + ".glb";
        if (!writePartGlb(folder / file, builder.files(), pol, tris, fit.m, fit.t, name, err, extra)) return false;
        done.insert(id);
        files[id] = file;
        ini += "\r\n[model]\r\n; " + comment + "\r\nid = " + hex(id) + "\r\nfile = models\\" + file + "\r\n";
        return true;
    }
};

// the torn belly's upper rim goes on into the chest: no slit when he bends (HOTD1's hips run down their own x)
void rimIntoChest(std::vector<PartTri>& belly, const Fit& fit)
{
    constexpr double kRim = 0.5, kInto = 0.6;
    const M3 back = inverse(fit.m);
    double top = 1e30;
    for (const V3& p : corners(belly)) top = std::min(top, (fit.m * p + fit.t)[0]);
    for (PartTri& t : belly)
        for (V3& p : t.p) {
            V3 v = fit.m * p + fit.t;
            v[0] -= kInto * std::max(1.0 - (v[0] - top) / kRim, 0.0);
            p = back * (v - fit.t);
        }
}

// Kageo J in Ebitan B's place; `missing`: the cartridge or HOTD1 has not what he needs
bool ebitanB(const CharacterBuilder& builder, Hotd1Data& h1, const Names& names, Writer& w, bool& missing)
{
    Body2 b;
    Look belly;
    std::string bellyPol;
    Built built;
    missing = !hotd2Body(builder, kKageoJ, false, b, w.err) || !b.parts.count(kHips) || !load(builder, kTornBelly, belly, bellyPol);
    if (missing) return true;
    Part& hips = b.all[b.parts[kHips]];
    hips.look = std::move(belly), hips.pol = bellyPol, hips.pts = corners(hips.look.tris);
    missing = !fitBody(h1, names, b, kEbitanBody, kEbitan, false, true, built);
    if (missing) return true;
    if (built.fits.count(kHips)) rimIntoChest(b.all[b.parts[kHips]].look.tris, built.fits[kHips]);
    for (const HalfPart& half : kEbitanB) {
        checkCancel();
        const auto id = names.byName.find(half.name);
        if (id == names.byName.end() || !built.fits.count(half.role)) continue;
        const Part& part = b.all[b.parts[half.role]];
        Look wounded;
        std::string pol = part.pol;
        if (half.wound && !load(builder, part.look.model + half.wound, wounded, pol)) continue;
        const Look& look = half.wound ? wounded : part.look;
        if (!w.part("kageoj", half.name, id->second, pol, look.tris, built.fits[half.role],
                    std::string(kKageoJ) + " node " + std::to_string(part.node) + ", model " + std::to_string(look.model) + " -> HOTD1 " + half.name))
            return false;
    }
    return true;
}

} // namespace

bool zombiePartSections(const CharacterBuilder& builder, Hotd1Data& h1, const std::filesystem::path& member,
                        std::string& ini, std::vector<std::string>& notes, std::string& err)
{
    std::error_code ec;
    std::filesystem::create_directories(member / "models", ec);
    if (ec) {
        err = "cannot make the member's models folder: " + ec.message();
        return false;
    }
    const Names names(h1);
    Writer w{builder, member / "models", ini, err, {}};

    // each family gets the HOTD2 zombie closest in build, spread so that neighbouring families differ
    std::map<std::string, double> builds;
    for (const char* z : kHotd2) {
        Body2 b;
        if (!hotd2Body(builder, z, false, b, err)) continue;
        std::vector<V3> pts;
        for (const auto& [role, i] : b.parts)
            for (const V3& p : b.all[i].pts) pts.push_back(p + b.all[i].world);
        if (!pts.empty()) builds[z] = build(pts);
    }
    std::map<std::string, int> used;
    std::vector<std::string> missing;
    bool emptyWritten = false;
    auto hide = [&](uint32_t id) {
        if (!emptyWritten && !writeEmptyGlb(member / "models" / "empty.glb", err)) return false;
        emptyWritten = true;
        if (w.done.insert(id).second) ini += "\r\n[model]\r\nid = " + hex(id) + "\r\nfile = models\\empty.glb\r\n";
        return true;
    };
    for (const Family& f : kFamilies) {
        checkCancel();
        const int body = f.body + kShift;
        std::vector<Frame3> frames;
        if (body >= h1.bodyCount() || !standingFrames(h1, body, frames)) continue;
        std::vector<V3> pts;
        const std::vector<H1Node>& nodes = h1.body(body);
        for (size_t i = 0; i < nodes.size(); ++i) {
            if (!names.byId.count(nodes[i].model)) continue;
            for (const V3& v : vertices(h1, nodes[i].model)) pts.push_back(frames[i].r * v + frames[i].p);
        }
        if (pts.empty()) continue;
        const double own = build(pts);
        const char* pick = nullptr;
        for (const char* z : kHotd2) {
            if (!builds.count(z)) continue;
            if (!pick || used[z] < used[pick] || (used[z] == used[pick] && std::fabs(builds[z] - own) < std::fabs(builds[pick] - own)))
                pick = z;
        }
        if (f.fixed) pick = f.fixed;
        if (!pick) break;
        ++used[pick];
        if (!f.parts) continue;
        Body2 b;
        Built built;
        if (!hotd2Body(builder, pick, true, b, err) || !fitBody(h1, names, b, body, f.name, true, std::string_view(pick).rfind("zs", 0) == 0, built)) {
            missing.push_back(f.name);
            continue;
        }
        for (const Placed& p : built.placed) {
            const Part& part = b.all[p.part];
            if (p.as) {
                w.same(p.id, p.as, std::string(pick) + " -> HOTD1 " + p.name + ", another frame");
                continue;
            }
            if (!w.part(pick, p.name, p.id, part.pol, p.look->tris, p.fit,
                        std::string(pick) + " node " + std::to_string(part.node) + ", model " + std::to_string(p.look->model) +
                            " -> HOTD1 " + p.name))
                return false;
        }
        for (const uint32_t id : built.hidden) {
            if (!hide(id)) return false;
        }
        builder.files().dropCache();
    }

    bool noKageoJ = false;
    if (!ebitanB(builder, h1, names, w, noKageoJ)) return false;
    if (noKageoJ) missing.push_back("ebitb");
    for (const char* name : kEbitanBHidden)
        if (const auto it = names.byName.find(name); !noKageoJ && it != names.byName.end() && !hide(it->second)) return false;
    builder.files().dropCache();

    for (const auto& petit : kPetit) {
        Body2 b;
        const std::string family = petit.family, label = petit.body;
        if (!hotd2Body(builder, label, true, b, err)) {
            missing.push_back(family);
            continue;
        }
        std::vector<std::pair<uint32_t, std::string>> targets;
        for (const auto& [name, id] : names.byName) {
            const bool dead = name.size() >= 3 && name.compare(name.size() - 3, 3, "_DD") == 0;
            if (name.rfind(family + "_", 0) == 0 && !dead) targets.push_back({id, name});
        }
        std::sort(targets.begin(), targets.end());
        for (const auto& [id, name] : targets) {
            checkCancel();
            const Role role = roleOf(name.substr(0, name.find("_dam")), family + "_");
            Fit f;
            if (role == kRoles || !petitTurn(role, f.m) || !b.parts.count(role)) continue;
            f.rot = f.m;
            const Part& part = b.all[b.parts[role]];
            std::vector<PartTri> tris = part.look.tris;
            std::string note = "node " + std::to_string(part.node);
            if (name.find("_dam") != std::string::npos) {
                const std::set<int64_t> base = pictures(part.look.tris);
                const double len = longest(part.pts);
                const Look* pick = nullptr;
                size_t bestNew = 0;
                double bestOff = 0;
                for (const Look& v : b.variants[part.node]) {
                    const double l = longest(corners(v.tris));
                    if (l < 0.85 * len) continue;
                    size_t fresh = 0;
                    for (const int64_t t : pictures(v.tris)) fresh += base.count(t) ? 0 : 1;
                    if (!pick || fresh > bestNew || (fresh == bestNew && std::fabs(l - len) < bestOff))
                        pick = &v, bestNew = fresh, bestOff = std::fabs(l - len);
                }
                if (pick) tris = pick->tris, note = "model " + std::to_string(pick->model) + " (wounded)";
            }
            // HOTD1's far zombies have the hand on the forearm and the foot on the shin
            const Role end = role == kForearmL ? kHandL : role == kForearmR ? kHandR : role == kShinL ? kFootL
                                                                             : role == kShinR ? kFootR : kRoles;
            if (end != kRoles && b.parts.count(end) && b.all[b.parts[end]].pol == part.pol) {
                const Part& q = b.all[b.parts[end]];
                const V3 off = q.world - part.world;
                for (PartTri t : q.look.tris) {
                    for (V3& p : t.p) p = p + off;
                    tris.push_back(t);
                }
                note += " + " + std::to_string(q.node);
            }
            if (role == kChest || role == kHips) {   // HOTD2 fills the waist with a belt: each side's rim runs to the joint
                const M3 im = inverse(f.m);
                double lo = 1e30, own = 1e30;
                for (const V3& p : corners(tris)) lo = std::min(lo, (f.m * p + f.t)[0]);
                for (const V3& p : vertices(h1, id)) own = std::min(own, p[0]);
                own = std::max(-1.1, own);
                if (lo > own + 0.05) {
                    const double pull = lo - own + 0.15;
                    for (PartTri& t : tris)
                        for (V3& p : t.p) {
                            V3 v = f.m * p + f.t;
                            v[0] -= pull * std::min(std::max((lo + 0.8 - v[0]) / 0.8, 0.0), 1.0);
                            p = im * (v - f.t);
                        }
                }
            }
            PartExtra cut;   // (the petit heads' hair fringe: cut out, as the pack has it)
            cut.cutOut = true;
            if (!w.part(label, name, id, part.pol, tris, f, label + " " + note + " -> HOTD1 " + name + ", turned by its shape", &cut))
                return false;
        }
        builder.files().dropCache();
    }
    if (!missing.empty()) {
        std::string list;
        for (const std::string& m : missing) list += (list.empty() ? "" : ", ") + m;
        notes.push_back("These zombies stay HOTD1's (no matching body): " + list + ".");
    }
    return true;
}

} // namespace hotd::hotd2
