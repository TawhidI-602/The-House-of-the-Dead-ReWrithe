// HOTD2 add-on: the class of each texel of the pack people's pictures (creator_classes.h). The prototype's classes.py:
// the pictures are told apart by their digest, their classes by their colors and places. No game data is here. Our own
// code.
#include "addon/hotd2/creator_classes.h"

#include "addon/hotd2/md5.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace hotd::hotd2 {

namespace {

// pictures by the first 4 digits of their keys
constexpr const char* kSkin =
    "0005 5087 2a04 85a9 4291 61cf 65e6 9380 ef54 b082 1494 b7ef 66f0 7b7f b0ba 72d2 658b 4d84 7ce7 cd32 "
    "be10 6b73 d8ab 05ae dd87 e88d a050 b3b6 2262 cbd9 6ae6 ce38 3c9a 12b8 7462 5e0c 2e87 a8ff 14d5 a22f "
    "bab0 4ca4 c346 7dd6 1885 709d 0344 b84e 904b ff18 e80e 82df aff3 ";
constexpr const char* kHair =
    "3b45 01e6 e29e b5e7 ea6a 3803 2873 7b26 9510 b30d ff3c f810 00a2 4f75 3e96 32ae 9e1d 041d e724 ";
constexpr const char* kKeep =
    "0417 5127 c173 7e3a 9c09 5f61 9e79 167d ad4f f237 681d 52b2 ba73 ";
constexpr const char* kHairskin =
    "34ed b800 98a7 b076 4095 c4f5 fac1 874b a3cc d145 8261 f413 6121 3b0e ";
constexpr const char* kEye =
    "06c7 cf35 5cc3 ";
constexpr const char* kFace =
    "0fe3 b8ef 4403 a474 5a9d 5a87 3816x ed58 5b8a a1d7 8bf5 3233 dff0 dcd9 4c0f 01f3 4341 3b7b 3bf4 5fe0 "
    "17e1 5082 9a16 caf2 5ecd 3ffe a151 927b 3597 ";
constexpr const char* kPeoplecloth =
    "1b5a e6b8 d7cb a449 5021 5324 832e f133 3018 a4ce 0670 5ecb f9a0 6979 fff7 c4b5 5ecb b547 e6f7 1d68 "
    "f392 04e7 90eb d6f5 e35a ";
constexpr const char* kMixed =
    "d736 b271 c3da a57c 8116 d368 c112 5f62 c9ae 7775 736c 2f08 fbbd 38a5 ce9d f235 ";
constexpr const char* kZhair =
    "745b bd36 d2e9 afe5 15d6 0d39 c98e e258 bd61 3be9 ";
constexpr const char* kZkeep =
    "bac2 121c 3001 566f eaef ee38 aab0 bcc4 a475 0abf 3385 340b 32ad 0cbf 106e d635 5642 6398a 742b 0a46 "
    "a03a cc35 ca1a 9af7 bac5 39c6 a537 130c a1d7 a693 0bfd 2d42 ef15 4cd9 f7c7 aba4 2dca 6850 7e3c a159 "
    "e4f2 46bc 7581 e873 1360 35fb 3c3f f41x ";
constexpr const char* kZface =
    "0fe3 b8ef 4403 a474 5a9d 5a87 3816x 4987 bccf a3c5 e12e 6710 bdec 87bf 6fce 3288 c293 1eec bb6f 2134 "
    "14c7 9049 2a00 f41b 272d 19a6 6e04 f9b7 efa3 96a1 0714 53cc 75e6 80ab 3a95 e669 7be5 ";
constexpr const char* kMetal =
    "de7d ";
constexpr const char* kZclothhead =
    "2f37 3a02 a9af 3199 a113 c731 ";
constexpr const char* kZskin =
    "d42a e7ce 971d 7f9c 5ad5x 9419 ab2a d706 d013 94c3 7ee4 5178 02c7 6385 d093 a725 27f1 49e7 e730 0024 "
    "9ce8 6a5a e404 d1b2 48d2 991b 0317 07a2 64d3 f95a ee54 7504 0edd 390b 9852 1322 d446 a083 af0c 73e5 "
    "974b 29e5 16b8 b9d0 a529 643a 5b41 7307 85fd 99c7 2821 d854 ed49 4ebb 3ce7 31b7 7461 d54a a9d9 0529 "
    "d801 bc59 491d ddda 4b5a c99b da54 081d 14ec 290f e4b5 aeea 75f9 876c 1144 92a0 6ff5 7f71 3789 9fbe "
    "66b4 7340 9daa e136 db79 22fa 85a8 502c a77b d697 cdbf 44fa 836b ";
constexpr const char* kZmix =
    "f6d8 cf1f 85cd 0f38 08d4 9469 2956 fa9e bee0 ead0 edaf c615 2429 9b4a eef1 b11d 95df ";
constexpr const char* kBskin =
    "fb24 a56d 5611 4373 3d4c f941 6cce 6396 e9d7 cac6 fd52 9920 6932 5bf2 186d dd38 2878 fda7 757b 448e "
    "aa83 82cb 7d85 dcb1 f1d6 a76c ff8c 02b5 0d32 9cc4 29de ";
constexpr const char* kBkeep =
    "b24c f829 00c4 10c7 561b 5eb4 a470 946e c416 8c13 3d52 b249 0575 1d4c 95e9 5a6c cf0a fa7c 69bc 1940 "
    "bfd2 ";
constexpr const char* kBblood =
    "2a0f d62b 9700 800e bd0a 511a 5df1 3712 ";
constexpr const char* kBhair =
    "eacb 2226 c4b0 a791 8345 fe69 7aa7 93ed dab7 a24f db48 934f 2107 ";
constexpr const char* kBmage =
    "9bae a4b1 2f7a 0499 d5de e565 5655 fe31 aa8c b030 2594 510e 2c94 df37 a1ba a99a 0cc0 85b6 bf1d ";
constexpr const char* kJacket =
    "e710 5e01 5198 4572 ";
constexpr const char* kJackethips =
    "cec0 ec7e ";
constexpr const char* kVesthips =
    "cb83 ";

// jeans with their belt, buckles: the box that is kept (of the picture's width and height)
struct BeltBox {
    const char* pictures;
    double x0, y0, x1, y1;
};
constexpr BeltBox kBelts[] = {{"51bc aa6e dc8b 2548 9c4c b1c1 ", 0, 0, 1, .34},
                              {"9074 db6c 8584 b507 ", .8, 0, 1, .16},
                              {"be0a c48f 967e b222 a8b3 f8b2 ", .38, 0, .62, .36},
                              {"a001 ", .4, .05, .6, .35}};

bool in(const char* list, const std::string& k) { return (" " + std::string(list) + " ").find(" " + k + " ") != std::string::npos; }

using Mask = std::vector<uint8_t>;

// the picture's colors texel by texel
struct Colors {
    int w, h;
    std::vector<double> hue, sat, val, lum;
    Mask opaque, warm, red;
};

Colors colorsOf(const Image& t)
{
    const size_t n = size_t(t.w) * size_t(t.h);
    Colors c{t.w, t.h, std::vector<double>(n), std::vector<double>(n), std::vector<double>(n), std::vector<double>(n),
             Mask(n), Mask(n), Mask(n)};
    for (size_t i = 0; i < n; ++i) {
        const double r = t.rgba[4 * i] / 255.0, g = t.rgba[4 * i + 1] / 255.0, b = t.rgba[4 * i + 2] / 255.0;
        const double mx = std::max({r, g, b}), d = mx - std::min({r, g, b}), dd = std::max(d, 1e-9);
        double h = mx == r ? std::fmod((g - b) / dd, 6.0) : mx == g ? (b - r) / dd + 2 : (r - g) / dd + 4;
        if (h < 0) h += 6;
        c.hue[i] = h / 6;
        c.sat[i] = mx > 0 ? d / std::max(mx, 1e-9) : 0;
        c.val[i] = mx;
        c.lum[i] = r * .299 + g * .587 + b * .114;
        c.opaque[i] = t.rgba[4 * i + 3] >= 128;
        c.warm[i] = c.hue[i] < .13 || c.hue[i] > .93;
        c.red[i] = (c.hue[i] < .045 || c.hue[i] > .955) && c.sat[i] > .5 && mx > .12;
    }
    return c;
}

// a mask from a rule over (texel, its middle's x and y as parts of the picture)
Mask where(const Colors& c, const std::function<bool(size_t, double, double)>& rule)
{
    Mask m(c.lum.size());
    for (int y = 0; y < c.h; ++y)
        for (int x = 0; x < c.w; ++x) {
            const size_t i = size_t(y * c.w + x);
            m[i] = rule(i, (x + .5) / c.w, (y + .5) / c.h);
        }
    return m;
}

// a texel stays when at least `need` of the 3 x 3 around it are set (the edges repeated)
Mask smooth(const Colors& c, const Mask& m, int need = 5)
{
    Mask o(m.size());
    for (int y = 0; y < c.h; ++y)
        for (int x = 0; x < c.w; ++x) {
            int set = 0;
            for (int a = -1; a <= 1; ++a)
                for (int b = -1; b <= 1; ++b)
                    set += m[size_t(std::clamp(y + a, 0, c.h - 1) * c.w + std::clamp(x + b, 0, c.w - 1))];
            o[size_t(y * c.w + x)] = set >= need;
        }
    return o;
}

// the set texels of `ok` reached from those of `seed`, side by side
Mask grow(const Colors& c, const Mask& seed, const Mask& ok)
{
    Mask m(ok.size(), 0);
    std::vector<size_t> open;
    auto take = [&](size_t i) {
        if (ok[i] && !m[i]) m[i] = 1, open.push_back(i);
    };
    for (size_t i = 0; i < seed.size(); ++i)
        if (seed[i]) take(i);
    const size_t w = size_t(c.w);
    while (!open.empty()) {
        const size_t i = open.back();
        open.pop_back();
        if (i >= w) take(i - w);
        if (i + w < ok.size()) take(i + w);
        if (i % w) take(i - 1);
        if (i % w + 1 < w) take(i + 1);
    }
    return m;
}

// only the patches of at most `most` texels (an eye, not a forehead)
Mask small(const Colors& c, const Mask& m, double most)
{
    Mask out(m.size(), 0), left = m;
    for (size_t at = 0; at < left.size(); ++at) {
        if (!left[at]) continue;
        Mask seed(m.size(), 0);
        seed[at] = 1;
        const Mask patch = grow(c, seed, left);
        size_t n = 0;
        for (size_t i = 0; i < patch.size(); ++i)
            if (patch[i]) left[i] = 0, ++n;
        if (double(n) <= most)
            for (size_t i = 0; i < patch.size(); ++i) out[i] |= patch[i];
    }
    return out;
}

double median(const Colors& c, const Mask& m, double otherwise)
{
    std::vector<double> v;
    for (size_t i = 0; i < m.size(); ++i)
        if (m[i]) v.push_back(c.lum[i]);
    if (v.empty()) return otherwise;
    std::sort(v.begin(), v.end());
    return (v[(v.size() - 1) / 2] + v[v.size() / 2]) / 2;
}

void paint(std::vector<uint8_t>& out, const Mask& m, uint8_t cls)
{
    for (size_t i = 0; i < m.size(); ++i)
        if (m[i]) out[i] = cls;
}

CreatorClass whole(const char* tag) { return {tag, {}}; }
CreatorClass texels(std::vector<uint8_t> c) { return {"texels", std::move(c)}; }

} // namespace

