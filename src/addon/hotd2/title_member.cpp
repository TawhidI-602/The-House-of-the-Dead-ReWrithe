// HOTD2 add-on: title-hotd2: HOTD2's title logo without its 2 (scr_title), as the pictures of HOTD1's logo sprites. The 2
// is found by the title's grey layer (its own piece under the words) and taken out; the splat it hid is closed with pieces
// of HOTD2's own splat: the drips left of the 2 mirrored and moved along, the splat's red between them. The prototype's
// cards\titlelogo.py.
#include "addon/hotd2/image_resize.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/mesh.h"
#include "addon/hotd2/small_members.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace hotd::hotd2 {

namespace {

constexpr int kW = 640, kH = 512;

int roundEven(double v) { return int(std::nearbyint(v)); }
Image blank(int w, int h) { return Image{w, h, std::vector<uint8_t>(size_t(w) * size_t(h) * 4, 0)}; }
uint8_t* at(Image& i, int x, int y) { return &i.rgba[4 * (size_t(y) * size_t(i.w) + size_t(x))]; }

// `src` over dst's place (x0, y0), replacing; clipped
void paste(Image& dst, const Image& src, int x0, int y0)
{
    for (int y = std::max(-y0, 0); y < src.h && y0 + y < dst.h; ++y)
        for (int x = std::max(-x0, 0); x < src.w && x0 + x < dst.w; ++x)
            std::copy_n(&src.rgba[4 * size_t(y * src.w + x)], 4, at(dst, x0 + x, y0 + y));
}

void composite(Image& under, const Image& top)   // alpha "over"
{
    for (size_t i = 0; i < under.rgba.size(); i += 4) {
        const uint8_t* s = &top.rgba[i];
        uint8_t* d = &under.rgba[i];
        if (!s[3]) continue;
        const uint32_t out = s[3] * 255u + d[3] * (255u - s[3]);
        const uint32_t a = s[3] * 255u * 255u * 128u / out, b = 255u * 128u - a;
        for (int c = 0; c < 3; ++c) {
            const uint32_t t = s[c] * a + d[c] * b + (0x80u << 7);
            d[c] = uint8_t((((t >> 8) + t) >> 8) >> 7);
        }
        const uint32_t t = out + 0x80;
        d[3] = uint8_t(((t >> 8) + t) >> 8);
    }
}

using Map = std::vector<uint8_t>;   // kW x kH

// the largest value of the size x size square around each place (the edge repeated)
Map maxFilter(const Map& m, int size)
{
    Map a(m.size()), b(m.size());
    const int r = size / 2;
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x) {
            uint8_t v = 0;
            for (int k = -r; k <= r; ++k) v = std::max(v, m[size_t(y * kW + std::clamp(x + k, 0, kW - 1))]);
            a[size_t(y * kW + x)] = v;
        }
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x) {
            uint8_t v = 0;
            for (int k = -r; k <= r; ++k) v = std::max(v, a[size_t(std::clamp(y + k, 0, kH - 1) * kW + x)]);
            b[size_t(y * kW + x)] = v;
        }
    return b;
}

// a Gaussian blur of standard deviation `sigma` as three box blurs with a fractional radius, along x then along y
Map gaussian(Map m, double sigma)
{
    const double s2 = sigma * sigma / 3, len = std::sqrt(12 * s2 + 1), whole = std::floor((len - 1) / 2);
    const double frac = (2 * whole + 1) * (whole * (whole + 1) - 3 * s2) / (6 * (s2 - (whole + 1) * (whole + 1)));
    const float radius = float(whole + frac);
    const int r = int(radius);
    const uint32_t ww = uint32_t(float(1 << 24) / (radius * 2 + 1)), fw = ((1u << 24) - (uint32_t(r) * 2 + 1) * ww) / 2;
    auto pass = [&](int lines, int count, int step, int next) {
        Map line(static_cast<size_t>(count), 0);
        for (int l = 0; l < lines; ++l) {
            uint8_t* p = &m[size_t(l) * size_t(next)];
            for (int i = 0; i < count; ++i) line[size_t(i)] = p[size_t(i) * size_t(step)];
            auto get = [&](int i) { return uint32_t(line[size_t(std::clamp(i, 0, count - 1))]); };
            for (int i = 0; i < count; ++i) {
                uint32_t sum = 0;
                for (int k = -r; k <= r; ++k) sum += get(i + k);
                p[size_t(i) * size_t(step)] = uint8_t((sum * ww + (get(i - r - 1) + get(i + r + 1)) * fw + (1u << 23)) >> 24);
            }
        }
    };
    for (int i = 0; i < 3; ++i) pass(kH, kW, 1, kW);
    for (int i = 0; i < 3; ++i) pass(kW, kH, kW, 1);
    return m;
}

