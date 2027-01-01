// HOTD2 add-on: hud-hotd2: HOTD2's 2D pieces (the cartridge's screen texture files) as HOTD1 HUD ids: the frames, the lamps,
// the bullets, the prompts (RELOAD, shoot outside the screen, press start, hold your fire, continue, coins), the digits, the
// hit marks, the ranking pieces, the boss card and bar, the game over screen and the sights. Sizes and places: HOTD2's
// 640 x 480 layout (HOTD2RE by GitFist, MIT, notes/agents/hud.md) in the arcade's 496 x 384. The prototype's hudpack.py and
// barpack.py. docs/modding/hud.md: hud\<label>_<id>.png, hud.ini, <label>_<id>.mask.png.
#include "addon/hotd2/image_resize.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/mesh.h"
#include "addon/hotd2/small_members.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace hotd::hotd2 {

namespace {

int roundEven(double v) { return int(std::nearbyint(v)); }

Image blank(int w, int h) { return Image{w, h, std::vector<uint8_t>(size_t(w) * size_t(h) * 4, 0)}; }
uint8_t* at(Image& i, int x, int y) { return &i.rgba[4 * (size_t(y) * size_t(i.w) + size_t(x))]; }
const uint8_t* at(const Image& i, int x, int y) { return &i.rgba[4 * (size_t(y) * size_t(i.w) + size_t(x))]; }

void paste(Image& dst, const Image& src, int x0, int y0)
{
    for (int y = 0; y < src.h; ++y)
        std::copy_n(at(src, 0, y), 4 * size_t(src.w), at(dst, x0, y0 + y));
}

// cut to the pixels with any alpha
Image crop(const Image& img)
{
    int x0 = img.w, y0 = img.h, x1 = -1, y1 = -1;
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x)
            if (at(img, x, y)[3]) x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
    if (x1 < 0) return img;
    Image out = blank(x1 - x0 + 1, y1 - y0 + 1);
    for (int y = 0; y < out.h; ++y) std::copy_n(at(img, x0, y0 + y), 4 * size_t(out.w), at(out, 0, y));
    return out;
}

// drops the 8-connected opaque islands under `keep` of the largest (the neighbouring art a sheet's boxes catch)
Image clean(const Image& img, double keep = 0.08)
{
    std::vector<int> label(size_t(img.w) * size_t(img.h), 0), sizes;
    std::vector<std::pair<int, int>> stack;
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x) {
            if (!at(img, x, y)[3] || label[size_t(y * img.w + x)]) continue;
            const int n = int(sizes.size()) + 1;
            sizes.push_back(0);
            stack.assign(1, {y, x});
            label[size_t(y * img.w + x)] = n;
            while (!stack.empty()) {
                const auto [cy, cx] = stack.back();
                stack.pop_back();
                ++sizes.back();
                for (int yy = std::max(cy - 1, 0); yy <= std::min(cy + 1, img.h - 1); ++yy)
                    for (int xx = std::max(cx - 1, 0); xx <= std::min(cx + 1, img.w - 1); ++xx)
                        if (at(img, xx, yy)[3] && !label[size_t(yy * img.w + xx)])
                            label[size_t(yy * img.w + xx)] = n, stack.push_back({yy, xx});
            }
        }
    Image out = img;
    if (sizes.size() <= 1) return out;
    const int big = *std::max_element(sizes.begin(), sizes.end());
    for (size_t i = 0; i < label.size(); ++i)
        if (label[i] && sizes[size_t(label[i] - 1)] < keep * big) out.rgba[4 * i + 3] = 0;
    return out;
}

// padded (transparent, centred) to the box's shape, so the game's box fit keeps HOTD2's; `unit`: box pixels per picture pixel
Image fitBox(const Image& img, int bw, int bh, double& unit)
{
    int w = img.w, h = img.h;
    if (img.w * bh >= img.h * bw) h = roundEven(double(img.w) * bh / bw);
    else w = roundEven(double(img.h) * bw / bh);
    Image out = blank(w, h);
    paste(out, img, (w - img.w) / 2, (h - img.h) / 2);
    unit = double(bw) / w;
    return out;
}