std::string pictureKey(const Image& picture)
{
    std::vector<uint8_t> data;
    data.reserve(size_t(picture.w) * size_t(picture.h) * 3 + 32);
    for (size_t i = 0; i + 3 < picture.rgba.size(); i += 4)
        data.insert(data.end(), picture.rgba.begin() + std::ptrdiff_t(i), picture.rgba.begin() + std::ptrdiff_t(i + 3));
    const std::string size = "(" + std::to_string(picture.h) + ", " + std::to_string(picture.w) + ", 4)";
    data.insert(data.end(), size.begin(), size.end());
    return md5Hex(data).substr(0, 8);
}

// hair painted at the top of a face's picture (user 2026-12-29: the front of zombie Goldman's hair stayed black under a white hair
// color): what is dark there and reaches the picture's top edge
struct Hairline { const char* pictures; double bottom, darker, half; };   // (the lowest row, the brightest texel, as far from the middle column)
constexpr Hairline kHairlines[] = {{"bb6f", .27, .22, .5}, {"e12e", .28, .42, .24}, {"efa3", .30, .22, .5}, {"4403 a474", .30, .30, .5}, {"5a9d 5a87", .27, .20, .5}};
Mask hairline(const Colors& col, const std::string& k)
{
    for (const Hairline& h : kHairlines) {
        if (!in(h.pictures, k)) continue;
        const Mask top = where(col, [&](size_t i, double, double) { return i < size_t(col.w); });
        return grow(col, top, where(col, [&](size_t i, double x, double y) { return y < h.bottom && col.lum[i] < h.darker && std::abs(x - .5) < h.half; }));
    }
    return Mask(col.lum.size(), 0);
}