// the splat's closing shape, drawn four times as large and scaled down
Map patchShape()
{
    static constexpr int kPoints[][2] = {{182, 219}, {250, 218}, {262, 222}, {269, 236}, {263, 250}, {247, 255}, {235, 253},
                                         {226, 256}, {214, 254}, {204, 257}, {192, 256}, {181, 252}, {174, 244}, {176, 232}};
    Image big = blank(kW * 4, kH * 4);
    constexpr int n = int(std::size(kPoints));
    for (int y = 0; y < big.h; ++y) {
        std::vector<float> xs;
        for (int i = 0; i < n; ++i) {
            const int x0 = kPoints[i][0] * 4, y0 = kPoints[i][1] * 4, x1 = kPoints[(i + 1) % n][0] * 4, y1 = kPoints[(i + 1) % n][1] * 4;
            if (y0 == y1) {
                if (y == y0)
                    for (int x = std::min(x0, x1); x <= std::max(x0, x1); ++x) std::fill_n(at(big, x, y), 4, uint8_t(255));
                continue;
            }
            if (y < std::min(y0, y1) || y > std::max(y0, y1)) continue;
            const float x = float(y - y0) * (float(x1 - x0) / float(y1 - y0)) + float(x0);
            xs.push_back(x);
        }
        // a corner shared by two edges counts once where the outline goes on downwards
        for (int i = 0; i < n; ++i) {
            const int py = kPoints[(i + n - 1) % n][1], cy = kPoints[i][1], ny = kPoints[(i + 1) % n][1];
            if (y == cy * 4 && ((py < cy && ny > cy) || (py > cy && ny < cy))) {
                auto it = std::find(xs.begin(), xs.end(), float(kPoints[i][0] * 4));
                if (it != xs.end()) xs.erase(it);
            }
        }
        std::sort(xs.begin(), xs.end());
        for (size_t i = 1; i < xs.size(); i += 2) {
            const int from = int(std::floor(xs[i - 1] + 0.5f)), to = int(std::ceil(xs[i] - 0.5f));
            for (int x = from; x <= to; ++x) std::fill_n(at(big, x, y), 4, uint8_t(255));
        }
    }
    const Image small = resizeLanczos(big, kW, kH);
    Map m(size_t(kW) * kH);
    for (size_t i = 0; i < m.size(); ++i) m[i] = small.rgba[4 * i];
    return m;
}

bool withoutTwo(CartFiles& files, Image& out, std::string& err)
{
    auto joined = [&](int first, int count, Image& img) {
        img = blank(kW, kH);
        for (int k = 0; k < count; ++k) {
            const std::optional<Image> part = files.texture("scr_title.bin", first + k);
            if (!part) return false;
            paste(img, *part, k * 128, 0);
        }
        return true;
    };
    Image logo, under;
    if (!joined(31, 5, logo) || !joined(16, 4, under)) return err = "scr_title.bin cannot be read", false;
    auto grey = [&](int x, int y) { return under.rgba[4 * size_t(y * kW + x) + 3] > 20; };
    // the grey layer's 2: the piece of it under the words
    Map seen(size_t(kW) * kH, 0);
    std::vector<std::pair<int, int>> stack;
    for (int y = 270; y < 310 && stack.empty(); ++y)
        for (int x = 180; x < 340; ++x)
            if (grey(x, y)) {
                stack.push_back({y, x});
                seen[size_t(y * kW + x)] = 255;
                break;
            }
    if (stack.empty()) return err = "scr_title.bin: the title's 2 was not found", false;
    while (!stack.empty()) {
        const auto [y, x] = stack.back();
        stack.pop_back();
        for (int q = y - 1; q <= y + 1; ++q)
            for (int p = x - 1; p <= x + 1; ++p)
                if (222 <= q && q < 330 && 160 <= p && p < 360 && grey(p, q) && !seen[size_t(q * kW + p)])
                    seen[size_t(q * kW + p)] = 255, stack.push_back({q, p});
    }
    Map two = maxFilter(seen, 5);
    for (int y = 222; y < 330; ++y)
        for (int x = 171; x < 350; ++x) {
            const uint8_t* p = at(logo, x, y);
            if (p[0] > 190 && p[1] > 90 && p[2] < 70 && p[3] > 0) two[size_t(y * kW + x)] = 255;
        }
    Image rest = logo;
    for (size_t i = 0; i < two.size(); ++i)
        if (two[i]) std::fill_n(&rest.rgba[4 * i], 4, uint8_t(0));
    Map splat(size_t(kW) * kH, 0);
    for (size_t i = 0; i < splat.size(); ++i) {
        const uint8_t* p = &rest.rgba[4 * i];
        splat[i] = p[3] > 0 && p[1] < 30 && p[2] < 30 && p[0] < 175;
    }
    Image own = blank(kW, kH), mirrored = blank(kW, kH), moved = blank(kW, kH), fill = blank(kW, kH), halo = blank(kW, kH);
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x) {
            if (!splat[size_t(y * kW + x)]) continue;
            std::copy_n(at(rest, x, y), 4, at(own, x, y));
            if (y >= 228 && y < 292 && x >= 150 && x < 232) std::copy_n(at(rest, x, y), 4, at(mirrored, 420 - x, y));
            if (y >= 236 && y < 292 && x >= 150 && x < 215) std::copy_n(at(rest, x, y), 4, at(moved, x + 42, y));
        }
    const Map shape = patchShape();
    const Map soft = gaussian(maxFilter(shape, 7), 1.0);
    for (size_t i = 0; i < shape.size(); ++i) fill.rgba[4 * i] = 152, fill.rgba[4 * i + 3] = shape[i], halo.rgba[4 * i + 3] = soft[i];
    Image dark = blank(kW, kH), red = blank(kW, kH);
    for (const Image* part : {&own, &mirrored, &moved, &halo, &fill})
        for (size_t i = 0; i < part->rgba.size(); i += 4) {
            const uint8_t* p = &part->rgba[i];
            if (p[0] > 40 && p[3] > 0) {
                if (p[0] * p[3] > red.rgba[i] * red.rgba[i + 3]) std::copy_n(p, 4, &red.rgba[i]);
            } else if (p[3] > dark.rgba[i + 3])
                std::copy_n(p, 4, &dark.rgba[i]);
        }
    composite(dark, red);
    Image words = rest;
    for (size_t i = 0; i < splat.size(); ++i)
        if (splat[i]) std::fill_n(&words.rgba[4 * i], 4, uint8_t(0));
    composite(dark, words);
    out = std::move(dark);
    return true;
}

