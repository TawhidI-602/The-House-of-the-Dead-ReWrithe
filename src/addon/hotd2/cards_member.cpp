// HOTD2 add-on: cards-hotd2: HOTD2's moving chapter cards with HOTD1's chapter names. The names are set from the letters
// of HOTD2's own card pictures (scr_chapter_st<n>): printed and handwritten, clean and worn; an R is the printed P with
// the leg of the printed k. The prototype's cards\cardpack.py (the letters: the user's pick, 2026-12-23).
#include "addon/hotd2/card_motion.h"
#include "addon/hotd2/image_resize.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/mesh.h"
#include "addon/hotd2/cards_member.h"
#include "addon/hotd2/small_members.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <tuple>
#include <utility>

namespace hotd::hotd2 {

namespace {

int roundEven(double v) { return int(std::nearbyint(v)); }

// an opacity map
struct Ink {
    int w = 0, h = 0;
    std::vector<uint8_t> v;
    Ink() = default;
    Ink(int w_, int h_) : w(w_), h(h_), v(size_t(w_) * size_t(h_), 0) {}
    uint8_t at(int x, int y) const { return v[size_t(y) * size_t(w) + size_t(x)]; }
    uint8_t& at(int x, int y) { return v[size_t(y) * size_t(w) + size_t(x)]; }
};

// the rectangle from (x0, y0) to (x1, y1); outside the picture: nothing
Ink cropped(const Ink& s, int x0, int y0, int x1, int y1)
{
    Ink out(std::max(x1 - x0, 1), std::max(y1 - y0, 1));
    for (int y = std::max(y0, 0); y < std::min(y1, s.h); ++y)
        for (int x = std::max(x0, 0); x < std::min(x1, s.w); ++x) out.at(x - x0, y - y0) = s.at(x, y);
    return out;
}

Ink resized(const Ink& s, int w, int h, bool cubic)
{
    if (w == s.w && h == s.h) return s;
    Image img{s.w, s.h, std::vector<uint8_t>(s.v.size() * 4)};
    for (size_t i = 0; i < img.rgba.size(); ++i) img.rgba[i] = s.v[i / 4];
    const Image r = cubic ? resizeBicubic(img, w, h) : resizeLanczos(img, w, h);
    Ink out(w, h);
    for (size_t i = 0; i < out.v.size(); ++i) out.v[i] = r.rgba[4 * i];
    return out;
}

// `value` (< 0: the mask's own values) over `dst` at (x0, y0), by the mask
void stamp(Ink& dst, int x0, int y0, const Ink& mask, int value = -1)
{
    for (int y = 0; y < mask.h; ++y)
        for (int x = 0; x < mask.w; ++x) {
            if (x0 + x < 0 || y0 + y < 0 || x0 + x >= dst.w || y0 + y >= dst.h) continue;
            const int m = mask.at(x, y), v = value < 0 ? m : value;
            uint8_t& d = dst.at(x0 + x, y0 + y);
            const int t = d * (255 - m) + v * m + 128;
            d = uint8_t(((t >> 8) + t) >> 8);
        }
}

struct Box { int x0, y0, x1, y1; };

// the 8-connected letters of a map's strong ink, more than 25 pixels, left to right
std::vector<Box> letters(const Ink& m)
{
    std::vector<char> seen(m.v.size(), 0);
    std::vector<Box> out;
    std::vector<std::pair<int, int>> stack;
    for (int y0 = 0; y0 < m.h; ++y0)
        for (int x0 = 0; x0 < m.w; ++x0) {
            if (m.at(x0, y0) <= 60 || seen[size_t(y0 * m.w + x0)]) continue;
            stack.assign(1, {y0, x0});
            seen[size_t(y0 * m.w + x0)] = 1;
            Box b{x0, y0, x0, y0};
            int n = 0;
            while (!stack.empty()) {
                const auto [y, x] = stack.back();
                stack.pop_back();
                ++n;
                b = {std::min(b.x0, x), std::min(b.y0, y), std::max(b.x1, x), std::max(b.y1, y)};
                for (int q = std::max(y - 1, 0); q <= std::min(y + 1, m.h - 1); ++q)
                    for (int p = std::max(x - 1, 0); p <= std::min(x + 1, m.w - 1); ++p)
                        if (m.at(p, q) > 60 && !seen[size_t(q * m.w + p)]) seen[size_t(q * m.w + p)] = 1, stack.push_back({q, p});
            }
            if (n > 25) out.push_back({b.x0, b.y0, b.x1 + 1, b.y1 + 1});
        }
    std::sort(out.begin(), out.end(), [](const Box& a, const Box& b) {
        return std::tie(a.x0, a.y0, a.x1, a.y1) < std::tie(b.x0, b.y0, b.x1, b.y1);
    });
    return out;
}

// a picture's role on a chapter's card: its number in scr_chapter_st<n>.bin (chapter 2's are in another order)
int roleIndex(int chapter, const std::string& role)
{
    static const char* kRoles[8] = {"P", "T", "UB", "TE", "U", "SB", "PE", "S"};
    static const char* kRoles2[8] = {"P", "T", "UB", "U", "SB", "PE", "S", "TE"};
    for (int i = 0; i < 8; ++i)
        if (role == (chapter == 2 ? kRoles2[i] : kRoles[i])) return i;
    return 0;
}

struct Letter { char ch; int chapter; const char* role; int x, y; double size; };
// printed: (chapter, role, the box's x, size); handwritten: (chapter, role, the box's x and y, height)
constexpr Letter kSerif[] = {
    {'T', 1, "P", 98, 0, 1.39},  {'r', 1, "T", 227, 0, 1},    {'a', 4, "T", 166, 0, 1},    {'g', 6, "T", 182, 0, 1},
    {'e', 4, "T", 75, 0, 1},     {'d', 2, "T", 129, 0, 1},    {'y', 2, "T", 201, 0, 1},    {'v', 5, "T", 103, 0, 1},
    {'n', 5, "T", 152, 0, 1},    {'u', 2, "T", 93, 0, 1},     {'t', 1, "P", 250, 0, 1.39}, {'h', 1, "P", 128, 0, 1.39},
    {'o', 2, "P", 219, 0, 1.39}, {'s', 3, "T", 339, 0, 1},    {'f', 5, "P", 214, 0, 1.39}, {'D', 4, "T", 19, 0, 1}};
constexpr Letter kHand[] = {
    {'t', 4, "S", 108, 20, 62},  {'r', 3, "U", 205, 107, 46}, {'R', 4, "S", 316, 26, 58},  {'a', 4, "U", 175, 50, 44},
    {'g', 6, "U", 156, 109, 70}, {'e', 4, "U", 75, 30, 46},   {'d', 2, "U", 303, 52, 76},  {'y', 2, "U", 365, 116, 84},
    {'v', 4, "S", 285, 24, 48},  {'n', 6, "U", 217, 101, 48}, {'u', 2, "U", 207, 57, 50},  {'h', 4, "S", 150, 6, 72},
    {'o', 4, "S", 256, 28, 44},  {'s', 4, "U", 107, 33, 44},  {'f', 4, "S", 212, 9, 66},   {'D', 3, "U", 100, 63, 112}};
// the printed words' baselines in their pictures
int baseline(int chapter, const std::string& role)
{
    if (role == "P") return chapter == 2 ? 44 : 45;
    return chapter <= 1 || chapter == 3 ? 60 : chapter == 6 ? 86 : 81;
}

class Words {
public:
    Words(CartFiles& files, std::string& err) : files_(files), err_(err) {}
    bool ok = true;