CreatorClass creatorBloodMark(const Image& picture, bool skin)
{
    const Colors col = colorsOf(picture);
    std::vector<uint8_t> c(col.lum.size(), skin ? 1 : 0);
    for (size_t i = 0; i < c.size(); ++i) {
        const int r = picture.rgba[4 * i], g = picture.rgba[4 * i + 1], b = picture.rgba[4 * i + 2];
        if (col.red[i] && std::abs(g - b) < .3 * std::max(r, 1)) c[i] = 3;
    }
    return texels(std::move(c));
}

CreatorClass creatorClass(const std::string& key, const Image& picture, bool head)
{
    const std::string k = key.substr(0, 4);
    Colors col = colorsOf(picture);
    const size_t n = col.lum.size();
    const auto &hh = col.hue, &s = col.sat, &v = col.val, &l = col.lum;
    const Mask& warm = col.warm;
    Mask red = col.red;
    auto redAbove = [&](double sat, bool notOrange, int need) {
        const Mask m = where(col, [&](size_t i, double, double) {
            return red[i] && s[i] > sat && (notOrange ? hh[i] > .004 : hh[i] < .02 || hh[i] > .98);
        });
        red = smooth(col, m, need);
    };
    // (brown flesh is no blood)
    if (in("64d3 f95a 99c7 85fd 9fbe aeea e4b5 4b5a ddda 491d 31b7 d446 d1b2 6fce 9049 49e7 5178 16b8 29e5 6ff5 7f71 e136 db79 "
           "7be5 0edd 390b 081d 4c61 e6f6", k))
        redAbove(.72, true, 5);
    if (in("971d 7f9c", k)) std::fill(red.begin(), red.end(), uint8_t(0));   // (Ricky's bare muscle: an arm of its own color)
    if (in("25c4 30a8 b01f 1069 116b 6dbe e5b8 5ad5 3476 4052 5527 c9d3 a849 e0bd ce8b caad 9b4a 85cd ead0 edaf 0f38 08d4 fa9e "
           "e7ce d42a 3374 4d3d", k))
        redAbove(.80, false, 6);

    // the recap Samson's beard (fa7c) and face (7d85), one drawing twice: the shaggy patch along his jaw; the renderer finds the
    // moustache by it (samsonBeard; user 2026-12-29)
    if (k == "fa7c" || k == "7d85") {
        std::vector<uint8_t> c(n, k == "fa7c" ? 2 : 1);
        paint(c, where(col, [&](size_t, double x, double y) { return x < .67 && y >= .79 - .36 * std::max(x - .08, 0.0); }), 5);
        return texels(std::move(c));
    }
    if (in(kBskin, k) || in("3816 db0a b629", k)) return whole("skin");
    if (in(kBkeep, k)) return whole("keep");
    if (in(kBhair, k)) return whole("cloth");
    if (in(kBblood, k)) return texels(std::vector<uint8_t>(n, 3));
    if (in(kBmage, k)) {
        const Mask flesh = where(col, [&](size_t i, double, double) {
            const uint8_t* p = &picture.rgba[4 * i];
            return (p[0] - double(std::max(p[1], p[2]))) / std::max<double>(p[0], 1) > .26;
        });
        std::vector<uint8_t> c = smooth(col, flesh);
        if (k == "2f7a") {
            std::fill(c.begin(), c.end(), uint8_t(1));
            paint(c, where(col, [&](size_t i, double, double) {
                      const int y = int(i / size_t(col.w));
                      return double(y) / col.h > .68 && hh[i] > .06 && hh[i] < .18 && l[i] > .35;
                  }), 2);
        }
        return texels(std::move(c));
    }
    if (k == "6398" && median(col, col.opaque, 0) >= 0) {
        std::vector<double> sats;
        for (size_t i = 0; i < n; ++i)
            if (col.opaque[i]) sats.push_back(s[i]);
        std::sort(sats.begin(), sats.end());
        if (!sats.empty() && (sats[(sats.size() - 1) / 2] + sats[sats.size() / 2]) / 2 > .4) {
            std::vector<uint8_t> c(n, 1);
            paint(c, red, 3);
            return texels(std::move(c));
        }
    }
    if (in(kZhair, k) && k != "3be9" && k != "bd36" && k != "745b") return whole("cloth");
    if (in(kZkeep, k) || in(kZclothhead, k)) return whole("keep");
    if (in(kMetal, k)) return whole(head ? "keep" : "cloth");   // (a bare metal head has no hair: user 2026-12-29)
    if (in(kZskin, k) || in(kZface, k) || in(kZmix, k) || in("3be9 bd36 745b", k)) {
        std::vector<uint8_t> c(n, 1);
        const double med = median(col, col.opaque, .3);
        if (in(kZface, k)) {
            const Mask teeth = where(col, [&](size_t i, double x, double y) {
                return y > .60 && y < .97 && std::abs(x - .5) < .26 && l[i] > std::max(.42, 1.5 * med) && hh[i] < .2;
            });
            if (!in("bb6f 272d 6710 c293", k)) paint(c, smooth(col, teeth, 4), 2);   // teeth
            const double bright = in("f41b bb6f efa3 272d e12e", k) ? .74 : 9;
            const Mask eye = where(col, [&](size_t i, double x, double y) {
                return y > .36 && y < .60 && std::abs(x - .5) < .34 && l[i] > bright && s[i] < .25;
            });
            paint(c, small(col, smooth(col, eye, 4), .022 * col.h * col.w), 2);
        }
        if (k == "bd36") paint(c, smooth(col, where(col, [&](size_t i, double, double) { return l[i] < .62 * med; })), 0);
        if (k == "745b")
            paint(c, where(col, [&](size_t, double x, double y) { return std::abs(x - .5) < .22 && y < .6; }), 0);
        if (k == "3be9") {
            std::fill(c.begin(), c.end(), uint8_t(2));
            paint(c, where(col, [&](size_t i, double, double) { return hh[i] > .45 && hh[i] < .7 && s[i] > .12; }), 0);
        }
        if (in(kZmix, k)) {
            const Mask flesh = where(col, [&](size_t i, double, double) {
                if (k == "9469" || k == "2956") return !red[i];   // torn muscle is kept with the blood
                if (k == "eef1" || k == "b11d") return hh[i] < .12 && s[i] > .2;
                if (k == "f6d8" || k == "cf1f") return true;
                return ((hh[i] > .13 && hh[i] < .55) || s[i] < .22) && l[i] > .16;
            });
            std::fill(c.begin(), c.end(), uint8_t(0));
            paint(c, smooth(col, flesh), 1);
        }
        // mouths, gums, eyes and Lance's lamp are red but no wound: they keep their own color (2), never the blood's
        // (user 12-27: "I think lance's head is broken": his gums turned green with Creature Blood)
        Mask wound = red;
        const bool whole0 = in("4987 6e04 0714 53cc", k);   // (no wound on the picture: every red texel is his own)
        if (whole0 || in("e12e 14c7 9049 2a00 f41b 96a1", k)) {
            const Mask own = where(col, [&](size_t i, double x, double y) {
                return red[i] && (whole0 || (y > .60 && y < .97 && std::abs(x - .5) < .32));
            });
            paint(c, own, 2);
            for (size_t i = 0; i < n; ++i)
                if (own[i]) wound[i] = 0;
        }
        paint(c, hairline(col, k), 0);
        if (in("5a9d 5a87", k)) std::fill(wound.begin(), wound.end(), uint8_t(0));   // (Dr. Curien: what is red there is his hair's edge)
        paint(c, wound, 3);
        for (size_t i = 0; i < n; ++i)
            if (col.opaque[i] && c[i] != 1) return texels(std::move(c));
        return whole("skin");
    }
    if (in(kJacket, k)) return texels(std::vector<uint8_t>(n, 4));
    if (in(kJackethips, k) || in(kVesthips, k)) {   // 4: the Top's color, on the bottom's piece
        std::vector<uint8_t> c(n, 0);
        const bool jacket = in(kJackethips, k);
        paint(c, where(col, [&](size_t, double px, double py) {
                  const double x = px * 128, y = py * 128;
                  return jacket ? y < 73 : y < 90 - .22 * std::max(x - 70, 0.0) && !(std::abs(x - 63) < .3 * (y - 58));
              }), 4);
        return texels(std::move(c));
    }
    if (in(kSkin, k)) return whole("skin");
    if (in(kKeep, k)) return whole("keep");
    if (in(kHair, k)) return whole("cloth");
    std::vector<uint8_t> c(n, 0);
    if (in(kHairskin, k)) {
        paint(c, smooth(col, where(col, [&](size_t i, double, double) {
                  return (warm[i] && l[i] > .24 && s[i] > .12 && s[i] < .8) || (l[i] > .42 && warm[i]);
              })), 1);
        if (in("34ed 98a7", k)) {   // Dr. Curien's: the hair hangs from the picture's top; the dark in the ear under it is none (user 2026-12-29)
            const Mask top = where(col, [&](size_t i, double, double) { return i < size_t(col.w); });
            const Mask hair = grow(col, top, where(col, [&](size_t i, double, double) { return c[i] == 0; }));
            for (size_t i = 0; i < n; ++i)
                if (!hair[i]) c[i] = 1;
        }
        return texels(std::move(c));
    }
    if (in(kEye, k)) {
        std::fill(c.begin(), c.end(), uint8_t(1));
        paint(c, where(col, [&](size_t, double x, double y) {
                  return std::pow((x - .5) / .40, 2) + std::pow((y - .52) / .36, 2) < 1;
              }), 2);
        return texels(std::move(c));
    }
    if (in(kFace, k)) {
        const Mask middle = where(col, [&](size_t, double x, double y) { return y > .4 && y < .9 && x > .25 && x < .75; });
        const double med = median(col, middle, 0);
        const bool deep = in("5b8a a1d7 ed58", k);
        const Mask dark = where(col, [&](size_t i, double, double) { return l[i] < (k == "caf2" ? .45 : .62) * med; });
        const Mask edge = where(col, [&](size_t i, double x, double y) {
            return i < size_t(col.w) || (y < .5 && (x < .03 || x > .97));
        });
        const Mask hair = grow(col, edge, where(col, [&](size_t i, double, double y) { return dark[i] && y < (deep ? 1 : .42); }));
        std::fill(c.begin(), c.end(), uint8_t(1));
        paint(c, smooth(col, where(col, [&](size_t i, double, double) { return dark[i] && !hair[i]; }), 4), 2);
        if (!deep) {
            const Mask eyes = where(col, [&](size_t i, double, double y) {
                return y > .30 && y < .52 && ((s[i] < .16 && l[i] > .25) || (hh[i] > .4 && hh[i] < .75 && s[i] > .1));
            });
            const Mask soft = smooth(col, eyes, 3);
            paint(c, where(col, [&](size_t i, double x, double) { return soft[i] && std::abs(x - .5) < .36; }), 2);
        }
        paint(c, where(col, [&](size_t i, double x, double y) { return c[i] == 2 && y > .6 && std::abs(x - .5) > .24 && warm[i]; }), 1);
        paint(c, where(col, [&](size_t i, double, double y) { return c[i] == 2 && y > .88; }), 1);   // the jaw's shade
        paint(c, hair, 0);
        return texels(std::move(c));
    }
    if (in(kMixed, k)) {
        const bool pale = in("736c 2f08 fbbd 38a5", k), worn = in("c9ae 7775", k);
        if (worn) std::fill(c.begin(), c.end(), uint8_t(2));
        paint(c, smooth(col, where(col, [&](size_t i, double, double) {
                  if (pale) return (hh[i] < .12 || hh[i] > .95) && s[i] > .35 && l[i] > .36;
                  if (worn) return warm[i] && s[i] > .14 && l[i] > .15;
                  return warm[i] && s[i] > .18 && l[i] > .30;
              })), 1);
        return texels(std::move(c));
    }
    for (const BeltBox& b : kBelts) {
        if (!in(b.pictures, k)) continue;
        Mask box = where(col, [&](size_t, double x, double y) { return x >= b.x0 && x <= b.x1 && y >= b.y0 && y <= b.y1; });
        if (b.x0 > .3 && b.x0 < .8) {
            std::vector<double> all = v;
            std::sort(all.begin(), all.end());
            const double mid = (all[(n - 1) / 2] + all[n / 2]) / 2;
            const Mask metal = smooth(col, where(col, [&](size_t i, double, double) { return v[i] > 1.25 * mid || s[i] < .18; }), 4);
            for (size_t i = 0; i < n; ++i) box[i] &= metal[i];
        }
        if (b.x0 == .8)
            for (size_t i = 0; i < n; ++i) box[i] &= v[i] > .35;
        if (b.x1 == 1 && b.x0 == 0) {
            for (size_t i = 0; i < n; ++i) box[i] &= !(hh[i] > .5 && hh[i] < .68 && s[i] > .25);
            box = smooth(col, box);
        }
        paint(c, box, 2);
        return texels(std::move(c));
    }
    size_t opaque = 0, bloody = 0;
    for (size_t i = 0; i < n; ++i)
        if (col.opaque[i]) ++opaque, bloody += red[i];
    const double part = opaque ? double(bloody) / double(opaque) : 0;
    if (!head && part > .015 && part < .6 && !in(kPeoplecloth, k)) {   // cloth with blood on it
        paint(c, red, 3);
        return texels(std::move(c));
    }
    return whole(head ? "keep" : "cloth");
}

} // namespace hotd::hotd2