Image stretchX(const Image& img, double f)
{
    Image out = blank(roundEven(img.w * f), img.h);
    for (int x = 0; x < out.w; ++x) {
        const int from = std::min(int(x / f), img.w - 1);
        for (int y = 0; y < img.h; ++y) std::copy_n(at(img, from, y), 4, at(out, x, y));
    }
    return out;
}

// white where `mask`, opaque (hud.ini recolor = player)
Image maskPicture(const std::vector<uint8_t>& mask, int w, int h)
{
    Image out = blank(w, h);
    for (size_t i = 0; i < mask.size(); ++i) {
        for (size_t c = 0; c < 3; ++c) out.rgba[4 * i + c] = mask[i] ? 255 : 0;
        out.rgba[4 * i + 3] = 255;
    }
    return out;
}

// the mask of a picture, padded as the picture is
std::vector<uint8_t> boxMask(const std::vector<uint8_t>& mask, const Image& of, int bw, int bh)
{
    Image m = of;
    for (size_t i = 0; i < mask.size(); ++i) m.rgba[4 * i] = mask[i] ? 255 : 0;
    double unit = 0;
    const Image p = fitBox(m, bw, bh, unit);
    std::vector<uint8_t> out(p.rgba.size() / 4);
    for (size_t i = 0; i < out.size(); ++i) out[i] = p.rgba[4 * i] > 0;
    return out;
}

constexpr double kSx = 496.0 / 640.0, kSy = 384.0 / 480.0;   // HOTD2's screen to the arcade's
constexpr double kTorchSpacing = 24.8, kBulletSpacing = 18.6, kOutlinePx = 1.1;

class Hud {
public:
    Hud(CartFiles& files, std::filesystem::path dir, std::string& err) : files_(files), dir_(std::move(dir)), err_(err) {}

    bool ok = true;
    std::string ini =
        "; HOTD2's HUD pieces at HOTD2's sizes and places. Layout: HOTD2RE by GitFist (MIT), notes/agents/hud.md;\n"
        "; HOTD2 640 x 480 -> 496 x 384. Player pieces: + mask, recolored by seat / Rainbow Blood.\n"
        "; spacing: HOTD2's copy spacing.\n\n";

    Image tex(const char* file, int index)
    {
        std::optional<Image> img = files_.texture(file, index);
        if (img) return *img;
        fail("picture " + std::to_string(index) + " of " + file + " cannot be read");
        return blank(1, 1);
    }
    Image common(int index) { return tex("scr_common.bin", index); }

    void write(const std::string& name, const Image& img)
    {
        if (ok && !writePng(dir_ / name, img, err_)) ok = false;
    }

    // one piece: its picture, its mask (player colored) and its hud.ini section
    void put(const char* label, int id, const Image& img, const std::vector<uint8_t>* mask = nullptr, double scale = 1.0,
             double dx = 0.0, double dy = 0.0, bool blood = false, int outlineBox = 0)
    {
        char name[64], key[64];
        std::snprintf(name, sizeof name, "%s_s%03x", label, id);
        write(std::string(name) + ".png", img);
        std::string keys = blood ? "recolor = blood\n" : "";
        if (mask) {
            write(std::string(name) + ".mask.png", maskPicture(*mask, img.w, img.h));
            keys += "recolor = player\n";
        }
        auto add = [&](const char* format, double v) {
            std::snprintf(key, sizeof key, format, v);
            keys += key;
        };
        if (std::abs(scale - 1) > 0.01) add("scale = %.3f\n", scale);
        if (std::abs(dx) > 0.2) add("x = %.1f\n", dx);
        if (std::abs(dy) > 0.2) add("y = %.1f\n", dy);
        if (id >= 0xA8 && id <= 0xC5) add("spacing = %.1f\n", kTorchSpacing);
        if (id == 0x10) add("spacing = %.1f\n", kBulletSpacing);
        if (outlineBox)
            keys += "outline = " + std::to_string(std::max(1, roundEven(kOutlinePx * img.w / (outlineBox * scale)))) + "\n";
        if (!keys.empty()) {
            std::snprintf(key, sizeof key, "[s%03x]\n", id);
            ini += key + keys + "\n";
        }
    }

