// Custom HUDs: ids, hud.ini and the registry of the active mods' hud\ folders (game/hud_mods.h).
#include "game/hud_mods.h"

#include "assets/mod_log.h"
#include "assets/mods.h"
#include "util/png_read.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <tuple>

namespace hotd::game::hudmods {

namespace fs = std::filesystem;

namespace {

std::string lower(std::string s)
{
    for (char& c : s)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string trim(const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

// "s00e" -> 0xE: letter then 1-8 digits of the base
bool parseTagged(const std::string& id, char tag, int base, uint32_t& out)
{
    if (id.size() < 2 || id.size() > 9 || id[0] != tag)
        return false;
    uint32_t v = 0;
    for (size_t i = 1; i < id.size(); ++i) {
        const char c = id[i];
        int d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (base == 16 && c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else return false;
        if (d >= base) return false;
        v = v * uint32_t(base) + uint32_t(d);
        if (v > 0xFFFFFFu) return false;
    }
    out = v;
    return true;
}

bool parseFloat(const std::string& v, float& out)
{
    if (v.empty())
        return false;
    char* end = nullptr;
    const double d = std::strtod(v.c_str(), &end);
    if (end == v.c_str() || *end != 0 || !std::isfinite(d) || std::fabs(d) > 100000.0)
        return false;
    out = float(d);
    return true;
}

bool parseBool(const std::string& v, bool& out)
{
    const std::string l = lower(v);
    if (l == "yes" || l == "true" || l == "on" || l == "1") { out = true; return true; }
    if (l == "no" || l == "false" || l == "off" || l == "0") { out = false; return true; }
    return false;
}

bool parseColor(const std::string& v, float rgb[3])
{
    std::string s = v;
    if (!s.empty() && s[0] == '#') s.erase(0, 1);
    if (s.size() != 6)
        return false;
    for (char c : s)
        if (!std::isxdigit(static_cast<unsigned char>(c)))
            return false;
    const uint32_t n = uint32_t(std::strtoul(s.c_str(), nullptr, 16));
    rgb[0] = float((n >> 16) & 255) / 255.0f;
    rgb[1] = float((n >> 8) & 255) / 255.0f;
    rgb[2] = float(n & 255) / 255.0f;
    return true;
}

// one mod's contribution
struct ModHud {
    std::map<std::string, std::shared_ptr<const Image>> image[2];   // by model source
    std::map<std::string, Style> style;
};

void readFolder(const fs::path& dir, std::map<std::string, std::shared_ptr<const Image>>& into, const std::string& mod,
                std::vector<std::string>& problems)
{
    std::error_code ec;
    if (!fs::is_directory(dir, ec))
        return;
    std::vector<fs::path> files;
    for (const auto& e : fs::directory_iterator(dir, ec))
        if (e.is_regular_file(ec))
            files.push_back(e.path());
    std::sort(files.begin(), files.end());   // (a stable choice when two files carry one id: the last name wins)
    for (const fs::path& f : files) {
        if (lower(f.extension().string()) != ".png")
            continue;
        std::string stem = f.stem().string();
        const bool isMask = stem.size() > 5 && lower(stem.substr(stem.size() - 5)) == ".mask";   // <label>_<id>.mask.png: white = player-coloured
        if (isMask) stem.resize(stem.size() - 5);
        std::string id = idOfStem(stem);
        if (id.empty()) {
            problems.push_back(mod + ": hud\\" + f.filename().string() + ": no HUD id at the end of the name (s<hex>, p<hex> or w<n>), skipped");
            continue;
        }
        modlog::AssetScope scope(f.string());   // (a crash while it loads names this mod's file)
        auto img = std::make_shared<Image>();
        std::string err;
        if (!readPngRgba(f.string(), img->w, img->h, img->rgba, err)) {
            problems.push_back(mod + ": hud\\" + f.filename().string() + ": " + err + ", skipped");
            continue;
        }
        into[isMask ? id + ".mask" : id] = std::move(img);
    }
}

} // namespace

std::string spriteId(uint32_t s)
{
    char b[16];
    std::snprintf(b, sizeof b, "s%03x", unsigned(s));
    return b;
}

std::string pcSpriteId(int s)
{
    char b[16];
    std::snprintf(b, sizeof b, "p%03x", unsigned(s));
    return b;
}

std::string weaponId(int w) { return "w" + std::to_string(w); }
std::string barId(int p) { return "bar" + std::to_string(p); }
bool parseBarId(const std::string& id, int& p)
{
    if (id.size() != 4 || id.rfind("bar", 0) != 0 || id[3] < '0' || id[3] > '3') return false;
    p = id[3] - '0';
    return true;
}
float barRecent(float recent, float life, int frames)
{
    return recent <= life || frames < 0 ? life : std::max(life, recent - 0.001f * float(frames));
}

bool parseSpriteId(const std::string& id, uint32_t& s) { return parseTagged(id, 's', 16, s); }
bool parsePcSpriteId(const std::string& id, int& s)
{
    uint32_t v;
    if (!parseTagged(id, 'p', 16, v)) return false;
    s = int(v);
    return true;
}
bool parseWeaponId(const std::string& id, int& w)
{
    uint32_t v;
    if (!parseTagged(id, 'w', 10, v)) return false;
    w = int(v);
    return true;
}

std::string idOfStem(const std::string& stem)
{
    const std::string l = lower(stem);
    const size_t us = l.rfind('_');
    const std::string tok = us == std::string::npos ? l : l.substr(us + 1);
    uint32_t v;
    int i;
    if (parseSpriteId(tok, v) || parsePcSpriteId(tok, i) || parseWeaponId(tok, i) || parseBarId(tok, i))
        return tok;
    return "";
}

IniResult parseIni(const std::string& text)
{
    IniResult r;
    std::istringstream in(text);
    std::string line, id;
    bool inSection = false, known = false;
    int n = 0;
    auto problem = [&](const std::string& what) { r.problems.push_back("hud.ini line " + std::to_string(n) + ": " + what); };
    while (std::getline(in, line)) {
        ++n;
        for (const char* c : {" ;", "\t;"})
            if (const size_t sc = line.find(c); sc != std::string::npos) line.resize(sc);
        line = trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#')
            continue;
        if (line[0] == '[') {
            const size_t close = line.find(']');
            const std::string name = lower(trim(line.substr(1, close == std::string::npos ? std::string::npos : close - 1)));
            inSection = true;
            id = idOfStem(name);
            known = !id.empty() && id == name;   // the section is the bare id
            if (!known)
                problem("[" + name + "]: not a HUD id (s<hex>, p<hex> or w<n>), section skipped");
            else
                r.styles.try_emplace(id);
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos) {
            problem("\"" + line + "\": not key = value, skipped");
            continue;
        }
        const std::string k = lower(trim(line.substr(0, eq))), v = trim(line.substr(eq + 1));
        if (!inSection) {
            problem(k + ": before any [id] section, skipped");
            continue;
        }
        if (!known)
            continue;   // (its section was already reported)
        Style& s = r.styles[id];
        float f;
        bool b;
        if (k == "x" || k == "dx") {
            if (parseFloat(v, f)) s.dx = f; else problem(k + " = " + v + ": not a number, skipped");
        } else if (k == "y" || k == "dy") {
            if (parseFloat(v, f)) s.dy = f; else problem(k + " = " + v + ": not a number, skipped");
        } else if (k == "scale") {
            if (parseFloat(v, f) && f > 0.0f && f <= 50.0f) s.scale = f; else problem("scale = " + v + ": not a number from 0 to 50, skipped");
        } else if (k == "spacing") {   // srclook
            if (parseFloat(v, f) && f >= 0.0f && f <= 496.0f) s.spacing = f; else problem("spacing = " + v + ": not a number from 0 to 496, skipped");
        } else if (k == "outline") {   // launchqa (#L3)
            if (parseFloat(v, f) && f >= 0.0f && f <= 16.0f) s.outline = int(f + 0.5f); else problem("outline = " + v + ": not a number from 0 to 16, skipped");
        } else if (k == "size" || k == "inset") {   // h2play (bar0): two / four numbers
            const int want = k == "size" ? 2 : 4;
            float* const to = k == "size" ? s.size : s.inset;
            std::stringstream ss(v);
            float a[4] = {};
            int got = 0;
            for (std::string it; got < 4 && std::getline(ss, it, ',');)
                if (parseFloat(trim(it), a[got]) && a[got] >= 0.0f && a[got] <= 4096.0f) ++got; else break;
            if (got == want) std::copy(a, a + want, to); else problem(k + " = " + v + ": not " + std::to_string(want) + " numbers, skipped");
        } else if (k == "hide") {
            if (parseBool(v, b)) s.hide = b; else problem("hide = " + v + ": yes or no, skipped");
        } else if (k == "tint" || k == "color" || k == "colour") {
            if (lower(v) == "none" || lower(v) == "off") s.tint = false;
            else if (parseColor(v, s.rgb)) s.tint = true;
            else problem(k + " = " + v + ": not #RRGGBB, skipped");
        } else if (k == "recolor" || k == "recolour") {
            const std::string a = lower(v);
            if (a == "player") s.recolor = 1;
            else if (a == "none" || a == "off") s.recolor = 2;
            else if (a == "auto") s.recolor = 0;
            else if (a == "blood") s.recolor = 3;   // h2hud
            else problem(k + " = " + v + ": player, blood, none or auto, skipped");
        } else if (k == "anchor") {
            const std::string a = lower(v);
            if (a == "center" || a == "centre" || a == "middle") s.anchor = 3;
            else if (a == "left") s.anchor = 1;
            else if (a == "right") s.anchor = 2;
            else if (a == "none" || a == "game" || a == "auto") s.anchor = 0;
            else problem("anchor = " + v + ": center, left or right, skipped");
        } else {
            problem(id + ": unknown key \"" + k + "\", skipped");
        }
    }
    return r;
}

void Registry::load(const std::vector<Source>& mods)
{
    arcade_.clear();
    pc_.clear();
    problems_.clear();
    ++version_;
    for (const Source& m : mods) {
        const fs::path hud = fs::path(m.dir) / "hud";
        std::error_code ec;
        if (!fs::is_directory(hud, ec))
            continue;
        ModHud mh;
        std::map<std::string, std::shared_ptr<const Image>> plain;
        readFolder(hud, plain, m.name, problems_);
        for (const char* v : {"default", "optional"}) {   // (packblood: hud\blood-default\, hud\blood-optional\: the marks of a Player Blood choice)
            std::map<std::string, std::shared_ptr<const Image>> own;
            readFolder(hud / (std::string("blood-") + v), own, m.name, problems_);
            for (auto& [id, img] : own) plain[id + "." + v] = std::move(img);
        }
        for (int model = 0; model < 2; ++model) {
            mh.image[model] = plain;
            readFolder(hud / (model == kArcade ? "arcade" : "pc"), mh.image[model], m.name, problems_);   // (before the plain ones)
        }
        if (std::ifstream f(hud / "hud.ini"); f) {
            std::stringstream ss;
            ss << f.rdbuf();
            IniResult ir = parseIni(ss.str());
            mh.style = std::move(ir.styles);
            for (const std::string& p : ir.problems)
                problems_.push_back(m.name + ": " + p);
        }
        for (int model = 0; model < 2; ++model) {
            if (!(m.targets & (model == kPc ? 1 : 2)))
                continue;   // (mod.ini models = pc / arcade)
            std::map<std::string, Element>& into = model == kArcade ? arcade_ : pc_;
            std::set<std::string> ids;
            for (const auto& [id, img] : mh.image[model]) if (id.find('.') == std::string::npos) ids.insert(id);
            for (const auto& [id, st] : mh.style) ids.insert(id);
            for (const std::string& id : ids) {
                Element& e = into[id];
                if (!e.image) {
                    if (auto it = mh.image[model].find(id); it != mh.image[model].end()) {
                        e.image = it->second;
                        for (int k = 0; k < 2; ++k)   // (the same mod's: a picture and its variants go together)
                            if (auto v = mh.image[model].find(id + (k ? ".optional" : ".default")); v != mh.image[model].end()) e.blood[k] = v->second;
                        if (e.mod.empty()) e.mod = m.name;
                    }
                }
                if (!e.mask)
                    if (auto it = mh.image[model].find(id + ".mask"); it != mh.image[model].end()) e.mask = it->second;
                if (!e.style.any()) {
                    if (auto it = mh.style.find(id); it != mh.style.end() && it->second.any()) {
                        e.style = it->second;
                        if (e.mod.empty()) e.mod = m.name;
                    }
                }
            }
        }
    }
    // launchqa (#L3): the outlined pictures, made once here (the drawing side only sees the finished picture)
    for (auto* mp : {&arcade_, &pc_})
        for (auto& [id, e] : *mp)
            if (e.image && e.style.outline > 0)
                e.image = std::make_shared<const Image>(outlined(*e.image, e.style.outline));
    // an element with neither a picture nor a style does nothing: dropped
    for (auto* mp : {&arcade_, &pc_})
        for (auto it = mp->begin(); it != mp->end();)
            it = !it->second.image && !it->second.style.any() ? mp->erase(it) : std::next(it);
}

void bloodPaint(uint8_t* rgba, size_t pixels, uint32_t rgb)
{
    // the picture's typical red share (the median of the shares) and its largest
    uint32_t count[256] = {}, total = 0;
    int most = 0;
    for (size_t i = 0; i < pixels; ++i) {
        const uint8_t* p = rgba + i * 4;
        const int share = p[0] - std::max(p[1], p[2]);
        if (p[3] && share > 0) ++count[share], ++total, most = std::max(most, share);
    }
    if (!total) return;
    int typical = 1;
    for (uint32_t sum = 0; typical < 255; ++typical)
        if ((sum += count[typical]) * 2 >= total) break;
    const float c[3] = {float(rgb >> 16 & 255), float(rgb >> 8 & 255), float(rgb & 255)};
    for (size_t i = 0; i < pixels; ++i) {
        uint8_t* p = rgba + i * 4;
        const int under = std::max(p[1], p[2]), share = p[0] - under;
        if (share <= 0) continue;
        const float k = float(share) / float(typical);
        const float base[3] = {float(under), float(p[1]), float(p[2])};
        float want[3];
        for (int ch = 0; ch < 3; ++ch) want[ch] = base[ch] + c[ch] * k;
        // past full: the rest goes toward white (the lights keep their differences, nothing flat)
        const float over = std::clamp((std::max({want[0], want[1], want[2]}) - 255.0f) / 255.0f, 0.0f, 1.0f);
        for (int ch = 0; ch < 3; ++ch) {
            const float v = std::min(want[ch], 255.0f);
            p[ch] = uint8_t(std::clamp(v + (255.0f - v) * over + 0.5f, 0.0f, 255.0f));
        }
    }
}

Image outlined(const Image& in, int px)
{
    Image out = in;
    if (px <= 0 || in.w <= 0 || in.h <= 0 || in.rgba.size() < size_t(in.w) * size_t(in.h) * 4)
        return out;
    const int r2 = px * px;
    for (int y = 0; y < in.h; ++y)
        for (int x = 0; x < in.w; ++x) {
            uint8_t* d = &out.rgba[(size_t(y) * size_t(in.w) + size_t(x)) * 4];
            if (d[3] == 255)
                continue;
            int a = 0;   // the most opaque ink within px
            for (int j = std::max(0, y - px); j <= std::min(in.h - 1, y + px) && a < 255; ++j)
                for (int i = std::max(0, x - px); i <= std::min(in.w - 1, x + px); ++i)
                    if ((i - x) * (i - x) + (j - y) * (j - y) <= r2)
                        a = std::max<int>(a, in.rgba[(size_t(j) * size_t(in.w) + size_t(i)) * 4 + 3]);
            if (a <= d[3])
                continue;
            // the pixel over black of alpha a: its colour weighted by its own share of the new alpha
            const float sa = d[3] / 255.0f, ba = a / 255.0f, oa = sa + ba * (1.0f - sa);
            for (int c = 0; c < 3; ++c)
                d[c] = uint8_t(std::lround(d[c] * sa / oa));
            d[3] = uint8_t(std::lround(oa * 255.0f));
        }
    return out;
}

const Element* Registry::find(int model, const std::string& id) const
{
    const auto& m = model == kPc ? pc_ : arcade_;
    const auto it = m.find(id);
    return it == m.end() ? nullptr : &it->second;
}

Registry& registry()
{
    static Registry r;
    return r;
}

void sync()
{
    static uint64_t seen = ~0ull;
    const uint64_t gen = texturePacks().generation();
    if (gen == seen)
        return;
    seen = gen;
    std::vector<Registry::Source> src;
    for (const ModPack& p : texturePacks().active())
        src.push_back({p.id, p.dir, p.targets});
    registry().load(src);
    // (the mods log: a problem is a "mods: <mod id>: ..." line, kept for mods.log and the Mods page; a bad picture falls back to the original)
    for (const std::string& p : registry().problems())
        modlog::warnStr("mods: " + p);
    if (registry().any())
        std::fprintf(stderr, "hudmods: %zu HUD pictures / styles from the active mods\n", registry().elementCount());
}

} // namespace hotd::game::hudmods

namespace hotd::game::hudmods {

std::vector<uint8_t> resample(const Image& in, int w, int h)
{
    std::vector<uint8_t> out;
    if (w <= 0 || h <= 0 || in.w <= 0 || in.h <= 0 || in.rgba.size() < size_t(in.w) * size_t(in.h) * 4)
        return out;
    out.assign(size_t(w) * size_t(h) * 4, 0);
    if (in.w == w && in.h == h) {
        std::copy_n(in.rgba.begin(), out.size(), out.begin());
        return out;
    }
    // each output pixel the average (alpha weighted) of the source pixels it covers: smooth for a big picture drawn
    // small, the nearest pixel for a small one drawn big (the box is under one source pixel)
    for (int y = 0; y < h; ++y) {
        const int y0 = int(int64_t(y) * in.h / h), y1 = std::max(y0 + 1, int(int64_t(y + 1) * in.h / h));
        for (int x = 0; x < w; ++x) {
            const int x0 = int(int64_t(x) * in.w / w), x1 = std::max(x0 + 1, int(int64_t(x + 1) * in.w / w));
            uint64_t sum[3] = {0, 0, 0}, a = 0;
            int n = 0;
            for (int sy = y0; sy < std::min(y1, in.h); ++sy)
                for (int sx = x0; sx < std::min(x1, in.w); ++sx, ++n) {
                    const uint8_t* s = &in.rgba[(size_t(sy) * size_t(in.w) + size_t(sx)) * 4];
                    for (int k = 0; k < 3; ++k) sum[k] += uint64_t(s[k]) * s[3];
                    a += s[3];
                }
            uint8_t* d = &out[(size_t(y) * size_t(w) + size_t(x)) * 4];
            if (n == 0 || a == 0)
                continue;
            for (int k = 0; k < 3; ++k) d[k] = uint8_t(sum[k] / a);
            d[3] = uint8_t(a / uint64_t(n));
        }
    }
    return out;
}

std::vector<float> spacingShifts(const std::vector<SpacedCopy>& copies)
{
    std::vector<float> dx(copies.size(), 0.0f);
    std::map<std::tuple<float, bool, float>, std::vector<size_t>> rows;   // (spacing, 2P side, y) -> copies
    for (size_t i = 0; i < copies.size(); ++i)
        if (copies[i].spacing > 0)
            rows[{copies[i].spacing, copies[i].x >= 248.0f, copies[i].y}].push_back(i);
    for (auto& [key, v] : rows) {
        const bool right = std::get<1>(key);
        const auto edge = [&](size_t i) { return copies[i].x + (right ? 0.0f : copies[i].w); };
        std::sort(v.begin(), v.end(), [&](size_t a, size_t b) { return right ? edge(a) > edge(b) : edge(a) < edge(b); });
        for (size_t r = 1; r < v.size(); ++r)
            dx[v[r]] = edge(v[0]) + (right ? -1.0f : 1.0f) * std::get<0>(key) * float(r) - edge(v[r]);
    }
    return dx;
}

void bloodRecolor(uint8_t* rgba, size_t pixels, const float rgb[3])
{
    for (size_t i = 0; i < pixels; ++i) {
        uint8_t* d = rgba + i * 4;
        const int m = std::max(d[1], d[2]), share = d[0] - m;
        if (!d[3] || share <= 0)
            continue;
        for (int k = 0; k < 3; ++k)
            d[k] = uint8_t(std::clamp(float(k == 0 ? m : d[k]) + float(share) * rgb[k] + 0.5f, 0.0f, 255.0f));
    }
}

void tintRgba(std::vector<uint8_t>& rgba, const Style& s)
{
    if (!s.tint)
        return;
    for (size_t i = 0; i + 3 < rgba.size(); i += 4)
        for (int k = 0; k < 3; ++k)
            rgba[i + size_t(k)] = uint8_t(std::min(255.0f, float(rgba[i + size_t(k)]) * s.rgb[k] + 0.5f));
}

} // namespace hotd::game::hudmods
