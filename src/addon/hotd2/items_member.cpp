// HOTD2 add-on: items-hotd2: HOTD2's life box and coin as HOTD1's life item (model 312) and gold coin (3b5), at HOTD1's
// size and place (HOTD1's model bounds, from `hotd --export-models`). The prototype's worlditempack.py.
#include "addon/hotd2/around.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/small_members.h"

#include <cstdio>

namespace hotd::hotd2 {

BuildResult itemsMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress, std::vector<std::string>&,
                        std::string& err)
{
    struct Item {
        unsigned id;
        const char* stem;
        int model;            // in common.bin
        double lo[3], hi[3];  // HOTD1's model's bounds
        int axis;             // the one scaled to fit: the box's height, the coin's width
    };
    static constexpr Item kItems[] = {{0x312, "life", 477, {-0.635258, -0.7172, -0.419377}, {0.635258, 0.7172, 0.404269}, 1},
                                      {0x3B5, "coin", 475, {-0.55, -0.0361605, -0.523081}, {0.55, 0.0361605, 0.523081}, 0}};
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    std::string ini = "; HOTD2's items, built from your own copy\n[mod]\nname = Items\nauthor = ReWrithe\nversion = 1\n"
                      "type = models\nmodels = both\nlighting = source\n";
    const Xform mirror = [](const std::array<double, 3>& v, bool) { return std::array<double, 3>{v[0], v[1], -v[2]}; };
    int done = 0;
    for (const Item& it : kItems) {
        if (progress && !progress(done++, 2, it.stem)) return BuildResult::Cancelled;
        std::vector<Part> parts;
        if (!cartParts(files, "common.bin", it.model, mirror, parts, err)) return BuildResult::Failed;
        double lo[3], hi[3];
        bounds(parts, lo, hi);
        const int k = it.axis;
        const double s = (it.hi[k] - it.lo[k]) / (hi[k] - lo[k]);
        for (Part& p : parts)
            for (size_t i = 0; i < p.pos.size(); ++i) {
                const size_t a = i % 3;
                p.pos[i] = float((p.pos[i] - (lo[a] + hi[a]) / 2) * s + (it.lo[a] + it.hi[a]) / 2);
            }
        if (!writeParts(root / "models" / (std::string(it.stem) + ".glb"), parts, false, err)) return BuildResult::Failed;
        char line[96];
        std::snprintf(line, sizeof line, "\n[model]\nid = %x\nfile = models\\%s.glb\n", it.id, it.stem);
        ini += line;
    }
    return writeText(root / "mod.ini", ini, err) ? BuildResult::Ok : BuildResult::Failed;
}

} // namespace hotd::hotd2