    // the ink of chapter st's picture k (chapter 6's words are black: their alpha alone)
    const Ink& ink(int st, const std::string& role)
    {
        const int k = roleIndex(st, role);
        auto [it, fresh] = cache_.try_emplace({st, k});
        if (!fresh) return it->second;
        const std::string name = "scr_chapter_st" + std::to_string(st) + ".bin";
        const std::optional<Image> a = files_.texture(name, k);
        if (!a) {
            if (ok) err_ = "picture " + std::to_string(k) + " of " + name + " cannot be read", ok = false;
            return it->second = Ink(1, 1);
        }
        Ink out(a->w, a->h);
        for (size_t i = 0; i < out.v.size(); ++i) {
            const uint8_t* p = &a->rgba[4 * i];
            const double v = st == 6 ? p[3] : p[3] * ((double(p[0]) + p[1] + p[2]) / 3.0) / 255;
            out.v[i] = uint8_t(std::clamp(v, 0.0, 255.0));
        }
        return it->second = std::move(out);
    }

    // the letter whose clean box is nearest x (, y): from the worn picture when asked; blurred ones reach further
    Ink cut(int st, const std::string& role, int x, const int* y, bool worn, Box& box)
    {
        const std::vector<Box> all = letters(ink(st, role));
        box = {0, 0, 1, 1};
        int best = 1 << 30;
        for (const Box& b : all) {
            const int d = std::abs(b.x0 - x) + (y ? std::abs(b.y0 - *y) : 0);
            if (d < best) best = d, box = b;
        }
        static const std::map<std::string, const char*> kWorn = {{"P", "PE"}, {"T", "TE"}, {"S", "SB"}, {"U", "UB"}};
        const Ink& src = worn ? ink(st, kWorn.at(role)) : ink(st, role);
        const bool blur = worn && (role == "S" || role == "U") && y;
        const int px = blur ? 6 : 0, py = blur ? 14 : 0;
        return cropped(src, box.x0 - px, box.y0 - py, box.x1 + px, box.y1 + py);
    }