Image inkOnly(const Image& img)
{
    int x0 = img.w, y0 = img.h, x1 = -1, y1 = -1;
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x)
            if (img.rgba[4 * size_t(y * img.w + x) + 3]) x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
    if (x1 < 0) return img;
    Image out = blank(x1 - x0 + 1, y1 - y0 + 1);
    paste(out, img, -x0, -y0);
    return out;
}

// the logo on a picture that lies on HOTD1's screen where s027 does: (x, y) -> (x * scale + left, y * scale + top)
Image placed(const Image& logo, int w, int h, double scale, double left, double top)
{
    const Image big = resizeLanczosRgba(logo, roundEven(640 * scale), roundEven(512 * scale));
    Image out = blank(w, h);
    paste(out, big, roundEven(left), roundEven(top));
    return out;
}

Image fitted(const Image& logo, double bw, double bh)
{
    const Image ink = inkOnly(logo);
    const double k = std::min(bw / ink.w, bh / ink.h);
    return resizeLanczosRgba(ink, roundEven(ink.w * k), roundEven(ink.h * k));
}

} // namespace

BuildResult titleMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress, std::vector<std::string>&,
                        std::string& err)
{
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    if (progress && !progress(0, 1, "title logo")) return BuildResult::Cancelled;
    Image logo;
    if (!withoutTwo(files, logo, err)) return BuildResult::Failed;
    const std::filesystem::path arcade = root / "hud" / "arcade", pc = root / "hud" / "pc";
    // HOTD1's logo is two sprites: s027 (arcade: the shadows and the man; PC: the whole logo) and s026 (the words). The new
    // logo goes in s027's place and s026 is hidden. s027's box is narrower than HOTD2's logo: moved and widened in hud.ini
    constexpr double kWide = 1.06618;
    double k = 992 / (496 * kWide);
    // arcade: HOTD2's 640 x 480 fits the 384-line screen's height (0.8) centred, on a picture of twice the box's size
    const Image onArcade = placed(logo, 992, 544, .8 * k, (-8 - (248 - 248 * kWide)) * k, -(144 - 136 * kWide) * k);
    const double w = 645 * kWide, h = 340 * kWide, left = 10 + 645 / 2.0 - 10 - w / 2, top = 30 + 340 / 2.0 - 20 - h / 2;
    k = 1290 / w;
    const Image onPc = placed(logo, 1290, 680, k, -left * k, -top * k);
    // the 1998 PC menu's title (p0d3), fitted where HOTD1's stands above the menu; the Remake menu's logo (p0d4)
    Image menu = blank(640, 480), remake = blank(645, 340);
    const Image above = fitted(logo, 524, 182);
    paste(menu, above, 326 - above.w / 2, 8);
    paste(remake, fitted(logo, 625, 330), 10, 1);
    if (!writePng(arcade / "title_s027.png", onArcade, err) || !writePng(pc / "title_s027.png", onPc, err) ||
        !writePng(pc / "title_p0d3.png", menu, err) || !writePng(pc / "title_p0d4.png", remake, err))
        return BuildResult::Failed;
    const char* mod = "; HOTD2's title logo without its 2, built from your own copy\n[mod]\nname = Title Logo\nauthor = ReWrithe\n"
                      "version = 1\ndescription = HOTD2's title logo, without its 2, wherever The House of the Dead's logo "
                      "shows\ntype = textures\ndefault = on\n";
    const char* ini = "[s026]\nhide = yes\n\n[s027]\nx = -8\ny = -16\nscale = 1.06618\n";
    return writeText(root / "hud" / "hud.ini", ini, err) && writeText(root / "mod.ini", mod, err) ? BuildResult::Ok
                                                                                                  : BuildResult::Failed;
}

} // namespace hotd::hotd2