    // padded to the box and scaled so the piece is `target` HOTD1 pixels wide
    void sized(const char* label, int id, const Image& img, int bw, int bh, double target, bool blood = false,
               int outlineBox = 0, double dx = 0.0, double dy = 0.0)
    {
        double unit = 0;
        const Image p = fitBox(img, bw, bh, unit);
        put(label, id, p, nullptr, target / (img.w * unit), dx, dy, blood, outlineBox);
    }

private:
    void fail(const std::string& what)
    {
        if (ok) err_ = what, ok = false;
    }
    CartFiles& files_;
    std::filesystem::path dir_;
    std::string& err_;
};

// a piece scaled into HOTD1's box by its height, at most as wide as the box
void contain(Hud& h, const char* label, int id, const Image& im, int bw, int bh, bool blood = false, int outlineBox = 0)
{
    h.sized(label, id, im, bw, bh, std::min(double(bw), double(im.w) * bh / im.h), blood, outlineBox);
}

void frames(Hud& h)   // 1P / 2P: HOTD2's labels, 31 x 32 at (20, 420) / (592, 420) (the arcade's: 0x0C099EBE)
{
    for (int player = 0; player < 2; ++player) {
        const Image im = crop(clean(h.common(43 + player)));
        std::vector<uint8_t> mask(size_t(im.w) * size_t(im.h));
        for (size_t i = 0; i < mask.size(); ++i) {
            const uint8_t* p = &im.rgba[4 * i];
            mask[i] = p[3] > 0 && std::max({p[0], p[1], p[2]}) - std::min({p[0], p[1], p[2]}) > 40;
        }
        double unit = 0;
        const Image pic = fitBox(im, 32, 24, unit);
        const std::vector<uint8_t> pm = boxMask(mask, im, 32, 24);
        const double cx = (20 + 16) * kSx, cy = (420 + 16) * kSy - 1.6;
        h.put(player ? "player2-frame" : "player1-frame", 0x0E + player, pic, &pm, im.w * kSx / (im.w * unit),
              (player ? -1 : 1) * (cx - 32.0) + (player ? 4 * kSx : 0.0), cy - 348.0);   // (592: 4 more than the other's mirror)
    }
}

// HOTD1 draws a bowl (s014) and a flame sprite a life; HOTD2's lamp is one picture: the flame sprites get the whole
// lamp as it is (its handle and its flame's own haze: the running arcade, 2026-12-31; a blurred video had them cut), the
// bowl is hidden; at (52 + 32 i, 420) / (556 - 32 i, 420). Player 1's flame is orange (frames 47..54), player 2's blue (55..62); the mask: where they differ
void torches(Hud& h)
{
    const double cx = (52 + 16) * kSx - 5.0, cy = (420 + 16) * kSy - 4.8;   // (less: HOTD1's own place, measured on both screens)
    for (int k = 0; k < 8; ++k) {
        const Image a = h.common(47 + k), b = h.common(55 + k);
        if (a.w != b.w || a.h != b.h) return;
        std::vector<uint8_t> diff(size_t(a.w) * size_t(a.h));
        for (size_t i = 0; i < diff.size(); ++i) {
            int most = 0;
            for (size_t c = 0; c < 3; ++c) most = std::max(most, std::abs(a.rgba[4 * i + c] - b.rgba[4 * i + c]));
            diff[i] = most > 24;
        }
        struct Set { const Image* src; int first, count; bool flame; int sign; };
        const Set sets[4] = {{&a, 0xBE, 8, false, 1}, {&b, 0xAF, 8, false, -1}, {&a, 0xB7, 7, true, 1}, {&b, 0xA8, 7, true, -1}};
        for (const Set& s : sets) {
            if (k >= s.count) continue;
            const int bw = s.flame ? 24 : 32, bh = s.flame ? 16 : 24;
            double unit = 0;
            const Image pic = fitBox(*s.src, bw, bh, unit);
            const std::vector<uint8_t> pm = boxMask(diff, *s.src, bw, bh);
            h.put("torch", s.first + k, pic, &pm, 32 * kSx / (s.src->w * unit), s.sign * (s.flame ? cx - 62.0 : cx - 58.0),   // (the going out ones where the lamp stood)
                  s.flame ? cy - 340.0 : cy - 344.0);
        }
    }
    char hide[64];
    std::snprintf(hide, sizeof hide, "[s014]\nhide = yes\nspacing = %.1f\n\n", kTorchSpacing);
    h.ini += hide;
}

