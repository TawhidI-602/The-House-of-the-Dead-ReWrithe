#include "game/pack_scene.h"

#include "game/hud_mods.h"
#include "game/pack_cards.h"
#include "game/preview_art.h"
#include "game/sights.h"
#include "render/ttf.h"
#include "util/png_read.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

namespace hotd::game::packscene {

namespace fs = std::filesystem;

namespace {

constexpr const char* kSample = "Others are still inside. Save them.";   // (the first researcher's line, as in the picture)

std::string slurp(const fs::path& p)
{
    std::ifstream f(p, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}
bool png(const fs::path& p, Picture& out)
{
    std::string err;
    std::error_code ec;
    return fs::is_regular_file(p, ec) && readPngRgba(p.string(), out.w, out.h, out.rgba, err);
}

Picture canvas(int w, int h, uint8_t shade = 0, uint8_t alpha = 0)
{
    Picture c;
    c.w = w, c.h = h, c.rgba.assign(size_t(w) * size_t(h) * 4, shade);
    for (size_t i = 3; i < c.rgba.size(); i += 4) c.rgba[i] = alpha;
    return c;
}

// `in` laid over the canvas in the box x, y, w, h (canvas pixels): averaged where it gets smaller, smooth where larger
void lay(Picture& c, const Picture& in, float x, float y, float w, float h, float opacity = 1.0f)
{
    if (in.w <= 0 || in.h <= 0 || w <= 0 || h <= 0 || in.rgba.size() < size_t(in.w) * size_t(in.h) * 4) return;
    const float kx = float(in.w) / w, ky = float(in.h) / h;
    const int nx = std::max(1, int(std::ceil(kx))), ny = std::max(1, int(std::ceil(ky)));
    for (int py = std::max(0, int(std::floor(y))); py < std::min(c.h, int(std::ceil(y + h))); ++py)
        for (int px = std::max(0, int(std::floor(x))); px < std::min(c.w, int(std::ceil(x + w))); ++px) {
            float acc[4] = {};
            for (int j = 0; j < ny; ++j)
                for (int i = 0; i < nx; ++i) {
                    const float u = (float(px) + (float(i) + 0.5f) / float(nx) - x) * kx - 0.5f, v = (float(py) + (float(j) + 0.5f) / float(ny) - y) * ky - 0.5f;
                    const int u0 = int(std::floor(u)), v0 = int(std::floor(v));
                    const float fu = u - float(u0), fv = v - float(v0);
                    for (int b = 0; b < 2; ++b)
                        for (int a = 0; a < 2; ++a) {
                            const int sx = u0 + a, sy = v0 + b;
                            if (sx < 0 || sy < 0 || sx >= in.w || sy >= in.h) continue;
                            const uint8_t* s = &in.rgba[(size_t(sy) * size_t(in.w) + size_t(sx)) * 4];
                            const float k = (a ? fu : 1 - fu) * (b ? fv : 1 - fv) * float(s[3]) / 255.0f;
                            for (int q = 0; q < 3; ++q) acc[q] += k * float(s[q]);
                            acc[3] += k;
                        }
                }
            const float n = float(nx * ny), a = acc[3] / n * opacity;
            if (a <= 0.002f) continue;
            uint8_t* d = &c.rgba[(size_t(py) * size_t(c.w) + size_t(px)) * 4];
            const float da = float(d[3]) / 255.0f, oa = a + da * (1 - a);
            for (int q = 0; q < 3; ++q) d[q] = uint8_t(std::clamp((acc[q] / acc[3] * a + float(d[q]) * da * (1 - a)) / oa, 0.0f, 255.0f) + 0.5f);
            d[3] = uint8_t(std::min(1.0f, oa) * 255.0f + 0.5f);
        }
}

// a mod's hud\ folder: its pictures by id, its hud.ini
struct HudFiles {
    std::map<std::string, fs::path> files;
    std::map<std::string, hudmods::Style> styles;
};
HudFiles hudFiles(const std::string& modDir)
{
    HudFiles out;
    std::error_code ec;
    const fs::path hud = fs::path(modDir) / "hud";
    for (const fs::path& dir : {hud / "arcade", hud})   // (a picture for the arcade's models first)
        for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string stem = it->path().stem().string();
            if (it->path().extension() != ".png" || stem.find(".mask") != std::string::npos) continue;
            if (const std::string id = hudmods::idOfStem(stem); !id.empty()) out.files.emplace(id, it->path());
        }
    out.styles = hudmods::parseIni(slurp(hud / "hud.ini")).styles;
    return out;
}

// player 1's corner of the HUD as the game places it (cells of 8 pixels of the 496 x 384 screen; port/hud_state.cpp): his
// sign, three lamps, six bullets, the RELOAD prompt over them
bool hudCorner(const std::string& modDir, const Hotd1Art& art, Picture& out)
{
    struct Piece { uint32_t sprite; float x, y; };
    std::vector<Piece> pieces;
    for (int i = 0; i < 3; ++i) pieces.push_back({0x14, float(48 + 32 * i), 43 * 8});
    for (int i = 0; i < 3; ++i) pieces.push_back({0xB7, float(56 + 32 * i), 42 * 8});
    pieces.push_back({0xE, 16, 42 * 8});
    for (int i = 0; i < 6; ++i) pieces.push_back({0x10, float(16 + 16 * i), 38 * 8});
    pieces.push_back({0x36, 32, 30 * 8});
    constexpr float kX = 4, kY = 228, kW = 216, kH = 152, S = 4;
    out = canvas(int(kW * S), int(kH * S));
    const HudFiles mod = modDir.empty() ? HudFiles{} : hudFiles(modDir);
    std::map<uint32_t, Picture> own;
    std::map<uint32_t, float> first;   // (spacing: a row's copies from its first one)
    std::map<uint32_t, int> nth;
    bool any = false;
    for (const Piece& p : pieces) {
        if (!own.count(p.sprite)) {
            Picture o;
            if (!art.arcade || !art.arcade(p.sprite, o)) o = {};
            own[p.sprite] = o;
        }
        const Picture& box = own[p.sprite];
        const std::string id = hudmods::spriteId(p.sprite);
        hudmods::Style st;
        if (const auto it = mod.styles.find(id); it != mod.styles.end()) st = it->second;
        if (st.hide) continue;
        Picture theirs;
        const auto file = mod.files.find(id);
        const bool made = file != mod.files.end() && png(file->second, theirs);
        if (!made && box.w <= 0) continue;
        const Picture& pic = made ? theirs : box;
        const float bw = box.w > 0 ? float(box.w) : float(pic.w), bh = box.h > 0 ? float(box.h) : float(pic.h);
        float x = p.x;
        const int k = nth[p.sprite]++;
        if (!k) first[p.sprite] = x;
        if (st.spacing > 0) x = first[p.sprite] + float(k) * st.spacing;
        const float w = bw * st.scale, h = bh * st.scale;
        lay(out, pic, (x + st.dx + (bw - w) / 2 - kX) * S, (p.y + st.dy + (bh - h) / 2 - kY) * S, w * S, h * S);
        any = true;
    }
    return any;
}

// the chapter card of Chapter 1, with every layer in its place
bool card(const std::string& modDir, const Hotd1Art& art, Picture& out)
{
    if (modDir.empty()) return art.arcade && art.arcade(0x32, out);
    const fs::path dir = fs::path(modDir) / "cards";
    const packcards::Deck deck = packcards::parse(slurp(dir / "cards.ini"), dir.string());
    int best = -1;
    float most = 0;
    for (int f = 0; f + 1 < 180; ++f) {   // (the frame that shows most of it, standing still: no layer twice, none on the move)
        float n = 0;
        const std::vector<packcards::Quad> now = packcards::at(deck, 0, false, f), next = packcards::at(deck, 0, false, f + 1);
        std::map<const packcards::Picture*, int> copies;
        for (size_t i = 0; i < now.size(); ++i) {
            const packcards::Quad& q = now[i];
            const bool still = i < next.size() && next[i].pic == q.pic && next[i].x == q.x && next[i].y == q.y && next[i].sx == q.sx && next[i].sy == q.sy;
            n += ++copies[q.pic] > 1 || !still ? -1.0f : q.a;
        }
        if (n > most + 0.01f) most = n, best = f;
    }
    if (best < 0) return false;
    out = canvas(int(deck.w), int(deck.h), 0, 255);
    for (const packcards::Quad& q : packcards::at(deck, 0, false, best)) {
        Picture p;
        if (!png(q.pic->file, p)) continue;
        const float w = float(p.w) * q.sx, h = float(p.h) * q.sy;
        lay(out, p, q.x - w / 2, q.y - h / 2, w, h, q.a);
    }
    return true;
}

bool title(const std::string& modDir, const Hotd1Art& art, Picture& out)
{
    if (!modDir.empty()) {
        const HudFiles mod = hudFiles(modDir);
        const auto it = mod.files.find(hudmods::spriteId(0x27));
        return it != mod.files.end() && png(it->second, out);
    }
    Picture shade, letters;   // the logo's two layers (attract.cpp: both at the same place)
    if (!art.arcade || !art.arcade(0x27, shade) || !art.arcade(0x26, letters)) return art.pc && art.pc(0xD4, out);
    out = canvas(std::max(shade.w, letters.w) * 2, std::max(shade.h, letters.h) * 2);
    lay(out, shade, 0, 0, float(shade.w) * 2, float(shade.h) * 2);
    lay(out, letters, 0, 0, float(letters.w) * 2, float(letters.h) * 2);
    return true;
}

// white letters with a dark edge on a dark strip, as a cut-scene shows them
bool subtitle(const std::string& font, const Hotd1Art& art, Picture& out)
{
    if (font.empty()) return art.subtitled && art.subtitled(true, out);   // the game itself (false: not made yet)
    render::TtfFont f;
    std::string err;
    if (!f.load(font, err)) return false;
    const render::TtfText t(std::vector<const render::TtfFont*>{&f});
    // over the same scene where the game puts it (hud.cpp drawSubtitles: 85 % down, 40 of 960 high); the scene not made yet: a strip
    constexpr int kTwice = 2;   // (the letters sharper than the picture)
    Picture scene;
    const bool have = art.subtitled && art.subtitled(false, scene) && scene.w > 0;
    const float em = have ? 40.0f / 960.0f * float(kPreviewRenderH) * kTwice : 60.0f;
    const int w = have ? scene.w * kTwice : int(t.width(kSample, em)) + 90, h = have ? scene.h * kTwice : 140;
    const float left = have ? (float(kPreviewRenderW) / 2 - float(kPreviewSubsX)) * kTwice - t.width(kSample, em) / 2 : 45.0f;
    const float base = have ? (0.85f * float(kPreviewRenderH) - float(kPreviewSubsY)) * kTwice + em * 0.175f : 90.0f;
    std::vector<float> cov(size_t(w) * size_t(h), 0.0f);
    t.draw(kSample, em, left, base, [&](int x, int y, float a) {
        if (x >= 0 && y >= 0 && x < w && y < h) cov[size_t(y) * size_t(w) + size_t(x)] = std::min(1.0f, cov[size_t(y) * size_t(w) + size_t(x)] + a);
    });
    out = canvas(w, h, 24, 255);
    if (have) lay(out, scene, 0, 0, float(w), float(h));
    for (int y = 3; y < h - 3; ++y)
        for (int x = 3; x < w - 3; ++x) {
            float edge = 0;
            for (int j = -3; j <= 3; ++j)
                for (int i = -3; i <= 3; ++i) edge = std::max(edge, cov[size_t(y + j) * size_t(w) + size_t(x + i)]);
            const float a = cov[size_t(y) * size_t(w) + size_t(x)];
            uint8_t* d = &out.rgba[(size_t(y) * size_t(w) + size_t(x)) * 4];
            for (int q = 0; q < 3; ++q) d[q] = uint8_t(float(d[q]) * (1 - edge) * (1 - a) + 255.0f * a);
        }
    return true;
}

// every crosshair of the mod in a row (two rows past three), player 1's color
bool sights(const std::string& modDir, const Hotd1Art& art, Picture& out)
{
    if (modDir.empty()) return art.sight && art.sight(out);
    const std::vector<CustomSight> sets = findCustomSights({(fs::path(modDir) / "crosshairs").string()});
    std::vector<Picture> pics;
    for (const CustomSight& s : sets) {
        SightArt a;
        std::string err;
        if (!sightPixelArt(kSightCustom, 2, 1, &s, 1080, 0, a, &err) || a.w <= 0) continue;
        pics.push_back({a.w, a.h, std::move(a.rgba)});
    }
    if (pics.empty()) return false;
    constexpr int kCell = 220, kIn = 170;
    const int cols = pics.size() > 3 ? int(pics.size() + 1) / 2 : int(pics.size()), rows = (int(pics.size()) + cols - 1) / cols;
    out = canvas(cols * kCell, rows * kCell);
    int largest = 1;
    for (const Picture& p : pics) largest = std::max({largest, p.w, p.h});
    for (size_t i = 0; i < pics.size(); ++i) {
        const Picture& p = pics[i];
        const int r = int(i) / cols, inRow = r == rows - 1 ? int(pics.size()) - r * cols : cols;
        const float k = float(kIn) / float(std::max({p.w, p.h, largest / 2})), w = float(p.w) * k, h = float(p.h) * k;
        const float x0 = float((cols - inRow) * kCell) / 2 + float((int(i) % cols) * kCell);
        lay(out, p, x0 + (kCell - w) / 2, float(r * kCell) + (kCell - h) / 2, w, h);
    }
    return true;
}

} // namespace

Kind kindOf(const ModPack& m)
{
    std::error_code ec;
    if (!m.subtitleFont.empty()) return kSubtitle;
    if (fs::is_regular_file(fs::path(m.dir) / "cards" / "cards.ini", ec)) return kCard;
    if (fs::is_directory(fs::path(m.dir) / "crosshairs", ec)) return kSights;
    if (!fs::is_directory(fs::path(m.dir) / "hud", ec)) return kNone;
    const HudFiles f = hudFiles(m.dir);
    if (f.files.count(hudmods::spriteId(0x10)) || f.files.count(hudmods::spriteId(0xB7))) return kHud;
    if (f.files.count(hudmods::spriteId(0x27))) return kTitle;
    if (f.files.count(hudmods::spriteId(0x106))) return kGameOver;
    return kNone;
}

std::string name(Kind k, const std::string& modDir) { return k == kNone ? std::string() : "scene:" + std::to_string(int(k)) + ":" + modDir; }

bool compose(const std::string& name, const Hotd1Art& art, Picture& out)
{
    if (name.rfind("scene:", 0) != 0) return false;
    const size_t at = name.find(':', 6);
    if (at == std::string::npos) return false;
    const Kind k = Kind(std::atoi(name.c_str() + 6));
    const std::string dir = name.substr(at + 1);
    out = {};
    switch (k) {
    case kHud: return hudCorner(dir, art, out);
    case kGameOver: {
        if (dir.empty()) return art.arcade && art.arcade(0x106, out);
        const HudFiles f = hudFiles(dir);
        const auto it = f.files.find(hudmods::spriteId(0x106));
        return it != f.files.end() && png(it->second, out);
    }
    case kTitle: return title(dir, art, out);
    case kCard: return card(dir, art, out);
    case kSubtitle: return subtitle(dir, art, out);   // (the font's file in place of a folder)
    case kSights: return sights(dir, art, out);
    default: return false;
    }
}

} // namespace hotd::game::packscene
