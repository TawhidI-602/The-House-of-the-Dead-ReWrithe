// HOTD2 add-on: the slugs-hotd2 member (slugs_member.h). How HOTD2 draws its Buyo (Hod2.exe 0x42F7C0 .. 0x430C00):
// it crawls as ONE model (2138) stretched and squashed by a table (60 steps of x, y, z), 0.3 of the way from its own
// size; it drops from the ceiling with 2140..2164 (upright to flat); shot, it splits and leaves the flat open body
// 2170.. in green blood. Here, on HOTD1's slug: crawl = 2138 on the table; spit (HOTD1 rears its head) = the last drop
// frames backwards, 2164 to 2160 (head up, tail down); burst = 2170, its blood in the creature's blood color. The head
// (HOTD2's -z) is turned to HOTD1's (+z), the length is HOTD1's from the antennae to the end of its body (the fine
// hair behind not counted), the belly lies on the floor or wall. Our own code.
#include "addon/hotd2/slugs_member.h"

#include "addon/hotd2/character.h"
#include "addon/hotd2/part_glb.h"
#include "addon/hotd2/part_tris.h"
#include "util/file64.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

namespace hotd::hotd2 {

namespace {

// buyo.bin's models by their place in the file (Hod2.exe's ids 2138.. on the PC; the cartridge numbers them apart)
constexpr const char* kBuyo = "buyo.bin";
constexpr int kCrawl = 0, kDrop = 2, kDropFlat = 26, kSplat = 32;
constexpr int kSplatFlesh = 2, kSplatBlood = 4;   // 2170's green blood: textures 2 and 4 of buyo.bin
constexpr double kStretch = 0.3;        // HOTD2's share of the table's size change (0.8 in one of its scenes)
constexpr uint32_t kFirst = 0x971;      // HOTD1's first crawl step: its size is the Buyo's
constexpr uint32_t kBurst = 0x99F, kSpit = 0x9A0;
constexpr int kCrawlSteps = 44, kSpitSteps = 30;
constexpr double kRear = 4.0;           // the spit rears up to drop frame kDropFlat - 4
constexpr double kBelly = 0.05;         // above the floor, in model units: no flicker against it

std::string hex(uint32_t v)
{
    char s[16];
    std::snprintf(s, sizeof s, "%x", v);
    return s;
}

struct Size {
    double lo = 1e30, hi = -1e30;
    void add(double v) { lo = std::min(lo, v), hi = std::max(hi, v); }
    double length() const { return hi - lo; }
};

// model `a` moved `t` of the way to `b` (the same strips); false: they are not alike
bool between(Model& a, const Model& b, double t)
{
    if (a.chunks.size() != b.chunks.size()) return false;
    for (size_t c = 0; c < a.chunks.size(); ++c) {
        if (a.chunks[c].strips.size() != b.chunks[c].strips.size()) return false;
        for (size_t s = 0; s < a.chunks[c].strips.size(); ++s) {
            std::vector<Vertex>& va = a.chunks[c].strips[s].verts;
            const std::vector<Vertex>& vb = b.chunks[c].strips[s].verts;
            if (va.size() != vb.size()) return false;
            for (size_t i = 0; i < va.size(); ++i)
                for (int k = 0; k < 6; ++k) va[i].v[k] = float(va[i].v[k] + t * (double(vb[i].v[k]) - va[i].v[k]));
        }
    }
    return true;
}

} // namespace

std::vector<uint32_t> slugModelIds()
{
    std::vector<uint32_t> ids;
    for (uint32_t i = 0; i <= uint32_t(kCrawlSteps); ++i) ids.push_back(kFirst + i);   // (99d: a copy of the first step)
    ids.push_back(kBurst);
    for (uint32_t i = 0; i < uint32_t(kSpitSteps); ++i) ids.push_back(kSpit + i);
    return ids;
}

std::vector<std::array<int16_t, 3>> findBuyoCrawl(const uint8_t* p, size_t n)
{
    constexpr size_t kSteps = 60, kPeak = 25, kTail = 55, kBytes = kSteps * 6;
    auto at = [&](size_t off, size_t i, int c) {
        const uint8_t* q = p + off + i * 6 + size_t(c) * 2;
        return int16_t(uint16_t(q[0] | q[1] << 8));
    };
    for (size_t off = 0; p && off + kBytes <= n; off += 2) {
        bool ok = true;
        // one breath: first and last alike, x (width) up to step 25 and down after, y and z the other way round
        for (int c = 0; ok && c < 3; ++c) ok = at(off, 0, c) == at(off, kSteps - 1, c);
        for (size_t i = 0; ok && i + 1 < kSteps; ++i)   // (the last steps settle back: only their range)
            for (int c = 0; ok && c < 3; ++c) {
                const int a = at(off, i, c), b = at(off, i + 1, c);
                ok = a >= 3000 && a <= 20000 && (i >= kTail || ((i < kPeak) == (c == 0) ? b >= a : b <= a));
            }
        ok = ok && at(off, kPeak, 0) - at(off, 0, 0) > 5000;
        if (!ok) continue;
        std::vector<std::array<int16_t, 3>> out(kSteps);
        for (size_t i = 0; i < kSteps; ++i)
            for (int c = 0; c < 3; ++c) out[i][size_t(c)] = at(off, i, c);
        return out;
    }
    return {};
}

BuildResult slugsMember(const Cart& cart, Hotd1Data& h1, const std::filesystem::path& root, const Progress& progress,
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

    const std::string pol = kBuyo;
    auto load = [&](int index) { return loadModel(builder, pol, index); };
    const std::shared_ptr<Model> crawl = load(kCrawl), splat = load(kSplat);
    std::vector<std::shared_ptr<Model>> drop;
    for (int i = 0; i <= int(kRear); ++i) drop.push_back(load(kDropFlat - i));
    if (!crawl || !splat || std::any_of(drop.begin(), drop.end(), [](const auto& m) { return !m; }) || kDropFlat - int(kRear) < kDrop) {
        err = "the cartridge has no Buyo";
        return BuildResult::Failed;
    }

    // HOTD1's size: from the antennae back to the end of the body (the flat fan of hair lies at y = 0)
    const H1Model* h = h1.model(kFirst);
    Size theirs, wide, high;
    if (h)
        for (const H1Triangle& t : h->tris)
            if (std::max({t.p[0][1], t.p[1][1], t.p[2][1]}) > 0.01f)
                for (const auto& p : t.p) wide.add(p[0]), high.add(p[1]), theirs.add(p[2]);
    Size ours, oursWide, oursHigh;
    for (const V3& p : corners(partTriangles(*crawl))) oursWide.add(p[0]), oursHigh.add(p[1]), ours.add(p[2]);
    if (theirs.length() <= 0 || ours.length() <= 0 || oursWide.length() <= 0 || oursHigh.length() <= 0) {
        err = "HOTD1's slug cannot be read";
        return BuildResult::Failed;
    }
    // length and height HOTD1's; the width half way (the Buyo is round, HOTD1's slug wide and flat: all of it would be
    // another creature, none of it a lump half the size when seen from an end)
    const double s = theirs.length() / ours.length();
    const double sx = std::sqrt(s * wide.length() / oursWide.length()), sy = high.length() / oursHigh.length();
    const double back = theirs.hi + s * ours.lo;   // (HOTD2's lo z is the head, put on HOTD1's)

    std::vector<std::array<int16_t, 3>> table;
    {
        const Tables& tb = builder.tables();
        size_t n = 0;
        for (size_t step = 1 << 22; step; step >>= 1)
            if (tb.programBytes(0, n + step)) n += step;
        table = findBuyoCrawl(n ? tb.programBytes(0, n) : nullptr, n);
    }
    if (table.empty()) notes.push_back("Slugs: HOTD2's crawl table was not found: the Buyo slides without stretching.");

    std::string ini = "; HOTD2's Buyo on HOTD1's slugs (built from your own HOTD2 copy; never share)\r\n"
                      "[mod]\r\nname = Slugs\r\nauthor = ReWrithe\r\nversion = 1\r\ntype = models\r\nmodels = both\r\n"
                      "lighting = source\r\n";
    const std::vector<uint32_t> ids = slugModelIds();
    int done = 0;
    for (const uint32_t id : ids) {
        if (progress && !progress(done++, int(ids.size()), "buyo")) return BuildResult::Cancelled;
        std::array<double, 3> k{1, 1, 1};   // the crawl's stretch
        Model shape = *crawl;
        double slide = 0;                   // along HOTD2's z, before scaling
        std::string what;
        if (id == kBurst) {
            shape = *splat, what = "burst";
        } else if (id >= kSpit) {
            const int i = int(id - kSpit);
            const double at = kRear * i / (kSpitSteps - 1);
            const int a = std::min(int(at), int(kRear) - 1);
            shape = *drop[size_t(a)];
            if (!between(shape, *drop[size_t(a + 1)], at - a)) {
                err = "the Buyo's drop frames differ in their strips";
                return BuildResult::Failed;
            }
            Size z, flat;   // the tail stays where it lay
            for (const V3& p : corners(partTriangles(shape))) z.add(p[2]);
            for (const V3& p : corners(partTriangles(*drop[0]))) flat.add(p[2]);
            slide = flat.hi - z.hi;
            what = "spit";
        } else {
            const int step = int(id - kFirst) % kCrawlSteps;
            if (!table.empty()) {
                const double at = double(step) * double(table.size() - 1) / kCrawlSteps;
                const size_t a = size_t(at);
                for (size_t c = 0; c < 3; ++c) {
                    const double v = table[a][c] + (at - double(a)) * (table[a + 1][c] - table[a][c]);
                    k[c] = 1 + (v * 1e-4 - 1) * kStretch;
                }
            }
            what = "crawl";
        }
        const std::vector<PartTri> tris = partTriangles(shape);
        PartExtra extra;   // (the splash and the split body's flesh: blood, in the creature's color)
        if (id == kBurst) extra.bloodTextures = {kSplatFlesh, kSplatBlood};
        const M3 m{{{sx * k[0], 0, 0}, {0, sy * k[1], 0}, {0, 0, -s * k[2]}}};   // (HOTD2's space: z mirrored)
        double low = 1e30;
        for (const V3& p : corners(tris)) low = std::min(low, p[1]);
        const V3 t{0, kBelly - low * sy * k[1], back - slide * s * k[2]};
        const std::string file = "buyo_" + what + "_o" + hex(id) + ".glb";
        if (!writePartGlb(root / "models" / file, files, pol, tris, m, t, "buyo_" + what, err, &extra)) return BuildResult::Failed;
        ini += "\r\n[model]\r\nid = " + hex(id) + "\r\nfile = models\\" + file + "\r\n";
    }
    // the Gallery's own entry, under Creatures: the crawl, four steps of its breath as Motion's poses
    ini += "\r\n[item]\r\nname = Buyo\r\ngroup = creature\r\n";
    for (int i = 0; i < 4; ++i)
        ini += std::string(i ? "step" : "file") + " = models\\buyo_crawl_o" + hex(kFirst + uint32_t(i * kCrawlSteps / 4)) + ".glb\r\n";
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