// the bullet, RELOAD, PRESS START, HOLD YOUR FIRE! and CONTINUE? (HOTD2's sizes, HOTD1's places)
void prompts(Hud& h)
{
    {   // bullets: 22 x 40 at (16 + 24 i, 372) / (600 - 24 i, 372): one sprite for both sides, so between the two
        const Image im = crop(clean(h.common(70)));
        h.sized("bullets", 0x10, im, 16, 32, im.w * kSx, false, 0, -5.5, (372 + 20) * kSy - 320.1);
    }
    struct Prompt { const char* label; int id, pic, bw, bh; double fx, f, keep; };
    static constexpr Prompt kPrompts[] = {{"reload", 0x36, 66, 168, 56, 1.5, 1.0, 0.08},
                                          {"press-start", 0x40, 64, 136, 16, 1.0, 1.4, 0.08},
                                          {"hold-your-fire", 0x107, 42, 168, 40, 1.0, 1.0, 0.08},
                                          {"continue", 0x113, 34, 168, 40, 1.0, 1.0, 0.01}};   // (the '?' is a small island)
    for (const Prompt& p : kPrompts) {
        Image im = crop(clean(h.common(p.pic), p.keep));
        if (p.fx != 1.0) im = stretchX(im, p.fx);
        h.sized(p.label, p.id, im, p.bw, p.bh, im.w * p.f * kSx);
    }
}

// the coin and attract lines, shoot outside the screen (s037, s11e, s26d), please wait, game over
void texts(Hud& h)
{
    struct Text { int id, pic, bw, bh; bool fitHeight; };
    static constexpr Text kText[] = {
        {0x03d, 45, 104, 16, true}, {0x03e, 46, 136, 16, true}, {0x03f, 35, 64, 16, true}, {0x041, 40, 72, 16, true},
        {0x042, 37, 136, 16, true}, {0x043, 37, 136, 16, true}, {0x044, 38, 112, 16, true}, {0x045, 38, 112, 16, true},
        {0x046, 34, 72, 16, true}, {0x047, 69, 208, 24, false}, {0x048, 69, 136, 16, true}, {0x05d, 40, 112, 24, false},
        {0x05e, 45, 144, 24, false}, {0x05f, 46, 208, 24, false}, {0x060, 37, 200, 24, false}, {0x061, 37, 208, 24, false},
        {0x062, 36, 96, 24, false}, {0x063, 38, 160, 24, false}, {0x064, 38, 168, 24, false}, {0x067, 65, 208, 24, false},
        {0x037, 67, 168, 32, false}, {0x11e, 68, 168, 40, false}, {0x26d, 68, 160, 40, false}, {0x22b, 63, 128, 32, false},
        {0x0a5, 41, 184, 40, false}};
    for (const Text& t : kText) {
        const Image im = crop(clean(h.common(t.pic), 0.01));
        h.sized("text", t.id, im, t.bw, t.bh, t.fitHeight ? double(im.w) * (t.bh - 2) / im.h : im.w * kSx);
    }
}

void digits(Hud& h)
{
    // HOTD1's ten digit sprites from `id` -> HOTD2's ten from `pic`, in HOTD1's digit box (the results font is outlined)
    struct Set { int id; const char* file; int pic, bw, bh; };
    static constexpr Set kSets[] = {{0x109, "scr_common.bin", 0, 48, 120}, {0x114, "scr_common.bin", 0, 24, 48},
                                    {0x049, "scr_common.bin", 21, 8, 16},  {0x068, "scr_common.bin", 10, 16, 24},
                                    {0x072, "scr_common.bin", 10, 16, 24}, {0x0c6, "result.bin", 0, 32, 48},
                                    {0x0d0, "result.bin", 0, 16, 24},      {0x1cb, "result.bin", 0, 16, 24},
                                    {0x181, "result.bin", 0, 16, 24}};
    for (const Set& s : kSets)
        for (int i = 0; i < 10; ++i) {
            const Image im = crop(clean(h.tex(s.file, s.pic + i)));
            contain(h, "digit", s.id + i, im, s.bw, s.bh, false, s.file[0] == 'r' ? s.bw : 0);
        }
}