    Ink builtR(bool worn)   // R: the printed P with the leg of the printed k
    {
        Box box;
        const Ink p = cut(1, "T", 182, nullptr, worn, box);
        const Ink k = cut(3, "T", 235, nullptr, worn, box);
        Ink leg = cropped(k, int(k.w * .36), int(k.h * .60), k.w, k.h);
        leg = resized(leg, roundEven(leg.w * 1.25), roundEven(p.h * .47), true);
        Ink out(p.w + 10, p.h);
        for (int y = 0; y < p.h; ++y)
            for (int x = 0; x < p.w; ++x) out.at(x, y) = p.at(x, y);
        stamp(out, p.w + 10 - leg.w - 1, p.h - leg.h, leg, worn ? -1 : 255);
        return out;
    }

    Ink printed(const char* word, bool worn)
    {
        Ink o(1600, 200);
        int x = 20;
        for (const char* c = word; *c; ++c) {
            if (*c == ' ') {
                x += 22;
                continue;
            }
            Ink im;
            int y = 0;
            if (*c == 'R') {
                im = builtR(worn);
                y = 100 - im.h;
            } else {
                const Letter* l = find(kSerif, std::size(kSerif), *c);
                if (!l) continue;
                Box box;
                im = cut(l->chapter, l->role, l->x, nullptr, worn, box);
                if (*c == 'v') im = cropped(im, 0, 0, int(im.w * .60), im.h);
                im = resized(im, std::max(1, roundEven(im.w * l->size)), std::max(1, roundEven(im.h * l->size)), true);
                y = roundEven(100 + (box.y0 - baseline(l->chapter, l->role)) * l->size);
            }
            stamp(o, x, y + 20, im, worn ? -1 : 255);
            x += im.w + 5;
        }
        return o;
    }

