// HOTD2 add-on: the recap's looks on HOTD1's own parts (recap_looks_member.h).
#include "addon/hotd2/recap_looks_member.h"

#include "addon/hotd2/cancel.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/part_glb.h"
#include "addon/hotd2/part_tris.h"
#include "addon/hotd2/shape_fit.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <set>

namespace hotd::hotd2 {

namespace {

struct Look {
    const char* member;
    const char* title;
    const char* body;
    const char* prefixes[2];   // of the HOTD1 parts' names
};
const Look kLooks[] = {
    {"magician-recap", "Bosses: Magician (HOTD1 recap model)", "boss4_hod1", {"boss4_", nullptr}},
    {"hangedman-recap", "Bosses: Hangedman", "boss2_hod1", {"devilon_", "devilonx_"}},
    {"hermit-recap", "Bosses: Hermit", "boss3_hod1", {"boss3_", nullptr}},
    {"samson-recap", "Samson", "samson", {"samson_", nullptr}},
};

const Look* lookOf(const std::string& member)
{
    for (const Look& l : kLooks)
        if (member == l.member) return &l;
    return nullptr;
}

// the Magician's flying flesh bits and the Hermit's syo4x: no part of HOTD2's stands for them (HOTD1's stay)
constexpr const char* kNotBody[] = {"boss4_fhz", "boss4_fkt", "boss4_fmm", "boss4_fud", "boss3_syo4"};

struct Part {
    int node = 0;
    std::string pol;
    std::shared_ptr<Model> model;   // owns the chunks the triangles point at
    std::vector<PartTri> tris;
    std::vector<V3> pts;
};

std::vector<Part> partsOf(PcGame& game, const Body& body, std::string& err)
{
    std::vector<Part> out;
    std::vector<SkelNode> nodes;
    if (!readSkeleton(game.memory(), body.root, nodes, err)) return out;
    for (size_t i = 0; i < nodes.size(); ++i) {
        const auto at = nodes[i].model ? game.models().find(int(nodes[i].model)) : game.models().end();
        if (at == game.models().end()) continue;
        const CartFiles::Pol* pol = game.pol(at->second.file);
        if (!pol || at->second.index < 0 || size_t(at->second.index) >= pol->entries.size()) continue;
        const PolEntry& e = pol->entries[size_t(at->second.index)];
        std::optional<Model> m = parseModel(pol->data, e.root, e.end);
        if (!m) continue;
        Part p;
        p.node = int(i), p.pol = at->second.file, p.model = std::make_shared<Model>(std::move(*m));
        p.tris = partTriangles(*p.model);
        if (p.tris.empty()) continue;
        p.pts = corners(p.tris);
        out.push_back(std::move(p));
    }
    return out;
}

// the Hangedman's wings (user 2026-12-28: "the hangedman recap is missing his recap wings"): a model a frame of their
// flap in both games, 100 of them; HOTD1's first models of his, of the smaller one that carries Sophie off, and of a third
constexpr int kWingFrames = 100;
constexpr uint32_t kWings[] = {0x1401, 0x195F, 0x7CD};
int wingFrame(uint32_t id)
{
    for (const uint32_t first : kWings)
        if (id >= first && id < first + uint32_t(kWingFrames)) return int(id - first);
    return -1;
}

std::vector<Part> wingParts(PcGame& game)
{
    std::vector<Part> out;
    const std::string file = "boss2_hane_hod1.bin";
    const CartFiles::Pol* pol = game.pol(file);
    for (size_t k = 0; pol && k < pol->entries.size() && k < size_t(kWingFrames); ++k) {
        std::optional<Model> m = parseModel(pol->data, pol->entries[k].root, pol->entries[k].end);
        if (!m) return {};
        Part p;
        p.node = int(k), p.pol = file, p.model = std::make_shared<Model>(std::move(*m));
        p.tris = partTriangles(*p.model);
        p.pts = corners(p.tris);
        out.push_back(std::move(p));
    }
    return out;
}

std::vector<V3> h1Points(const H1Model& m)
{
    std::vector<V3> v;
    for (const H1Triangle& t : m.tris)
        for (const auto& p : t.p) v.push_back({p[0], p[1], p[2]});
    return v;
}

std::string lower(std::string s)
{
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return s;
}

} // namespace

bool isRecapLook(const std::string& member) { return lookOf(member) != nullptr; }

BuildResult recapLookMember(const std::string& member, PcGame& game, Hotd1Data& h1, const std::filesystem::path& root,
                            const Progress& progress, std::string& err)
{
    const Look* look = lookOf(member);
    const Body* body = look ? game.body(look->body) : nullptr;
    if (!body) {
        err = look ? std::string(look->body) + " is not in the PC version" : "unknown member " + member;
        return BuildResult::Failed;
    }
    const std::vector<Part> parts = partsOf(game, *body, err);
    if (parts.empty()) {
        if (err.empty()) err = std::string(look->body) + ": no parts can be read";
        return BuildResult::Failed;
    }

    // HOTD1's parts of the boss, by number (a name's first), without the damaged ones and shadows
    std::vector<std::pair<uint32_t, std::string>> targets;
    std::set<std::string> seen;
    for (const uint32_t id : h1.modelIds()) {
        checkCancel();
        const H1Model* m = h1.model(id);
        if (!m || m->name.empty() || !seen.insert(m->name).second) continue;
        bool boss = false;
        for (const char* p : look->prefixes) boss = boss || (p && m->name.rfind(p, 0) == 0);
        const std::string n = lower(m->name);
        for (const char* not_ : {"_dd", "dam", "kage", "_min"}) boss = boss && n.find(not_) == std::string::npos;
        for (const char* bit : kNotBody) boss = boss && m->name.rfind(bit, 0) != 0;
        if (boss && !(member == "hangedman-recap" && wingFrame(id) >= 0)) targets.push_back({id, m->name});
    }
    const std::vector<Part> wings = member == "hangedman-recap" ? wingParts(game) : std::vector<Part>();
    if (member == "hangedman-recap" && wings.size() != size_t(kWingFrames)) {
        err = "the PC version's pol/boss2_hane_hod1.bin cannot be read";
        return BuildResult::Failed;
    }
    for (const uint32_t first : kWings)
        for (int k = 0; k < kWingFrames && !wings.empty(); ++k)
            if (const H1Model* m = h1.model(first + uint32_t(k)); m && !m->tris.empty()) targets.push_back({first + uint32_t(k), "wing" + std::to_string(k)});
    if (targets.empty()) {
        err = "HOTD1's parts of " + std::string(look->body) + " are not there";
        return BuildResult::Failed;
    }
    std::sort(targets.begin(), targets.end());

    std::error_code ec;
    std::filesystem::create_directories(root / "models", ec);
    if (ec) {
        err = "cannot make " + utf8Path(root) + ": " + ec.message();
        return BuildResult::Failed;
    }
    std::string ini = std::string("; ") + look->title + " (built from your own HOTD2 copy; never share)\n[mod]\nname = " +
                      look->title + "\nauthor = ReWrithe\nversion = 1\ntype = models\nmodels = both\n"
                      "; HOTD2's own colors lit by the scene\nlighting = source\n"
                      "; the HOTD1 recap's bodies bleed red at the default color, as in HOTD1\nblood = red\n";
    const M3 mirror{{{1, 0, 0}, {0, 1, 0}, {0, 0, -1}}};
    int done = 0, written = 0;
    for (const auto& [id, name] : targets) {
        if (progress && !progress(done++, int(targets.size()), name)) return BuildResult::Cancelled;
        const H1Model* theirs = h1.model(id);
        const size_t want = theirs->tris.size();
        const std::vector<V3> dst = h1Points(*theirs);
        if (dst.empty()) continue;
        std::vector<const Part*> candidates;
        const int wing = wings.empty() ? -1 : wingFrame(id);
        if (wing >= 0) candidates.push_back(&wings[size_t(wing)]);
        for (const Part& p : parts)
            if (wing < 0 && p.tris.size() == want) candidates.push_back(&p);
        if (candidates.empty())
            for (const Part& p : parts) candidates.push_back(&p);
        const Part* best = nullptr;
        ShapeFit fit;
        double judged = 0;   // whether a part of another triangle count is one at all: by the free fit, when there was one
        for (const Part* p : candidates) {   // in its own place first (HOTD1's part, z negated), else the best fit
            ShapeFit f{mirror, {0, 0, 0}, 0};
            std::vector<V3> turned;
            for (const V3& q : p->pts) turned.push_back(mirror * q);
            f.err = chamfer(spread(turned, 1500), spread(dst, 1500));
            double judge = f.err;
            if (f.err > 0.02) {   // placed by whichever is closer
                const ShapeFit free = shapeFit(p->pts, dst, 1.0);
                judge = free.err;
                if (free.err < f.err) f = free;
            }
            if (!best || f.err < fit.err - 1e-6) best = p, fit = f, judged = judge;
        }
        if (best->tris.size() != want && judged > 0.5) continue;   // (no good match: stays HOTD1's)
        char hexId[16], comment[256];
        std::snprintf(hexId, sizeof hexId, "%x", id);
        const std::string file = std::string(look->body) + "_" + name + "_o" + hexId + ".glb";
        PcGame& from = game;
        PartExtra extra;   // the recap Magician's face: the eye scar is its only blood red (packmark.py)
        extra.markBlood = name == "boss4_kao";
        if (!writePartGlb(root / "models" / file, [&](const std::string& f, int t) { return from.texture(f, t); }, best->pol,
                          best->tris, fit.m, fit.t, name, err, &extra))
            return BuildResult::Failed;
        std::snprintf(comment, sizeof comment, "%s node %d -> HOTD1 %s: same geometry, fit error %.3f", look->body, best->node,
                      name.c_str(), fit.err);
        ini += std::string("\n[model]\n; ") + comment + "\nid = " + hexId + "\nfile = models\\" + file + "\n";
        ++written;
    }
    if (!written) {
        err = "no part of " + std::string(look->body) + " matches HOTD1's";
        return BuildResult::Failed;
    }
    return writeText(root / "mod.ini", ini, err) ? BuildResult::Ok : BuildResult::Failed;
}

} // namespace hotd::hotd2