// a word in HOTD2's results font (result.bin's 32 x 64 strokes: digits, then A.. with three gaps), letters 3 apart
Image word(Hud& h, const char* text)
{
    std::vector<Image> parts;
    for (const char* c = text; *c; ++c) {
        if (*c == ' ') {
            parts.push_back(blank(14, 64));
            continue;
        }
        const int letter = *c - 'A', glyph = letter < 16 ? 10 + letter : letter == 25 ? 38 : 11 + letter;
        const Image g = h.tex("result.bin", glyph);
        int x0 = g.w, x1 = -1;
        for (int y = 0; y < g.h; ++y)
            for (int x = 0; x < g.w; ++x)
                if (at(g, x, y)[3]) x0 = std::min(x0, x), x1 = std::max(x1, x);
        Image ink = blank(std::max(x1 - x0 + 1, 1), g.h);
        for (int y = 0; y < g.h && x1 >= 0; ++y) std::copy_n(at(g, x0, y), 4 * size_t(ink.w), at(ink, 0, y));
        parts.push_back(std::move(ink));
        parts.push_back(blank(3, 64));
    }
    if (!parts.empty()) parts.pop_back();
    int w = 0;
    for (const Image& p : parts) w += p.w;
    Image out = blank(std::max(w, 1), 64);
    int x = 0;
    for (const Image& p : parts) {
        if (p.h == out.h) paste(out, p, x, 0);
        x += p.w;
    }
    return crop(out);
}

void results(Hud& h)
{
    contain(h, "result", 0x0da, word(h, "RESCUED X"), 184, 32, false, 184);
    contain(h, "result", 0x0db, word(h, "LIFE BONUS X"), 184, 24, false, 184);
    contain(h, "result", 0x1ca, word(h, "SCORE X"), 128, 24, false, 128);
}

// the hit marks: HOTD2's screen blood by shape, in HOTD1's boxes; blood-default\ = HOTD2's own orange set
void hitMarks(Hud& h)
{
    struct Mark { int id, pic, bw, bh; };
    static constexpr Mark kMarks[] = {{0x028, 33, 184, 384}, {0x029, 26, 160, 264}, {0x02a, 27, 184, 320},
                                      {0x02b, 28, 120, 360}, {0x02c, 29, 152, 264}, {0x02d, 30, 160, 368},
                                      {0x271, 31, 224, 88},  {0x272, 32, 496, 96},  {0x273, 27, 184, 320},
                                      {0x274, 28, 120, 360}, {0x275, 33, 184, 384}};
    auto picture = [&h](const char* file, const Mark& m) {
        Image im = crop(h.tex(file, m.pic));
        if (m.bw > 2 * m.bh)   // the wide streaks across the screen: stretched along, at most 2 x
            im = stretchX(im, std::min(2.0, (double(m.bw) / m.bh) / (double(im.w) / im.h)));
        return im;
    };
    for (const Mark& m : kMarks) {
        contain(h, "hit-mark", m.id, picture("scr_blood_red.bin", m), m.bw, m.bh, true);
        double unit = 0;
        char name[64];
        std::snprintf(name, sizeof name, "blood-default/hit-mark_s%03x.png", m.id);
        h.write(name, fitBox(picture("scr_blood_green.bin", m), m.bw, m.bh, unit));
    }
}

// the ranking / name entry headers and the agent ranks (1P red sprites, 2P blue: HOTD2's one green box for both)
void ranking(Hud& h)
{
    struct Head { int id, pic, bw, bh; };
    static constexpr Head kHeads[] = {{0x120, 25, 192, 40}, {0x121, 26, 112, 24}, {0x122, 27, 112, 24},
                                      {0x123, 28, 112, 24}, {0x124, 0, 192, 40}};
    for (const Head& r : kHeads) {
        const Image im = crop(clean(h.tex("scr_ranking.bin", r.pic), 0.01));
        h.sized("ranking", r.id, im, r.bw, r.bh, std::min(r.bw * 1.2, im.w * kSx));
    }
    for (int first : {0x1b5, 0x1be})
        for (int i = 0; i < 9; ++i) {
            const Image im = crop(clean(h.tex("scr_ranking.bin", 46 + 2 * i), 0.01));
            contain(h, "rank", first + i, im, i == 8 ? 160 : 168, i == 8 ? 40 : 32);
        }
}

