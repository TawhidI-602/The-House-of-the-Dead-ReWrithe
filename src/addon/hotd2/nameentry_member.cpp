// HOTD2 add-on: name-entry-hotd2: HOTD1's name entry models (ac8..af4: the line, the cursor, . - ? !, back, forward, END,
// 0..9, A..Z) as HOTD2's ink handwriting (nment.bin, the dark hatched set, which has no W: its M turned half round) at
// HOTD2's one size, its desk and notebook behind the keys (f2b10300), and the players' photos and places (f2b10301..).
// `name_entry = hotd2` on A lays the keys out as HOTD2 does. The prototype's nameentrypack.py.
#include "addon/hotd2/around.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/nameentry_page.h"
#include "addon/hotd2/small_members.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

namespace hotd::hotd2 {

namespace {

constexpr int kLetters[26] = {84,  90,  92,  94,  96,  102, 104, 106, 110, 112, 114, 116, 118,
                              120, 123, 125, 129, 133, 135, 137, 139, 143, 118, 147, 149, 155};
constexpr int kDigits[10] = {62, 66, 68, 70, 72, 74, 76, 78, 80, 82};
constexpr int kMarks[7] = {127, 108, 131, 100, 151, 153, 98};   // ids aca..
constexpr unsigned kW = 0xADB + 22;
constexpr int kLine = 141, kCursor = 145;
constexpr double kQuad = 2.87;                                  // model units a HOTD2 letter quad is high
constexpr double kCentre[2] = {-0.06, -0.205};                  // HOTD1's letters' middle
constexpr double kLineAt[2] = {0.0, -2.30};                     // HOTD1's line under a letter
constexpr double kCursorWide = 1.91;

// the bounds of the glyph's opaque texels on its flat model: {x0, y0, x1, y1}
bool ink(const std::vector<Part>& parts, double b[4])
{
    b[0] = b[1] = 1e300, b[2] = b[3] = -1e300;
    for (const Part& p : parts) {
        const size_t n = p.corners();
        if (!p.img || !n) continue;
        double tmin[2] = {1e300, 1e300};
        for (size_t i = 0; i < n; ++i)
            for (size_t a = 0; a < 2; ++a) tmin[a] = std::min(tmin[a], double(p.uv[2 * i + a]));
        double ata[3][3] = {}, atb[3][2] = {};   // least squares: {u, v, 1} -> {x, y}
        for (size_t i = 0; i < n; ++i) {
            const double r[3] = {p.uv[2 * i] - std::floor(tmin[0] + 1e-6), p.uv[2 * i + 1] - std::floor(tmin[1] + 1e-6), 1.0};
            for (int x = 0; x < 3; ++x) {
                for (int y = 0; y < 3; ++y) ata[x][y] += r[x] * r[y];
                for (int k = 0; k < 2; ++k) atb[x][k] += r[x] * p.pos[3 * i + size_t(k)];
            }
        }
        for (int c = 0; c < 3; ++c) {
            if (std::fabs(ata[c][c]) < 1e-12) return false;
            for (int r = 0; r < 3; ++r) {
                if (r == c) continue;
                const double f = ata[r][c] / ata[c][c];
                for (int k = 0; k < 3; ++k) ata[r][k] -= f * ata[c][k];
                for (int k = 0; k < 2; ++k) atb[r][k] -= f * atb[c][k];
            }
        }
        const Image& img = *p.img;
        int x0 = img.w, y0 = img.h, x1 = -1, y1 = -1;
        for (int y = 0; y < img.h; ++y)
            for (int x = 0; x < img.w; ++x)
                if (img.rgba[4 * size_t(y * img.w + x) + 3] >= 128)
                    x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
        if (x1 < 0) continue;
        for (double u : {double(x0) / img.w, double(x1 + 1) / img.w})
            for (double v : {double(y0) / img.h, double(y1 + 1) / img.h})
                for (int k = 0; k < 2; ++k) {
                    const double q = u * atb[0][k] / ata[0][0] + v * atb[1][k] / ata[1][1] + atb[2][k] / ata[2][2];
                    b[k] = std::min(b[k], q), b[k + 2] = std::max(b[k + 2], q);
                }
    }
    return b[0] <= b[2] && b[1] <= b[3];
}

void moved(std::vector<Part>& parts, double scale, double fx, double fy, const double to[2])
{
    for (Part& p : parts)
        for (size_t i = 0; i < p.pos.size(); ++i) {
            const size_t a = i % 3;
            p.pos[i] = float((p.pos[i] - (a == 0 ? fx : a == 1 ? fy : 0.0)) * scale + (a < 2 ? to[a] : 0.0));
        }
}

} // namespace

BuildResult nameEntryMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress, std::vector<std::string>&,
                            std::string& err)
{
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    // HOTD1's model id -> nment.bin model
    std::map<unsigned, int> ids;
    for (int i = 0; i < 26; ++i) ids[0xADB + unsigned(i)] = kLetters[i];
    for (int i = 0; i < 10; ++i) ids[0xAD1 + unsigned(i)] = kDigits[i];
    for (int i = 0; i < 7; ++i) ids[0xACA + unsigned(i)] = kMarks[i];
    ids[0xAC8] = kLine, ids[0xAC9] = kCursor;
    // turned as HOTD1's letters are (the game turns them half round: x mirrored here)
    const Xform glyphSpace = [](const std::array<double, 3>& v, bool) { return std::array<double, 3>{-v[0], v[1], v[2]}; };
    auto glyph = [&](int index, std::vector<Part>& out) { return cartParts(files, "nment.bin", index, glyphSpace, out, err); };
    std::vector<Part> a;
    if (!glyph(kLetters[0], a)) return BuildResult::Failed;
    double lo[3], hi[3];
    bounds(a, lo, hi);
    const double scale = kQuad / (hi[1] - lo[1]);

    std::string ini = "; HOTD2's name entry, built from your own copy\n[mod]\nname = Name Entry Letters\nauthor = ReWrithe\n"
                      "version = 1\ntype = models\nmodels = arcade\nlighting = flat\n";
    char line[128], name[32];
    int done = 0;
    for (const auto& [id, index] : ids) {
        if (progress && !progress(done++, 56, "name entry")) return BuildResult::Cancelled;
        std::vector<Part> p;
        if (!glyph(index, p)) return BuildResult::Failed;
        double box[4];
        if (id == 0xAC8 || id == 0xAC9) {
            if (!ink(p, box)) {
                err = "name entry: nment.bin model " + std::to_string(index) + " has no ink";
                return BuildResult::Failed;
            }
            static constexpr double kZero[2] = {0, 0};
            moved(p, id == 0xAC8 ? scale : kCursorWide / (box[2] - box[0]), (box[0] + box[2]) / 2, (box[1] + box[3]) / 2,
                  id == 0xAC8 ? kLineAt : kZero);
        } else {   // about the quad's middle (HOTD2's baseline and sizes stay)
            bounds(p, lo, hi);
            moved(p, scale, (lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, kCentre);
            if (id == kW) {   // about the middle of its ink, so it stands on the letters' line
                if (!ink(p, box)) {
                    err = "name entry: the letter W has no ink";
                    return BuildResult::Failed;
                }
                for (Part& part : p)
                    for (size_t i = 0; i < part.pos.size(); ++i)
                        if (i % 3 < 2) part.pos[i] = float(-part.pos[i] + (i % 3 == 0 ? box[0] + box[2] : box[1] + box[3]));
            }
        }
        std::snprintf(name, sizeof name, "name_%03x.glb", id);
        if (!writeParts(root / "models" / name, p, false, err)) return BuildResult::Failed;
        std::snprintf(line, sizeof line, "\n[model]\n; nment.bin model %d\nid = %x\nfile = models\\%s\n", index, id, name);
        ini += line;
        if (id == 0xADB) ini += "name_entry = hotd2\n";
    }

    // HOTD2's screen as one flat picture in HOTD1's pixels (x -248 .. 248, y up), twice the arcade's resolution
    if (progress && !progress(done++, 56, "name entry page")) return BuildResult::Cancelled;
    Part page;
    page.img.emplace();
    if (!nameEntryPage(files, 992, 768, *page.img, err)) return BuildResult::Failed;
    static constexpr float kAt[6][2] = {{-248, 192}, {248, 192}, {248, -192}, {-248, 192}, {248, -192}, {-248, -192}};
    static constexpr float kUv[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
    for (int i = 0; i < 6; ++i) {
        page.pos.insert(page.pos.end(), {kAt[i][0], kAt[i][1], 0.f});
        page.nrm.insert(page.nrm.end(), {0.f, 0.f, -1.f});
        for (float t : kUv[i]) page.uv.push_back(t * 0.999f + 0.0005f);
    }
    if (!writeParts(root / "models" / "name_page.glb", {page}, false, err)) return BuildResult::Failed;
    ini += "\n[model]\n; HOTD2's desk and open notebook, drawn from your own copy\nid = f2b10300\nfile = models\\name_page.glb\n";

    // the players' photos (ranking.bin 11, 12) and the places (nment.bin "1st" .. "10th"), in HOTD1's pixels, at their
    // size on HOTD2's screen (photos at size 0.2 and z -4.8, places at 0.45 and -4.85)
    static constexpr int kPlaces[10] = {45, 47, 49, 51, 53, 55, 57, 59, 61, 65};
    struct Mark {
        unsigned id;
        const char* file;
        int index;
        double size;
    };
    std::vector<Mark> marks{{0xF2B10301, "ranking.bin", 11, 0.2 * 640.208 / 4.8}, {0xF2B10302, "ranking.bin", 12, 0.2 * 640.208 / 4.81}};
    for (int r = 0; r < 10; ++r) marks.push_back({0xF2B10310u + unsigned(r), "nment.bin", kPlaces[r], 0.45 * 640.208 / 4.85});
    const Xform screen = [](const std::array<double, 3>& v, bool normal) { return std::array<double, 3>{v[0], v[1], normal ? -1.0 : 0.0}; };
    for (const Mark& m : marks) {
        if (progress && !progress(done++, 56, "name entry places")) return BuildResult::Cancelled;
        std::vector<Part> p;
        if (!cartParts(files, m.file, m.index, screen, p, err)) return BuildResult::Failed;
        bounds(p, lo, hi);
        const double k[3] = {m.size * (496.0 / 640), m.size * (384.0 / 480), m.size};
        for (Part& part : p)
            for (size_t i = 0; i < part.pos.size(); ++i)
                part.pos[i] = float((part.pos[i] - (lo[i % 3] + hi[i % 3]) / 2) * k[i % 3]);
        std::snprintf(name, sizeof name, "name_%x.glb", m.id);
        if (!writeParts(root / "models" / name, p, false, err)) return BuildResult::Failed;
        std::snprintf(line, sizeof line, "\n[model]\nid = %x\nfile = models\\%s\n", m.id, name);
        ini += line;
    }
    return writeText(root / "mod.ini", ini, err) ? BuildResult::Ok : BuildResult::Failed;
}

} // namespace hotd::hotd2
