// HOTD2 add-on: subtitle-font-hotd2: HOTD2's English subtitle letters (scr_jimaku_e: 73 pictures of 16 x 32, white with a
// dark edge) as a TrueType font: each letter's white fill becomes rectangles (one a run of pixels); the dark edge is the
// game's to draw. The pictures' order was read by eye. The prototype's subfont.py.
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/mesh.h"
#include "addon/hotd2/small_members.h"
#include "addon/hotd2/ttf.h"

#include <algorithm>
#include <fstream>
#include <string_view>

namespace hotd::hotd2 {

namespace {

constexpr std::u32string_view kOrder = U"0123456789A'B!\u203c\u00b7C~,DEFGH?I\"JK/LMNOP.\u2025QRSabcdefghijklmnopqrstuvwxyzTUVWXYZ";
constexpr int kUnit = 32;   // font units a pixel (1024 a 32-pixel cell)

} // namespace

BuildResult subtitleFontMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress,
                               std::vector<std::string>&, std::string& err)
{
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    const int n = int(kOrder.size());
    std::vector<Image> fills;
    for (int i = 0; i < n; ++i) {
        if (progress && !progress(i, n, "subtitle letters")) return BuildResult::Cancelled;
        std::optional<Image> im = files.texture("scr_jimaku_e.bin", i);
        if (!im) {
            err = "letter " + std::to_string(i) + " of scr_jimaku_e.bin cannot be read";
            return BuildResult::Failed;
        }
        fills.push_back(std::move(*im));
    }
    auto filled = [](const Image& im, int x, int y) {
        const uint8_t* p = &im.rgba[4 * size_t(y * im.w + x)];
        return p[3] > 127 && p[0] + p[1] + p[2] > 420;
    };
    // the baseline: the lowest row of the capitals' fill (the median; Q and J hang below)
    std::vector<int> low;
    for (char32_t c : std::u32string_view(U"ABCDEFGHIKLMNOPRSTUVWXYZ")) {
        const Image& im = fills[kOrder.find(c)];
        int row = 0;
        for (int y = 0; y < im.h; ++y)
            for (int x = 0; x < im.w; ++x)
                if (filled(im, x, y)) row = y;
        low.push_back(row);
    }
    std::sort(low.begin(), low.end());
    const int base = (low[low.size() / 2 - 1] + low[low.size() / 2]) / 2 + 1;

    TtfFont font;
    font.family = "HOTD2 Subtitles", font.postScript = "HOTD2Subtitles-Regular";
    font.unique = "ReWrithe: HOTD2 Subtitles Regular: 1.0";
    font.ascent = base * kUnit, font.descent = (32 - base) * kUnit;
    font.glyphs.push_back({0, 384, 0, {{0, 0, 320, 640}}});
    font.glyphs.push_back({U' ', kUnit * 7, 0, {}});
    for (int i = 0; i < n; ++i) {
        const Image& im = fills[size_t(i)];
        int x0 = im.w, x1 = -1;
        for (int y = 0; y < im.h; ++y)
            for (int x = 0; x < im.w; ++x)
                if (filled(im, x, y)) x0 = std::min(x0, x), x1 = std::max(x1, x);
        TtfGlyph g{kOrder[size_t(i)], 0, kUnit, {}};
        g.advance = ((x1 < 0 ? 6 : x1 - x0 + 1) + 3) * kUnit;
        if (x1 < 0) x0 = 0;
        for (int y = 0; y < im.h; ++y)
            for (int x = 0; x < im.w; ++x) {
                if (!filled(im, x, y)) continue;
                const int from = x;
                while (x < im.w && filled(im, x, y)) ++x;
                g.rects.push_back({(from - x0 + 1) * kUnit, (base - y - 1) * kUnit, (x - x0 + 1) * kUnit, (base - y) * kUnit});
            }
        font.glyphs.push_back(std::move(g));
    }
    const std::vector<uint8_t> ttf = writeTtf(font);
    const std::filesystem::path path = root / "fonts" / "hotd2_subtitles.ttf";
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char*>(ttf.data()), std::streamsize(ttf.size()));
    if (!file) {
        err = "cannot write " + utf8Path(path);
        return BuildResult::Failed;
    }
    const char* mod = "; HOTD2's English subtitle letters as the subtitles' font, built from your own copy\n[mod]\n"
                      "name = Subtitle Font\nauthor = ReWrithe\nversion = 1\ndescription = HOTD2's subtitle letters for the "
                      "subtitles and the recap's captions; letters it lacks come from the game's own fonts\ntype = textures\n"
                      "default = on\n\n[font]\nsubtitles = fonts\\hotd2_subtitles.ttf\n";
    return writeText(root / "mod.ini", mod, err) ? BuildResult::Ok : BuildResult::Failed;
}

} // namespace hotd::hotd2