// the boss card (HOTD2's MAGICIAN plate with "Type 0" at its top), the boss bar whole (bar0..3)
void boss(Hud& h)
{
    const Image plate = crop(clean(h.tex("scr_bosmater.bin", 11), 0.01));
    Image type = crop(clean(h.tex("scr_bosmater.bin", 17), 0.01));
    const int th = std::max(1, roundEven(plate.h * 0.75));
    type = resizeLanczosRgba(type, std::max(1, type.w * th / type.h), th);
    Image card = blank(plate.w + 6 + type.w, plate.h);
    paste(card, plate, 0, 0);
    paste(card, type, plate.w + 6, 0);
    h.sized("boss-card", 0x0e2, card, 160, 32, card.w * kSx);
    h.put("boss-bar", 0x105, resizeLanczosRgba(crop(h.tex("scr_bosmater.bin", 3)), 320, 24));
    // HOTD1's fill cells: the game leaves them out beside a whole bar, but only draws its inside where the mod names them
    for (int id = 0x0e4; id < 0x105; ++id) h.put("boss-bar", id, blank(8, 8));
    static constexpr int kBar[4] = {3, 0, 1, 2};   // the frame, the life left, just lost, lost
    for (int i = 0; i < 4; ++i) h.write("boss-bar_bar" + std::to_string(i) + ".png", h.tex("scr_bosmater.bin", kBar[i]));
}

void gameOver(Hud& h)
{
    Image over = blank(640, 480);   // 75 strips of 128 x 32, 5 x 15
    for (int k = 0; k < 75; ++k) {
        const Image t = h.tex("scr_gameover.bin", 4 + k);
        if (t.w == 128 && t.h == 32) paste(over, t, (k % 5) * 128, (k / 5) * 32);
    }
    h.put("game-over", 0x106, resizeLanczosRgba(over, 496, 384));
}

void sights(Hud& h)   // the sights the game draws as sprites
{
    for (auto [id, pic] : {std::pair{0x1c7, 72}, std::pair{0x1c8, 71}}) {
        const Image im = crop(clean(h.common(pic)));
        const int box = id == 0x1c7 ? 64 : 48;
        h.sized("sight", id, im, box, box, im.w * kSx);
    }
}

} // namespace

BuildResult hudMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress, std::vector<std::string>&,
                      std::string& err)
{
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    Hud h(files, root / "hud", err);
    void (*const steps[])(Hud&) = {frames, torches, prompts, texts, digits, results, hitMarks, ranking, boss, sights};
    constexpr int n = int(std::size(steps));
    for (int i = 0; i < n; ++i) {
        if (progress && !progress(i, n, "HUD")) return BuildResult::Cancelled;
        steps[i](h);
        if (!h.ok) return BuildResult::Failed;
    }
    h.ini += "; HOTD2's boss life bar, whole\n[bar0]\nsize = 246, 19.6\ninset = 8.1, 7.6, 247.9, 23.3\ny = 8.3\n";
    const char* mod = "; HOTD2's HUD, built from your own copy\n[mod]\nname = HUD\nauthor = ReWrithe\nversion = 1\n"
                      "type = textures\nmodels = both\n";
    return writeText(root / "hud" / "hud.ini", h.ini, err) && writeText(root / "mod.ini", mod, err) ? BuildResult::Ok
                                                                                                    : BuildResult::Failed;
}

BuildResult gameOverMember(const Cart& cart, const std::filesystem::path& root, const Progress&, std::vector<std::string>&, std::string& err)
{
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    Hud h(files, root / "hud", err);
    gameOver(h);
    const char* mod = "; HOTD2's game over screen, built from your own copy\n[mod]\nname = Game Over Screen\nauthor = ReWrithe\nversion = 1\n"
                      "type = textures\nmodels = both\n";
    return h.ok && writeText(root / "hud" / "hud.ini", h.ini, err) && writeText(root / "mod.ini", mod, err) ? BuildResult::Ok : BuildResult::Failed;
}

} // namespace hotd::hotd2