    Ink handwritten(const char* word, bool blur)
    {
        Ink o(2000, 300);
        int x = 40;
        static constexpr int kJitter[12] = {0, 8, -6, 10, -2, 12, 4, -8, 6, 0, 9, -4};
        const int px = blur ? 6 : 0, py = blur ? 14 : 0;
        for (int i = 0; word[i]; ++i) {
            const char ch = word[i];
            if (ch == ' ') {
                x += 30;
                continue;
            }
            const Letter* l = find(kHand, std::size(kHand), ch);
            if (!l) continue;
            Box box;
            const Ink raw = cut(l->chapter, l->role, l->x, &l->y, blur, box);
            const double s = l->size / (box.y1 - box.y0);
            const Ink im = resized(raw, std::max(1, roundEven(raw.w * s)), std::max(1, roundEven(raw.h * s)), true);
            const int y = 170 - int(l->size) + (ch == 'g' || ch == 'y' ? 28 : 0) + kJitter[i % 12];
            const int ox = x - roundEven(px * s), oy = y - roundEven(py * s);
            for (int q = std::max(-oy, 0); q < im.h && oy + q < o.h; ++q)
                for (int p = std::max(-ox, 0); p < im.w && ox + p < o.w; ++p)
                    o.at(ox + p, oy + q) = std::max(o.at(ox + p, oy + q), im.at(p, q));
            x += roundEven((box.x1 - box.x0) * s) + 12;
        }
        return o;
    }

private:
    static const Letter* find(const Letter* all, size_t n, char ch)
    {
        for (size_t i = 0; i < n; ++i)
            if (all[i].ch == ch) return &all[i];
        return nullptr;
    }
    CartFiles& files_;
    std::string& err_;
    std::map<std::pair<int, int>, Ink> cache_;
};

// the clean word and its worn twin on one canvas, centred on the clean word's ink, fitted into width x height (0: free).
// Returns the clean ink's width after fitting
double pairUp(const Ink& clean, const Ink& worn, double width, double height, int pad, Ink& outClean, Ink& outWorn)
{
    int a = clean.w, b = clean.h, c = 0, d = 0;
    for (int y = 0; y < clean.h; ++y)
        for (int x = 0; x < clean.w; ++x)
            if (clean.at(x, y) > 60) a = std::min(a, x), b = std::min(b, y), c = std::max(c, x + 1), d = std::max(d, y + 1);
    if (c <= a) a = b = 0, c = d = 1;
    double k = 1.0;
    if (width > 0) k = height > 0 ? width / (c - a) : std::min(1.0, width / (c - a));
    if (height > 0) k = std::min(k, height / (d - b));
    const double cx = (a + c) / 2.0, cy = (b + d) / 2.0, w2 = (c - a) / 2.0 + pad + 10, h2 = (d - b) / 2.0 + pad + 16;
    const Ink* in[2] = {&clean, &worn};
    Ink* out[2] = {&outClean, &outWorn};
    for (int i = 0; i < 2; ++i) {
        const Ink cut = cropped(*in[i], roundEven(cx - w2), roundEven(cy - h2), roundEven(cx + w2), roundEven(cy + h2));
        *out[i] = k != 1.0 ? resized(cut, roundEven(cut.w * k), roundEven(cut.h * k), false) : cut;
    }
    return (c - a) * k;
}

// HOTD1's chapters: HOTD2's top line (chapter 4: "The Final Chapter"), HOTD1's name printed and handwritten, where HOTD2's
// chapter of the same number has its two lines (the long fourth name: centred, at most `most` wide)
struct Chapter { int top; const char* print; const char* scrawl; int most, topX, titleX; };
constexpr Chapter kChapters[4] = {{1, "Tragedy", "tRagedy", 0, 0, 0},
                                  {2, "Revenge", "Revenge", 0, 130, -80},
                                  {3, "Truth", "tRuth", 0, 160, -210},
                                  {6, "The house of the Dead", "the house of the Dead", 540, 0, -96}};

// HOTD1's Japanese names in its own card sprites (arcade 0x2e..0x31, red): the box of each, and whether its two
// characters stand side by side (set upright here)
struct Kanji { uint32_t sprite; int x0, y0, x1, y1; bool side; };
constexpr Kanji kKanji[4] = {{0x2e, 285, 240, 465, 325, true}, {0x2f, 285, 30, 465, 115, true},
                             {0x30, 160, 140, 335, 225, true}, {0x31, 25, 155, 110, 318, false}};

// the ink's own box of `s` as a picture
Ink trimmed(const Ink& s)
{
    int a = s.w, b = s.h, c = 0, d = 0;
    for (int y = 0; y < s.h; ++y)
        for (int x = 0; x < s.w; ++x)
            if (s.at(x, y)) a = std::min(a, x), b = std::min(b, y), c = std::max(c, x + 1), d = std::max(d, y + 1);
    return c > a ? cropped(s, a, b, c, d) : s;
}

// HOTD1's Japanese name of chapter n (0 based) as an upright picture, 48 pixels wide
bool upright(Hotd1Data& h1, int n, Ink& out)
{
    const Kanji& k = kKanji[n];
    H1Picture sprite;
    if (!h1.sprite(k.sprite, sprite) || sprite.width < k.x1 || sprite.height < k.y1) return false;
    Ink m(k.x1 - k.x0, k.y1 - k.y0);
    for (int y = 0; y < m.h; ++y)
        for (int x = 0; x < m.w; ++x) {
            const uint8_t* p = &sprite.rgba[4 * (size_t(y + k.y0) * size_t(sprite.width) + size_t(x + k.x0))];
            m.at(x, y) = p[0] > 170 && p[1] < 90 && p[3] > 0 ? 255 : 0;
        }
    m = trimmed(m);
    if (k.side) {
        std::vector<int> gap;
        for (int x = m.w * 2 / 5; x < m.w * 3 / 5; ++x) {
            bool empty = true;
            for (int y = 0; y < m.h; ++y) empty = empty && !m.at(x, y);
            if (empty) gap.push_back(x);
        }
        const int cut = gap.empty() ? m.w / 2 : gap[gap.size() / 2];
        const Ink a = trimmed(cropped(m, 0, 0, cut, m.h)), b = trimmed(cropped(m, cut, 0, m.w, m.h));
        Ink both(std::max(a.w, b.w), a.h + b.h + 8);
        stamp(both, (both.w - a.w) / 2, 0, a);
        stamp(both, (both.w - b.w) / 2, a.h + 8, b);
        m = both;
    }
    m = resized(m, 48, roundEven(m.h * 48.0 / m.w), false);
    out = Ink(m.w + 8, m.h + 8);
    for (int y = 0; y < m.h; ++y)
        for (int x = 0; x < m.w; ++x) out.at(x + 4, y + 4) = m.at(x, y);
    return true;
}

bool savePicture(const std::filesystem::path& path, const Ink& ink, std::string& err)
{
    Image img{ink.w, ink.h, std::vector<uint8_t>(ink.v.size() * 4, 255)};   // white, its opacity the ink
    for (size_t i = 0; i < ink.v.size(); ++i) img.rgba[4 * i + 3] = ink.v[i];
    return writePng(path, img, err);
}

std::string number(double v)
{
    char s[32];
    std::snprintf(s, sizeof s, "%g", v);
    return s;
}

} // namespace

BuildResult cardsMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress,
                        std::vector<std::string>& notes, std::string& err, Hotd1Data* hotd1)
{
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    Words words(files, err);
    const std::filesystem::path dir = root / "cards";
    std::string ini = "; HOTD2's chapter cards with HOTD1's names\n[cards]\nscreen = 640, 480\n\n";
    for (int n = 1; n <= 4; ++n) {
        if (progress && !progress(n - 1, 4, "chapter cards")) return BuildResult::Cancelled;
        const Chapter& ch = kChapters[n - 1];
        std::vector<std::pair<std::string, Ink>> layers;
        for (const char* role : {"P", "PE", "S", "SB"}) layers.emplace_back(role, words.ink(ch.top, role));
        Ink t, te, u, ub;
        const double width = pairUp(words.printed(ch.print, false), words.printed(ch.print, true), ch.most, 0, 8, t, te);
        pairUp(words.handwritten(ch.scrawl, false), words.handwritten(ch.scrawl, true), width, 130, 22, u, ub);
        layers.emplace_back("T", std::move(t)), layers.emplace_back("TE", std::move(te));
        layers.emplace_back("U", std::move(u)), layers.emplace_back("UB", std::move(ub));
        if (!words.ok) return BuildResult::Failed;
        ini += "[chapter." + std::to_string(n) + "]\n";
        std::string rows;
        for (const auto& [role, ink] : layers) {
            const std::string name = "c" + std::to_string(n) + "_" + role + ".png";
            if (!savePicture(dir / name, ink, err)) return BuildResult::Failed;
            const bool top = role == "P" || role == "PE" || role == "S" || role == "SB";
            int dx = top ? ch.topX : ch.titleX, dy = 0;
            if (role == "U" || role == "UB") dx += 16, dy -= 4;   // (the scrawl lies through the print, right of it, higher)
            rows += role + " = " + name + ", " + number(dx) + ", " + number(dy) + "\n";
        }
        ini += rows + "\n";
        if (hotd1) {   // (the Japan card: the same, and the Japanese name upright beside the title, moving with it)
            Ink name;
            if (!upright(*hotd1, n - 1, name)) {
                err = "HOTD1's Japanese chapter name cannot be read";
                return BuildResult::Failed;
            }
            const std::string file = "c" + std::to_string(n) + "_J.png";
            if (!savePicture(dir / file, name, err)) return BuildResult::Failed;
            const double dx = ch.titleX + std::min(width / 2 + 40, 610.0 - 400 - ch.titleX);
            ini += "[chapter." + std::to_string(n) + ".japan]\n" + rows + "J = " + file + ", " + number(dx) + ", 0\n\n";
        }
    }
    ini += "[motion]\n";
    auto move = [&](const char* layer, const CardMove& m) {
        ini += std::string(layer) + " = " + std::to_string(m.f0) + ", " + std::to_string(m.f1);
        for (const double* end : {m.from, m.to})
            for (int i = 0; i < 5; ++i) {
                char s[32];
                std::snprintf(s, sizeof s, "%.5f", end[i]);
                ini += ", " + number(std::strtod(s, nullptr));
            }
        ini += "\n";
    };
    for (const CardMove& m : cardMoves()) move(std::string(m.layer).c_str(), m);
    if (hotd1) {
        for (const CardMove& m : cardMoves())
            if (std::string(m.layer) == "T") move("J", m);
    } else
        notes.push_back("chapter cards: no Japanese cards without HOTD1's files; Japanese text shows the plain cards");
    const char* mod = "; HOTD2's chapter cards with HOTD1's names, built from your own copy\n[mod]\nname = Chapter Cards\n"
                      "author = ReWrithe\nversion = 1\ndescription = HOTD2's moving chapter cards with The House of the Dead's "
                      "chapter names\ntype = textures\ndefault = on\n";
    return writeText(dir / "cards.ini", ini, err) && writeText(root / "mod.ini", mod, err) ? BuildResult::Ok : BuildResult::Failed;
}

} // namespace hotd::hotd2
