// HOTD2 add-on: ranking-hud-hotd2: HOTD2's rank bars (scr_ranking 29..44) as HOTD1's rank rows (sprites s179.. player 1,
// s231.. player 2: each row at its own height in its picture). The lamp going out and the spent rounds stay HOTD1's:
// HOTD2 has no picture of either. The prototype's rankpack.py.
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/mesh.h"
#include "addon/hotd2/small_members.h"

#include <algorithm>
#include <cstdio>

namespace hotd::hotd2 {

BuildResult rankingMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress, std::vector<std::string>&,
                          std::string& err)
{
    static constexpr int kHeights[] = {80, 104, 128, 144, 168, 184, 208, 232};
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    for (int player = 0; player < 2; ++player)
        for (int k = 0; k < 8; ++k) {
            if (progress && !progress(player * 8 + k, 16, "rank bars")) return BuildResult::Cancelled;
            const std::optional<Image> bar = files.texture("scr_ranking.bin", 29 + 2 * k + player);
            int x0 = 1 << 30, y0 = 1 << 30, x1 = -1, y1 = -1;
            if (bar)
                for (int y = 0; y < bar->h; ++y)
                    for (int x = 0; x < bar->w; ++x)
                        if (bar->rgba[4 * size_t(y * bar->w + x) + 3] > 127)
                            x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
            Image out{224, kHeights[k], std::vector<uint8_t>(size_t(224 * kHeights[k]) * 4, 0)};
            const int left = 13, top = out.h - 25, w = x1 - x0 + 1, h = y1 - y0 + 1;
            if (x1 < 0 || left + w > out.w || top + h > out.h) {
                err = "rank bar " + std::to_string(29 + 2 * k + player) + " of scr_ranking.bin cannot be read";
                return BuildResult::Failed;
            }
            for (int y = 0; y < h; ++y)
                std::copy_n(&bar->rgba[4 * size_t((y0 + y) * bar->w + x0)], 4 * size_t(w),
                            &out.rgba[4 * size_t((top + y) * out.w + left)]);
            char name[32];
            std::snprintf(name, sizeof name, "ranking_s%03x.png", (player ? 0x231 : 0x179) + k);
            if (!writePng(root / "hud" / name, out, err)) return BuildResult::Failed;
        }
    const char* ini = "; HOTD2's rank bars, built from your own copy\n[mod]\nname = Ranking Bars\nauthor = ReWrithe\nversion = 1\n"
                      "type = textures\nmodels = both\n";
    return writeText(root / "mod.ini", ini, err) ? BuildResult::Ok : BuildResult::Failed;
}

} // namespace hotd::hotd2
