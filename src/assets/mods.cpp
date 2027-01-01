#include "assets/mods.h"
#include "port/hurt_set.h"
#include "assets/shared_pictures.h"

#include "assets/model_import.h"
#include "assets/rig.h"
#include "assets/mod_log.h"
#include "util/png.h"
#include "util/png_read.h"
#include "util/parallel_for.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cctype>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <map>
#include <mutex>
#include <fstream>
#include <sstream>
#include <set>
#include <tuple>
#include <unordered_map>

namespace hotd {

std::string frameFile(const std::string& pattern, int frame)
{
    // one printf number in the file's name (not its folders): %d or %0<width>d (worms_%02d.glb -> worms_07.glb)
    const size_t slash = pattern.find_last_of("/\\");
    const size_t at = pattern.find('%', slash == std::string::npos ? 0 : slash + 1);
    if (at == std::string::npos || pattern.find('%', at + 1) != std::string::npos) return {};
    size_t e = at + 1;
    while (e < pattern.size() && pattern[e] >= '0' && pattern[e] <= '9') ++e;
    if (e >= pattern.size() || pattern[e] != 'd' || e - at > 3) return {};
    const int width = e > at + 1 ? std::atoi(pattern.substr(at + 1, e - at - 1).c_str()) : 0;
    std::string num = std::to_string(frame);
    if (int(num.size()) < width) num.insert(0, size_t(width) - num.size(), pattern[at + 1] == '0' ? '0' : ' ');
    return pattern.substr(0, at) + num + pattern.substr(e + 1);
}

namespace {

namespace fs = std::filesystem;

std::string lower(std::string s)
{
    for (char& c : s) c = char(std::tolower(uint8_t(c)));
    return s;
}

std::string trim(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

// a texture ID token: p<digits> (PC page), 16 hex digits (arcade), or 16 hex digits + "-c<palette entry 0-1023>"
// (arcade, the polygons in that colour only)
bool validId(const std::string& t)
{
    auto digits = [](const std::string& s) {
        return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) { return std::isdigit(uint8_t(c)); });
    };
    if (t.size() >= 2 && t[0] == 'p' && digits(t.substr(1)))
        return true;
    if (t.size() < 16 || !std::all_of(t.begin(), t.begin() + 16, [](char c) { return std::isxdigit(uint8_t(c)); }))
        return false;
    return t.size() == 16 || (t.size() > 18 && t.compare(16, 2, "-c") == 0 && digits(t.substr(18)) && std::atoi(t.c_str() + 18) < 1024);
}
// the ID with a palette entry, as written: <16 hex>-c<entry> (no leading zeros)
std::string paletteId(const std::string& id, uint16_t pal) { return id + "-c" + std::to_string(pal); }
// a pack's "-c0042" also matches entry 42
std::string normaliseId(const std::string& t)
{
    const size_t c = t.find("-c");
    return c == std::string::npos ? t : t.substr(0, c + 2) + std::to_string(std::atoi(t.c_str() + c + 2));
}

} // namespace

// bloodmask: <id>-c1023.blood (arcade, the blood colour entry only) or p<page>.blood (PC); stem is lower case, no ".png"
BloodShapeKind bloodShapeKind(const std::string& stem, std::string& id)
{
    static const std::string kSuffix = ".blood";
    id.clear();
    if (stem.size() <= kSuffix.size() || stem.compare(stem.size() - kSuffix.size(), kSuffix.size(), kSuffix) != 0) return BloodShapeKind::None;
    const std::string base = stem.substr(0, stem.size() - kSuffix.size());
    const size_t us = base.find_last_of('_');
    const std::string t = us == std::string::npos ? base : base.substr(us + 1);
    if (!validId(t)) return BloodShapeKind::Bad;
    const std::string n = normaliseId(t);
    if (n[0] == 'p') {
        id = n;
        return BloodShapeKind::PcMask;
    }
    if (n.size() > 18 && n.compare(16, 2, "-c") == 0 && n.substr(18) == "1023") {
        id = n;
        return BloodShapeKind::Arcade;
    }
    return BloodShapeKind::Bad;
}

namespace {

bool glob(const char* p, const char* s)
{
    for (; *p; ++p, ++s) {
        if (*p == '*') {
            for (const char* t = s;; ++t) {
                if (glob(p + 1, t)) return true;
                if (!*t) return false;
            }
        }
        if (!*s || (*p != '?' && std::tolower(uint8_t(*p)) != std::tolower(uint8_t(*s)))) return false;
    }
    return !*s;
}

std::string sanitise(const std::string& name)
{
    std::string n = name;
    if (n.rfind("PN_", 0) == 0 || n.rfind("pn_", 0) == 0) n = n.substr(3);
    std::string o;
    for (char c : n) {
        if (o.size() >= 24) break;
        o += std::isalnum(uint8_t(c)) || c == '_' || c == '-' ? char(std::tolower(uint8_t(c))) : '-';
    }
    while (!o.empty() && (o.back() == '_' || o.back() == '-')) o.pop_back();
    return o.empty() ? "tex" : o;
}

uint32_t arcadeKeyOf(const Vertex& v)
{
    auto code = [](int s) {
        int c = 0;
        while ((32 << c) < s && c < 7) ++c;
        return c;
    };
    return uint32_t((v.layer & 1) << 17 | ((v.rect[0] >> 5) & 63) << 11 | ((v.rect[1] >> 5) & 31) << 6 | code(v.rect[2]) << 3 |
                    code(v.rect[3]));
}

} // namespace

std::string arcadeHash(const TextureSet& ts, int sheet, int x, int y, int w, int h)
{
    uint64_t f = 1469598103934665603ull;
    auto add = [&](uint8_t b) { f = (f ^ b) * 1099511628211ull; };
    add(uint8_t(w)), add(uint8_t(w >> 8)), add(uint8_t(h)), add(uint8_t(h >> 8));
    const std::vector<uint8_t>& s = ts.layers[size_t(sheet)];
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            const int xx = x + i, yy = y + j;
            add(xx < ts.width && yy < ts.height ? s[size_t(yy) * size_t(ts.width) + size_t(xx)] : 0);
        }
    char b[20];
    std::snprintf(b, sizeof b, "%016llx", (unsigned long long)f);
    return b;
}

namespace {


// custom models: a Wavefront OBJ (v / vt / f, polygons fanned to triangles, negative indices; usemtl + mtllib: newmtl,
// Kd, map_Kd). Positions are the original model's own space (hotd --export-models writes it)
using ObjMaterial = ImportMaterial;   // modelpacks: the shared mesh form (assets/model_import.h)
using ObjModel = ImportModel;

// relprep (compliance): a file a mod's OBJ / MTL names stays inside the mod's folder: a relative path without "..",
// no drive or root (a mod never reads other files of the PC); "" = refused
fs::path insideDir(const fs::path& dir, const std::string& name)
{
    const fs::path n(importName(name));
    if (name.empty() || n.has_root_name() || n.has_root_directory())
        return fs::path();
    for (const fs::path& part : n)
        if (part == "..")
            return fs::path();
    return dir / n;
}

bool readObj(const std::string& path, ObjModel& out, std::string& err)
{
    std::ifstream f(path);
    if (!f) { err = path + ": cannot open"; return false; }
    {   // modelpacks: a broken / hostile file fails cleanly (model_import.h limits)
        std::error_code ec;
        if (fs::file_size(path, ec) > kImportMaxFileBytes) { err = path + ": too large (64 MB at most)"; return false; }
    }
    const fs::path dir = fs::path(path).parent_path();
    std::vector<std::array<float, 3>> v;
    std::vector<std::array<float, 2>> vt;
    std::map<std::string, int> matIndex;
    int cur = -1;
    auto loadMtl = [&](const std::string& name) {
        const fs::path mp = insideDir(dir, name);
        if (mp.empty()) return;   // (outside the mod's folder: ignored)
        std::ifstream m(mp);
        std::string line;
        int at = -1;
        while (std::getline(m, line)) {
            std::istringstream s(line);
            std::string k;
            s >> k;
            if (k == "newmtl") {
                std::string n;
                std::getline(s >> std::ws, n);
                n = trim(n);
                auto [it, fresh] = matIndex.emplace(n, int(out.mats.size()));
                if (fresh) { out.mats.push_back({}); out.mats.back().name = n; }
                at = it->second;
            } else if (k == "Kd" && at >= 0) {
                s >> out.mats[size_t(at)].kd[0] >> out.mats[size_t(at)].kd[1] >> out.mats[size_t(at)].kd[2];
            } else if (k == "map_Kd" && at >= 0) {
                std::string rest;
                std::getline(s >> std::ws, rest);
                rest = trim(rest);
                const size_t sp = rest.find_last_of(' ');   // options (-s ...) before the file name: the last word
                out.mats[size_t(at)].picture = insideDir(dir, sp == std::string::npos ? rest : rest.substr(sp + 1)).string();
            }
        }
    };
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream s(line);
        std::string k;
        s >> k;
        if (k == "v") {
            std::array<float, 3> p{};
            s >> p[0] >> p[1] >> p[2];
            if (!s || !std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2])) { err = path + ": bad vertex: " + line; return false; }
            v.push_back(p);
        } else if (k == "vt") {
            std::array<float, 2> t{};
            s >> t[0] >> t[1];
            vt.push_back(t);
        } else if (k == "mtllib") {
            std::string n;
            std::getline(s >> std::ws, n);
            loadMtl(trim(n));
        } else if (k == "usemtl") {
            std::string n;
            std::getline(s >> std::ws, n);
            n = trim(n);
            auto [it, fresh] = matIndex.emplace(n, int(out.mats.size()));
            if (fresh) { out.mats.push_back({}); out.mats.back().name = n; }
            cur = it->second;
        } else if (k == "f") {
            std::vector<std::pair<int, int>> c;   // (v, vt) 0-based, vt -1 = none
            std::string w;
            while (s >> w) {
                int a = 0, b = 0;
                const size_t sl = w.find('/');
                a = std::atoi(w.c_str());
                if (sl != std::string::npos && sl + 1 < w.size() && w[sl + 1] != '/') b = std::atoi(w.c_str() + sl + 1);
                a = a < 0 ? int(v.size()) + a : a - 1;
                b = b < 0 ? int(vt.size()) + b : b - 1;
                if (a < 0 || a >= int(v.size())) { err = path + ": bad face index"; return false; }
                c.push_back({a, b >= 0 && b < int(vt.size()) ? b : -1});
            }
            for (size_t i = 1; i + 1 < c.size(); ++i) {
                ObjModel::Tri t{};
                const std::pair<int, int> q[3] = {c[0], c[i], c[i + 1]};
                for (int k2 = 0; k2 < 3; ++k2) {
                    for (int a = 0; a < 3; ++a) t.p[k2][a] = v[size_t(q[k2].first)][size_t(a)];
                    if (q[k2].second >= 0) { t.t[k2][0] = vt[size_t(q[k2].second)][0]; t.t[k2][1] = vt[size_t(q[k2].second)][1]; }
                }
                t.mat = cur;
                out.tris.push_back(t);
            }
            if (out.tris.size() > kImportMaxTriangles) { err = path + ": more than 1048576 triangles"; return false; }
        }
    }
    if (out.tris.empty()) { err = path + ": no faces"; return false; }
    return true;
}

namespace {
bool readModelFileNow(const std::string& path, ObjModel& out, std::string& err);
}

// modelpacks: a replacement mesh file by its extension (.obj, .gltf / .glb). menulag (2026-12-22): read once per process
// (every view's mods build read every model file again: the HOTD2 pack's ~400 part models, ~0.5 s of the menu's frames a
// view); keyed by the file's path, size and time, a copy handed out (its pictures shared)
struct ModelFileCache {
    struct Entry { bool ok = false; std::string err; ObjModel m; };
    std::mutex mu;
    std::map<std::string, std::shared_ptr<const Entry>> map;
};
static ModelFileCache& modelFileCache()
{
    static ModelFileCache c;
    return c;
}
bool readModelFile(const std::string& path, ObjModel& out, std::string& err)
{
    using Entry = ModelFileCache::Entry;
    std::mutex& mu = modelFileCache().mu;
    std::map<std::string, std::shared_ptr<const Entry>>& cache = modelFileCache().map;
    std::error_code ec;
    const auto size = fs::file_size(path, ec);
    const auto t = ec ? fs::file_time_type{} : fs::last_write_time(path, ec);
    const std::string key = path + "|" + std::to_string(ec ? 0 : size) + "|" + std::to_string((long long)t.time_since_epoch().count());
    std::shared_ptr<const Entry> e;
    {
        std::lock_guard<std::mutex> lk(mu);
        if (auto it = cache.find(key); it != cache.end()) e = it->second;
    }
    if (!e) {
        auto fresh = std::make_shared<Entry>();
        fresh->ok = readModelFileNow(path, fresh->m, fresh->err);
        std::lock_guard<std::mutex> lk(mu);
        e = cache.emplace(key, std::move(fresh)).first->second;
    }
    if (!e->ok) {
        err = e->err;
        return false;
    }
    out = e->m;
    return true;
}

namespace {
bool readModelFileNow(const std::string& path, ObjModel& out, std::string& err)
{
    modlog::AssetScope scope(path);
    const std::string ext = lower(fs::path(path).extension().string());
    if (ext == ".obj") return readObj(path, out, err);
    if (ext == ".gltf" || ext == ".glb") return readGltf(path, out, err);
    err = path + ": not an .obj, .gltf or .glb file";
    return false;
}
} // namespace

// fxanim: the same material (a loop's frames share one picture key per look, not one per frame: kMaxVirtual)
bool sameMaterial(const ImportMaterial& a, const ImportMaterial& b)
{
    if (a.name != b.name || a.picture != b.picture || a.alphaMode != b.alphaMode || a.alphaCutoff != b.alphaCutoff ||
        a.additive != b.additive || a.bloodShape != b.bloodShape || a.bloodWound != b.bloodWound || a.bloodMark != b.bloodMark || a.kd[0] != b.kd[0] || a.kd[1] != b.kd[1] || a.kd[2] != b.kd[2] || !a.image != !b.image)
        return false;
    return !a.image || a.image == b.image ||
           (a.image->width == b.image->width && a.image->height == b.image->height && a.image->rgba == b.image->rgba);
}

// fxanim: a [model]'s loop: frame f = frames' file f (else file) plus overlay's (its file f, or the one file), N =
// frame_count (1 without a pattern). out: frame 0 with every frame's materials (merged: sameMaterial); more: frames
// 1 .. N - 1's triangles (their materials as out's)
bool readFrameModels(const ModPack::ModelRepl& job, ObjModel& out, std::vector<std::vector<ObjModel::Tri>>& more, std::string& err)
{
    const bool loopF = !job.frames.empty(), loopO = !frameFile(job.overlay, 0).empty();
    const int n = (loopF || loopO) && job.frameCount > 1 ? job.frameCount : 1;
    ObjModel fixedOverlay;
    if (!job.overlay.empty() && !loopO && !readModelFile(job.overlay, fixedOverlay, err)) return false;
    auto addTris = [&](const ObjModel& m, std::vector<ObjModel::Tri>& dst) {
        std::vector<int> map(m.mats.size());
        for (size_t i = 0; i < m.mats.size(); ++i) {
            size_t j = 0;
            while (j < out.mats.size() && !sameMaterial(out.mats[j], m.mats[i])) ++j;
            if (j == out.mats.size()) out.mats.push_back(m.mats[i]);
            map[i] = int(j);
        }
        for (ObjModel::Tri t : m.tris) {
            if (t.mat >= 0 && size_t(t.mat) < map.size()) t.mat = map[size_t(t.mat)];
            dst.push_back(t);
        }
    };
    more.clear();
    for (int f = 0; f < n; ++f) {
        std::vector<ObjModel::Tri> tris;
        ObjModel m;
        const std::string base = loopF ? frameFile(job.frames, f) : job.file;
        if (!base.empty()) {
            if (!readModelFile(base, m, err)) return false;
            addTris(m, tris);
        }
        if (loopO) {
            ObjModel o;
            if (!readModelFile(frameFile(job.overlay, f), o, err)) return false;
            addTris(o, tris);
        } else if (!job.overlay.empty()) {
            addTris(fixedOverlay, tris);
        }
        if (f == 0) out.tris = std::move(tris);
        else more.push_back(std::move(tris));
    }
    if (out.tris.empty()) { err = "frame 0: no faces"; return false; }
    return true;
}

// modelpacks: 1 or 3 numbers (commas or spaces between); false: not that
bool parseFloats(const std::string& v, float out[3], bool allowOne)
{
    std::string s = v;
    for (char& c : s) if (c == ',') c = ' ';
    std::istringstream in(s);
    float f[4];
    int n = 0;
    while (n < 4 && in >> f[n]) {
        if (!std::isfinite(f[n])) return false;
        ++n;
    }
    if (in.fail() && !in.eof()) return false;   // (a word that is not a number)
    if (n == 3) { out[0] = f[0], out[1] = f[1], out[2] = f[2]; return true; }
    if (n == 1 && allowOne) { out[0] = out[1] = out[2] = f[0]; return true; }
    return false;
}

// modelpacks: a hex object ID (0x optional); 0 = not one
uint32_t parseObjectId(const std::string& v)
{
    std::string s = lower(trim(v));
    if (s == "totd-typewriter") return kBackPropModelId;   // the Typing of the Dead 0 back prop (docs/modding.md)
    if (s == "hotd2-blood-pool") return 0xF2B100D0u;   // hotd2fx: the HOTD2 Effects mod's blood pool (game/hotd2fx.h kBloodPoolModel)
    if (s == "hotd2-pool-foam") return 0xF2B100D2u;   // h2body: the bubbles in that pool (game/hotd2fx.h kPoolFoamModel)
    if (s == "hotd2-magician-aura") return 0xF2B100D1u;   // h2play: the HOTD2 Magician's red aura (game/hotd2magician.h kMagicianAuraModel)
    if (s == "hotd2-boss-cover") return 0xF2B100E0u;   // the book before HOTD2's boss (game/hotd2magician.h kBossCoverModel ..)
    if (s == "hotd2-boss-page") return 0xF2B100E1u;
    if (s.rfind("hotd2-boss-leaf-", 0) == 0 && s.size() == 18 && s[16] >= '0' && s[16] <= '1' && s[17] >= '0' && s[17] <= '9') {
        const uint32_t pose = uint32_t(s[16] - '0') * 10 + uint32_t(s[17] - '0');
        return pose <= 16 ? 0xF2B10100u + pose : 0;
    }
    if (s.rfind("0x", 0) == 0) s = s.substr(2);
    char* end = nullptr;
    const unsigned long id = s.empty() || s.size() > 8 ? 0 : std::strtoul(s.c_str(), &end, 16);
    return end && !*end ? uint32_t(id) : 0;
}

// modelpacks: one key of a [model] section
bool parseModelLine(const ModPack& p, ModPack::ModelRepl& m, const std::string& k, const std::string& v)
{
    if (k == "id") return (m.id = parseObjectId(v)) != 0;
    if (k == "file") {
        if (lower(v).rfind("game:", 0) == 0) return (m.gameId = parseObjectId(v.substr(5))) != 0;
        m.file = importInsideDir(p.dir, v);
        if (m.file.empty()) {
            modlog::warn("mods: %s: file = %s: outside the mod's folder (refused)\n", p.id.c_str(), v.c_str());
            return true;   // (already said; the section is left out for having no file)
        }
        return true;
    }
    if (k == "frames" || k == "overlay") {   // fxanim: a loop of files (frameFile pattern) / a second model drawn with it
        std::string& f = k == "frames" ? m.frames : m.overlay;
        f = importInsideDir(p.dir, v);
        if (f.empty()) modlog::warn("mods: %s: %s = %s: outside the mod's folder (refused)\n", p.id.c_str(), k.c_str(), v.c_str());
        return true;
    }
    if (k == "afterimage") {   // bossopt: afterimage = hotd2 | hotd1 (HOTD1: the game's own look, the default)
        const std::string s = lower(v);
        if (s != "hotd2" && s != "hotd1") return false;
        m.afterimageHotd2 = s == "hotd2";
        return true;
    }
    if (k == "gun_flash") {   // gunflash: gun_flash = hotd2 | hotd1 (the default: as the game's own model)
        const std::string s = lower(v);
        if (s != "hotd2" && s != "hotd1") return false;
        m.gunFlashHotd2 = s == "hotd2";
        return true;
    }
    if (k == "blood_effect") {   // sprays: blood_effect = hotd2 | hotd1 (the default: as the game's own model)
        const std::string s = lower(v);
        if (s != "hotd2" && s != "hotd1") return false;
        m.bloodEffectHotd2 = s == "hotd2";
        return true;
    }
    if (k == "world_hits") {   // worldhits: world_hits = hotd2 | hotd1 (the default: as the game's own model)
        const std::string s = lower(v);
        if (s != "hotd2" && s != "hotd1") return false;
        m.worldHitsHotd2 = s == "hotd2";
        return true;
    }
    if (k == "name_entry") {   // around: name_entry = hotd2 | hotd1 (the default: the game's own layout)
        const std::string s = lower(v);
        if (s != "hotd2" && s != "hotd1") return false;
        m.nameEntryHotd2 = s == "hotd2";
        return true;
    }
    if (k == "flat") {   // bossopt: flat = hit | all
        const std::string s = lower(v);
        if (s != "hit" && s != "all") return false;
        m.flatHitOnly = s == "hit";
        return true;
    }
    if (k == "sides") {   // h2body: sides = front | both
        const std::string s = lower(v);
        if (s != "front" && s != "both") return false;
        m.frontOnly = s == "front";
        return true;
    }
    if (k == "frame_count") {
        const int n = std::atoi(v.c_str());
        if (n < 2 || n > kMaxModelFrames || v.find_first_not_of("0123456789 ") != std::string::npos) return false;
        m.frameCount = n;
        return true;
    }
    if (k == "scale") return parseFloats(v, m.scale, true);
    if (k == "offset") return parseFloats(v, m.offset, false);
    if (k == "rotation" || k == "rotate") return parseFloats(v, m.rotation, false);
    if (k == "lighting") return (m.lighting = std::max(parseModLighting(v), -1)) >= 0;   // modelfit
    if (k == "normals") return (m.normals = std::max(parseModNormals(v), -1)) >= 0;
    if (k == "scene_tint") return (m.sceneTint = parseSceneTint(v)) >= 0;   // srclook
    if (k == "source_light") return parseSourceLight(v, m.srcAmbient, m.srcDiffuse);   // srcbright
    if (k == "brightness") return (m.brightness = parseBrightness(v)) >= 0;
    if (k == "models") {
        const std::string s = lower(v);
        m.targets = s == "pc" ? 1 : s == "arcade" ? 2 : s == "both" ? 3 : 0;
        if (!m.targets) { m.targets = 3; return false; }
        return true;
    }
    return false;
}

} // namespace

bool parseRigLine(const ModPack& p, ModPack::RigRepl& r, const std::string& k, const std::string& v)
{
    if (k == "file") {
        r.file = importInsideDir(p.dir, v);
        if (r.file.empty()) modlog::warn("mods: %s: [rig] file = %s: outside the mod's folder (refused)\n", p.id.c_str(), v.c_str());
        return true;
    }
    if (k == "replaces" || k == "replace") {
        r.replaces.clear();
        std::string cur;
        for (char c : lower(v) + ",") {
            if (c == ',' || c == ' ' || c == '\t') {
                if (!cur.empty()) r.replaces.push_back(cur);
                cur.clear();
            } else {
                cur += c;
            }
        }
        return !r.replaces.empty();
    }
    if (k == "scale") {
        float s[3] = {1, 1, 1};
        if (!parseFloats(v, s, true) || !(s[0] > 0)) return false;
        r.scale = s[0];
        return true;
    }
    if (k == "rotation" || k == "rotate") return parseFloats(v, r.rotation, false);
    if (k.rfind("joint.", 0) == 0 && k.size() > 6) { r.joints[k.substr(6)] = v; return true; }
    if (k.rfind("anim.", 0) == 0 && k.size() > 5) { r.anims[k.substr(5)] = v; return true; }
    if ((k.rfind("damage.", 0) == 0 && k.size() > 7) || (k.rfind("stump.", 0) == 0 && k.size() > 6)) { r.variants[k] = v; return true; }   // rigfix (wounds)
    if (k.rfind("roll.", 0) == 0 && k.size() > 5) {   // rigfix (bone roll)
        float d[3] = {0, 0, 0};
        if (!parseFloats(v, d, true)) return false;
        r.roll[k.substr(5)] = d[0];
        return true;
    }
    if (k == "joint_blend") { const std::string b = lower(v); r.blend = !(b == "off" || b == "0" || b == "no" || b == "false"); return true; }   // portraitfix
    if (k == "keep") {   // (the game's own part drawn too: the Burner's blowtorch hand on HOTD2's Bob)
        std::stringstream ss(lower(v));
        for (std::string it; std::getline(ss, it, ',');)
            if (it = trim(it); !it.empty()) r.keep.push_back(it);
        return !r.keep.empty();
    }
    if (k == "fold") { const std::string b = lower(v); r.fold = b == "on" || b == "1" || b == "yes" || b == "true"; return true; }
    if (k.rfind("attach.", 0) == 0 && k.size() > 7) {   // rigfix: attach.<bone> = <file>
        const std::string f = importInsideDir(p.dir, v);
        if (f.empty()) return false;
        r.attach.push_back({k.substr(7), f});
        if (auto pf = r.attachFrames.find(k.substr(7)); pf != r.attachFrames.end()) r.attach.back().frames = pf->second;   // (fxanim: its attach_frames line first)
        return true;
    }
    if (k.rfind("attach_frames.", 0) == 0 && k.size() > 14) {   // fxanim: attach_frames.<bone> = N (its attach.<bone> files a loop)
        const std::string b = k.substr(14);
        const int n = std::atoi(v.c_str());
        if (n < 2 || n > kMaxModelFrames || v.find_first_not_of("0123456789 ") != std::string::npos) return false;
        r.attachFrames[b] = n;
        for (ModAttach& a : r.attach)
            if (a.first == b) a.frames = n;
        return true;
    }
    if (k.rfind("node.", 0) == 0 && k.size() > 5 && !v.empty() && v.find_first_not_of("0123456789") == std::string::npos && v.size() <= 3) {   // rigfix (item 6)
        r.nodes[k.substr(5)] = std::atoi(v.c_str());
        return true;
    }
    return false;
}

// blood = red | #RRGGBB (game/body_blood.h): 0xRRGGBB, -1 neither
static int parseBodyBlood(const std::string& v)
{
    Recolour r;
    if (lower(v) == "red") return 0xFF0000;
    return parseRecolour(v, r) && r.op == Recolour::Tint ? r.rgb[0] << 16 | r.rgb[1] << 8 | r.rgb[2] : -1;
}

bool parseCharLine(const ModPack& p, ModPack::CharDef& c, const std::string& k, const std::string& v)
{
    namespace fs = std::filesystem;
    if (k == "blood") return (c.blood = parseBodyBlood(v)) >= 0;
    // a sound file: the mod's sounds\ folder first, then the mod's own folder (inside it only)
    auto sound = [&](const std::string& name) {
        std::error_code ec;
        for (const std::string& dir : {(fs::path(p.dir) / "sounds").string(), p.dir}) {
            const std::string f = importInsideDir(dir, name);
            if (!f.empty() && fs::is_regular_file(f, ec)) return f;
        }
        return std::string();
    };
    auto list = [](const std::string& s) {
        std::vector<std::string> out;
        std::string cur;
        for (char ch : s + ",") {
            if (ch == ',') {
                cur = trim(cur);
                if (!cur.empty()) out.push_back(cur);
                cur.clear();
            } else {
                cur += ch;
            }
        }
        return out;
    };
    if (k == "name") {
        std::string n;
        for (char ch : v)
            if (ch >= 0x20 && ch < 0x7F && n.size() < 20) n += ch;   // (printable ASCII, 20 at most: the cards' and the wire's names)
        c.name = trim(n);
        return !c.name.empty();
    }
    if (k == "rig" || k == "file") {
        c.rig = importInsideDir(p.dir, v);
        if (c.rig.empty()) modlog::warn("mods: %s: [character] rig = %s: outside the mod's folder (refused)\n", p.id.c_str(), v.c_str());
        c.opt.file = c.rig;
        return true;
    }
    if (k == "group") {
        const std::string g = lower(v);
        if (g != "human" && g != "creature") return false;
        c.group = g;
        return true;
    }
    if (k == "category") {   // fe2: its type in Character Select's tab and the Gallery (game/charkind.h)
        static const std::pair<const char*, int> names[] = {{"player", 0}, {"players", 0}, {"human", 1}, {"npc", 1},
                                                            {"humans", 1}, {"creature", 2}, {"creatures", 2}, {"boss", 3}, {"bosses", 3}};
        const std::string t = lower(v);
        for (const auto& [n, i] : names)
            if (t == n) { c.kind = i; return true; }
        return false;
    }
    if (k == "chapter" || k == "chapters") {   // fe2: the chapters it appears in (Character Select / the Gallery's order)
        std::vector<int> out;
        for (const std::string& t : list(lower(v))) {
            if (t == "intro" || t == "recap" || t == "prologue") out.push_back(0);
            else if (t == "ending") out.push_back(10);
            else if (t == "training") out.push_back(11);
            else if (t.size() == 1 && t[0] >= '1' && t[0] <= '9') out.push_back(t[0] - '0');
            else return false;   // (the whole line refused: the order stays the mods' own)
        }
        c.chapters = out;
        return true;
    }
    if (k == "order") {   // h2front: its place at the head of Character Select's HOTD2 tab
        const int n = !v.empty() && v.size() <= 3 && v.find_first_not_of("0123456789") == std::string::npos ? std::atoi(v.c_str()) : 0;
        if (n < 1) return false;
        c.order = n;
        return true;
    }
    if (k == "creator_not") {
        c.creatorNot = list(lower(v));
        return !c.creatorNot.empty();
    }
    if (k == "creator") {
        int g = -1;
        bool own = false, keep = false, whole = false;
        for (const std::string& t : list(lower(v))) {
            if (t == "male") g = 0;
            else if (t == "female") g = 1;
            else if (t == "creature") g = 2;
            else if (t == "own bottom") own = true;
            else if (t == "keep belt") keep = true;
            else if (t == "colors") whole = true;
            else return false;
        }
        if (g < 0) return false;
        c.creatorGroup = g, c.creatorOwnBottom = own, c.creatorKeepBelt = keep, c.creatorWhole = whole;
        return true;
    }
    if (k == "gallery_gun") {   // h2front (user 2026-12-22: "not all hotd civilians had guns"): no gun in the Gallery
        const std::string b = lower(trim(v));
        if (b != "on" && b != "off") return false;
        c.galleryGun = b == "on";
        return true;
    }
    if (k == "base" || k == "plays_as") {
        static const std::pair<const char*, int> names[] = {{"seat", 0}, {"own", 0}, {"rogan", 1}, {"g", 2}, {"sophie", 5}, {"researcher", 6}};
        const std::string b = lower(v);
        for (const auto& [n, i] : names)
            if (b == n) { c.base = i; return true; }
        if (!b.empty() && b.find_first_not_of("0123456789") == std::string::npos && std::atoi(b.c_str()) >= 0 && std::atoi(b.c_str()) <= 6) {
            c.base = std::atoi(b.c_str());
            return true;
        }
        return false;
    }
    if (k == "card_roll" || k == "card_pitch" || k == "card_yaw") {   // portraitfix: the card's head fix-up (degrees)
        char* end = nullptr;
        const float d = std::strtof(v.c_str(), &end);
        if (end == v.c_str() || !std::isfinite(d) || std::fabs(d) > 90.0f) return false;
        c.card[k == "card_roll" ? 0 : k == "card_pitch" ? 1 : 2] = d;
        return true;
    }
    if (k == "franchise" || k == "series") {   // charsel5: Character Select's tab (docs/rigged_characters.md)
        std::string f;
        for (char ch : lower(v))
            if (ch != ' ' && ch != '-' && ch != '_') f += ch;
        if (f == "hotd1" || f == "hotd" || f == "thehouseofthedead") { c.franchise = 1; return true; }
        if (f == "hotd2" || f == "thehouseofthedead2") { c.franchise = 2; return true; }
        if (f == "none" || f == "mods") { c.franchise = 0; return true; }
        return false;
    }
    if (k == "hurt_sound" || k == "hurt_sounds" || k == "death_sound" || k == "fall_sound") {
        std::vector<std::string> files;
        for (const std::string& n : list(v)) {
            const std::string f = sound(n);
            if (f.empty()) modlog::warn("mods: %s: [character] %s: %s: no such file in the mod's sounds\\ folder (the default cry plays)\n", p.id.c_str(), k.c_str(), n.c_str());
            else files.push_back(f);
        }
        if (k == "death_sound") c.death = files.empty() ? std::string() : files[0];
        else if (k == "fall_sound") c.fall = files.empty() ? std::string() : files[0];
        else c.hurt.insert(c.hurt.end(), files.begin(), files.end());
        return true;
    }
    if (k == "voice") {   // packroster: Rogan's / G's own cries (docs/rigged_characters.md)
        const std::string b = lower(trim(v));
        if (b == "rogan") c.voice = 1;
        else if (b == "g") c.voice = 2;
        else if (b == "man") c.voice = int(port::hurt::kMan);
        else if (b == "woman") c.voice = int(port::hurt::kWoman);
        else if (b == "curien") c.voice = int(port::hurt::kCurien);
        else if (b == "silent" || b == "none") c.voice = int(port::hurt::kSilent);
        else if (b == "magician") c.voice = int(port::hurt::kMagicianCry);
        else if (b == "large creature") c.voice = int(port::hurt::kLargeCreature);
        else if (b == "creature") c.voice = int(port::hurt::kCreature);
        else if (b == "seat" || b == "own") c.voice = 0;
        else return false;
        return true;
    }
    if (k == "typewriter") {
        float t[5] = {0, 0, 0, 0, 0};
        const std::vector<std::string> parts = list(v);
        if (parts.size() != 5) return false;
        for (size_t i = 0; i < 5; ++i) {
            char* end = nullptr;
            t[i] = std::strtof(parts[i].c_str(), &end);
            if (end == parts[i].c_str() || !std::isfinite(t[i])) return false;
        }
        if (!(t[0] > 0.1f && t[0] < 10)) return false;
        std::copy(t, t + 5, c.tw);
        return true;
    }
    if (k == "replaces" || k == "replace") return false;   // (a character replaces no one: its own card)
    return parseRigLine(p, c.opt, k, v);   // (scale, rotation, joint., roll., fold, damage. / stump. ...)
}

uint32_t arcadeTextureKey(const Vertex& v) { return arcadeKeyOf(v); }

// modelfit: the colour table's rows no scene changes (ArcadeSource::buildColorXlat: the area's list fills the odd rows 1-27;
// scene events swap and the Blood Color tints only those)
static bool neutralRow(int row) { return !(row & 1) || row >= 29; }
// the neutral row whose full-light value (brightness 63) is closest to v in channel c
static int neutralRowFor(const std::vector<uint8_t>& xlat, int c, int v)
{
    int best = 31, be = 1 << 30;
    for (int row = 31; row >= 0 && xlat.size() >= 3 * 32 * 256; --row)
        if (neutralRow(row)) {
            const int d = int(xlat[(size_t(c) * 32 + size_t(row)) * 256 + 63]) - v;
            if (d * d < be) be = d * d, best = row;
        }
    return best;
}

int parseModLighting(const std::string& value)
{
    const std::string m = lower(trim(value));
    return m == "native" ? kLightingNative : m == "flat" ? kLightingFlat : m == "source" ? kLightingSource : -2;
}

int parseModNormals(const std::string& value)
{
    const std::string m = lower(trim(value));
    return m == "file" ? kNormalsFile : m == "face" ? kNormalsFace : -2;
}

int modLightingFor(const ModPack& p, const ModPack::ModelRepl* m)
{
    return m && m->lighting >= 0 ? m->lighting : p.lighting >= 0 ? p.lighting : kLightingNative;
}

int modNormalsFor(const ModPack& p, const ModPack::ModelRepl* m)
{
    return m && m->normals >= 0 ? m->normals : p.normals >= 0 ? p.normals : kNormalsFile;
}

float parseSceneTint(const std::string& value)
{
    const std::string s = trim(value);
    char* end = nullptr;
    const float f = s.empty() ? -1.0f : std::strtof(s.c_str(), &end);
    return end && *end == 0 && f >= 0.0f && f <= 1.0f ? f : -1.0f;
}

bool parseSourceLight(const std::string& value, float& ambient, float& diffuse)
{
    const std::string s = trim(value);
    const size_t c = s.find(',');
    if (c == std::string::npos) return false;
    const std::string a = trim(s.substr(0, c)), d = trim(s.substr(c + 1));
    char *ea = nullptr, *ed = nullptr;
    const float fa = a.empty() ? -1.0f : std::strtof(a.c_str(), &ea), fd = d.empty() ? -1.0f : std::strtof(d.c_str(), &ed);
    if (!ea || *ea || !ed || *ed || fa < 0.0f || fa > 2.0f || fd < 0.0f || fd > 2.0f) return false;
    ambient = fa, diffuse = fd;
    return true;
}

float parseBrightness(const std::string& value)
{
    const std::string s = trim(value);
    char* end = nullptr;
    const float f = s.empty() ? -1.0f : std::strtof(s.c_str(), &end);
    return end && *end == 0 && f >= 0.1f && f <= 4.0f ? f : -1.0f;
}

SourceLight modSourceLightFor(const ModPack& p, const ModPack::ModelRepl* m)
{
    SourceLight l;
    l.ambient = m && m->srcAmbient >= 0 ? m->srcAmbient : p.srcAmbient;
    l.diffuse = m && m->srcDiffuse >= 0 ? m->srcDiffuse : p.srcDiffuse;
    l.brightness = m && m->brightness >= 0 ? m->brightness : p.brightness;
    return l;
}

float modSceneTintFor(const ModPack& p, const ModPack::ModelRepl* m)
{
    return m && m->sceneTint >= 0 ? m->sceneTint : p.sceneTint >= 0 ? p.sceneTint : kSceneTintDefault;
}

namespace {
// modelfit: the neutral rows' inverse: per brightness 0-63, channel and value the closest neutral row and its squared error
struct NeutralTable {
    std::vector<uint8_t> row;
    std::vector<int> err;
};
NeutralTable makeNeutral(const std::vector<uint8_t>& xlat)
{
    NeutralTable t;
    t.row.resize(size_t(3) * 64 * 256);
    t.err.resize(t.row.size());
    for (int c = 0; c < 3; ++c)
        for (int l = 0; l < 64; ++l)
            for (int v = 0; v < 256; ++v) {
                int best = 31, be = 1 << 30;
                for (int row = 31; row >= 0; --row)   // (ties: the brighter row)
                    if (neutralRow(row)) {
                        const int d = int(xlat[(size_t(c) * 32 + size_t(row)) * 256 + size_t(l)]) - v;
                        if (d * d < be) be = d * d, best = row;
                    }
                const size_t i = (size_t(c) * 64 + size_t(l)) * 256 + size_t(v);
                t.row[i] = uint8_t(best), t.err[i] = be;
            }
    return t;
}
// the hash of the neutral rows alone (the same in every area's table: one inverse for all sets)
uint64_t neutralHash(const std::vector<uint8_t>& xlat)
{
    uint64_t f = 1469598103934665603ull;
    for (int c = 0; c < 3; ++c)
        for (int row = 0; row < 32; ++row)
            if (neutralRow(row))
                for (int l = 0; l < 64; ++l) f = (f ^ xlat[(size_t(c) * 32 + size_t(row)) * 256 + size_t(l)]) * 1099511628211ull;
    return f;
}
// the replaced model's colours at every brightness, in a 32 x 32 x 32 grid of 8-step cells: each colour listed in the
// cells its +-2 box touches, so a texel's own cell lists every colour within 2 steps a channel
constexpr int kOwnStep = 2;
struct OwnColours {
    std::vector<uint16_t> entry;
    std::vector<std::array<uint8_t, 3>> colour;   // per (base, brightness): base * 64 + l
    std::vector<std::pair<uint32_t, uint32_t>> grid;   // (cell, colour), sorted
    std::vector<bool> used = std::vector<bool>(32768);  // the cells listing any colour
};
OwnColours makeOwn(const std::vector<uint8_t>& xlat, const std::vector<uint16_t>& basePalette, const std::vector<uint16_t>& entries)
{
    OwnColours o;
    std::set<uint16_t> seen;
    for (uint16_t e : entries) {
        if (e >= 1023 || e >= basePalette.size()) continue;   // (1023: the blood entry, set every frame)
        const uint16_t p = basePalette[e];
        if (!seen.insert(uint16_t(p & 0x7FFF)).second) continue;
        const int rows[3] = {p & 31, (p >> 5) & 31, (p >> 10) & 31};
        o.entry.push_back(e);
        for (int l = 0; l < 64; ++l) {
            std::array<uint8_t, 3> c;
            for (int k = 0; k < 3; ++k) c[size_t(k)] = xlat[(size_t(k) * 32 + size_t(rows[k])) * 256 + size_t(l)];
            const uint32_t id = uint32_t(o.colour.size());
            o.colour.push_back(c);
            int lo[3], hi[3];
            for (int k = 0; k < 3; ++k) lo[k] = std::max(0, c[size_t(k)] - kOwnStep) >> 3, hi[k] = std::min(255, c[size_t(k)] + kOwnStep) >> 3;
            for (int r = lo[0]; r <= hi[0]; ++r)
                for (int g = lo[1]; g <= hi[1]; ++g)
                    for (int b = lo[2]; b <= hi[2]; ++b) o.grid.push_back({uint32_t(r | g << 5 | b << 10), id}), o.used[size_t(r | g << 5 | b << 10)] = true;
        }
    }
    std::sort(o.grid.begin(), o.grid.end());
    return o;
}
// the closest of the model's colours within 2 steps a channel (base * 64 + brightness; the brighter on ties), -1 none
int ownMatch(const OwnColours& o, const uint8_t* v)
{
    const uint32_t cell = uint32_t(v[0] >> 3 | (v[1] >> 3) << 5 | (v[2] >> 3) << 10);
    if (!o.used[cell]) return -1;
    auto it = std::lower_bound(o.grid.begin(), o.grid.end(), std::pair<uint32_t, uint32_t>{cell, 0});
    int best = -1, be = 1 << 30;
    for (; it != o.grid.end() && it->first == cell; ++it) {
        const uint32_t id = it->second;
        const std::array<uint8_t, 3>& c = o.colour[id];
        int d = 0, far = 0;
        for (int k = 0; k < 3; ++k) { const int x = int(c[size_t(k)]) - v[k]; d += x * x; far |= std::abs(x) > kOwnStep; }
        if (!far && (d < be || (d == be && (id & 63) > uint32_t(best & 63)))) be = d, best = int(id);
    }
    return best;
}
// the model's own picture: 90 % of its opaque texels that are not near black (a sample of up to ~1024, at least 32 of
// them) within 2 steps a channel of its colours (an export matches exactly)
bool ownPicture(const OwnColours& o, const ReplImage& in)
{
    if (o.entry.empty()) return false;
    const size_t n = size_t(in.width) * size_t(in.height);
    size_t opaque = 0, close = 0;
    for (size_t i = 0, step = std::max<size_t>(1, n / 1024); i < n; i += step) {
        const uint8_t* p = &in.rgba[i * 4];
        if (p[3] < 128 || std::max(p[0], std::max(p[1], p[2])) < 48) continue;   // (the darks match any colour's dark end)
        ++opaque;
        close += ownMatch(o, p) >= 0;
        if (opaque == 64 && close < 48) return false;   // (clearly another picture: the rest not looked at)
    }
    return opaque >= 32 && close * 10 >= opaque * 9;
}
ReplImage indexPicture(const ReplImage& in, const NeutralTable& nt, const OwnColours* own)
{
    ReplImage out;
    out.width = in.width, out.height = in.height;
    const size_t n = size_t(in.width) * size_t(in.height);
    out.rgba.assign(n * 4, 0);
    if (in.rgba.size() < n * 4) return out;
    std::unordered_map<uint32_t, uint32_t> cache;   // colour -> the texel written (RGBA)
    for (size_t i = 0; i < n; ++i) {
        const uint8_t* p = &in.rgba[i * 4];
        uint8_t* o = &out.rgba[i * 4];
        if (p[3] < 128) continue;
        const uint32_t rgb = uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16;
        if (auto f = cache.find(rgb); f != cache.end()) {
            for (int k = 0; k < 4; ++k) o[k] = uint8_t(f->second >> (8 * k));
            continue;
        }
        const int m = own ? ownMatch(*own, p) : -1;
        if (m >= 0) {
            const uint16_t e = own->entry[size_t(m >> 6)];
            o[0] = uint8_t(e & 255), o[1] = uint8_t(0x80 | (e >> 8)), o[2] = 0, o[3] = uint8_t(128 | (m & 63));
        } else {
            // any other picture holds the colours the screen shows at full light: before the colour table they are
            // 64 + v * 191 / 255 (the Model 2 output curve, max((v - 64) * 255 / 191, 0), undone; the game's own and
            // the export's colours are before it: a texel of the model's own picture stays as it is). Then the closest
            // neutral rows at one brightness for the three channels; ties: the higher brightness (finer steps as the
            // light falls)
            int q[3];
            for (int c = 0; c < 3; ++c) q[c] = own ? p[c] : 64 + (p[c] * 191 + 127) / 255;
            int l = 0, err = 1 << 30;
            for (int b = 63; b >= 0; --b) {
                int e = 0;
                for (int c = 0; c < 3; ++c) e += nt.err[(size_t(c) * 64 + size_t(b)) * 256 + size_t(q[c])];
                if (e < err) err = e, l = b;
            }
            for (int c = 0; c < 3; ++c) o[c] = nt.row[(size_t(c) * 64 + size_t(l)) * 256 + size_t(q[c])];
            o[3] = uint8_t(128 | l);
        }
        cache.emplace(rgb, uint32_t(o[0]) | uint32_t(o[1]) << 8 | uint32_t(o[2]) << 16 | uint32_t(o[3]) << 24);
    }
    return out;
}
} // namespace

ReplImage xlatIndexPicture(const ReplImage& in, const std::vector<uint8_t>& xlat, const std::vector<uint16_t>& basePalette,
                           const std::vector<uint16_t>& entries)
{
    if (xlat.size() < 3 * 32 * 256) {
        ReplImage out;
        out.width = in.width, out.height = in.height;
        out.rgba.assign(size_t(in.width) * size_t(in.height) * 4, 0);
        return out;
    }
    const OwnColours own = makeOwn(xlat, basePalette, entries);
    return indexPicture(in, makeNeutral(xlat), ownPicture(own, in) ? &own : nullptr);
}

std::vector<TexEntry> listStageTextures(const StageData& stage, bool allSets)
{
    std::vector<TexEntry> out;
    if (stage.textureSets.empty()) return out;
    if (stage.source == Source::PC) {
        const TextureSet& ts = stage.textureSets[0];
        if (ts.layers.empty() || ts.pageIds.size() != ts.layers.size()) return out;
        std::vector<std::set<std::string>> users(ts.layers.size());
        for (const auto& [key, m] : stage.models)
            for (const Mesh& me : m.meshes)
                for (size_t i = 0; i + 2 < me.vertices.size(); i += 3) {
                    const Vertex& v = me.vertices[i];
                    if ((v.flags & kTextured) && v.layer < users.size()) {
                        char b[16];
                        std::snprintf(b, sizeof b, "%x", unsigned(key));
                        users[v.layer].insert(b);
                    }
                }
        for (size_t l = 0; l < ts.layers.size(); ++l) {
            TexEntry e;
            e.key = uint32_t(l);
            char b[16];
            std::snprintf(b, sizeof b, "p%04u", unsigned(ts.pageIds[l]));
            e.id = b;
            e.label = "page";   // (world and creature pages alike: 512 and up)
            e.width = ts.width;
            e.height = ts.height;
            e.users = users[l];
            out.push_back(std::move(e));
        }
        return out;
    }
    // arcade: per rectangle key, its polygons' flags, usage counts of (palette, luma curve), users and the sets it is
    // drawn in (bit mask; the export: each model's own sets), then one entry per (set, key)
    struct Acc { TexEntry e; std::map<uint32_t, int> uses; uint64_t sets = 0; };
    std::map<uint32_t, Acc> acc;
    const int nSets = std::min(int(stage.textureSets.size()), 64);
    for (const auto& [key, m] : stage.models) {
        uint64_t mask = 0;
        if (allSets) mask = nSets >= 64 ? ~0ull : (1ull << nSets) - 1;
        else if (!m.validVariants.empty()) { for (int s : m.validVariants) if (s >= 0 && s < nSets) mask |= 1ull << s; }
        else mask = 1ull << std::clamp(m.preferredVariant, 0, nSets - 1);
        for (const Mesh& me : m.meshes) {
            const uint64_t mm = me.textureSet >= 0 && me.textureSet < nSets ? 1ull << me.textureSet : mask;
            Acc* a = nullptr;
            uint32_t last = ~0u;
            for (size_t i = 0; i + 2 < me.vertices.size(); i += 3) {
                const Vertex& v = me.vertices[i];
                if (!(v.flags & kTextured)) continue;
                const uint32_t k = arcadeKeyOf(v);
                if (k != last) {
                    last = k;
                    a = &acc[k];
                    if (a->e.width == 0) {
                        a->e.key = k;
                        a->e.sheet = v.layer & 1;
                        a->e.x = v.rect[0];
                        a->e.y = v.rect[1];
                        a->e.width = v.rect[2];
                        a->e.height = v.rect[3];
                    }
                    a->sets |= mm;
                    if (a->e.users.size() < 12) a->e.users.insert(m.name.empty() ? std::to_string(key) : m.name);
                }
                if (v.flags & kTranslucent) a->e.translucent = true;
                if (v.palette == 1023) a->e.blood = true;
                ++a->uses[uint32_t(v.palette) << 8 | v.color[3]];
            }
        }
    }
    for (auto& [k, a] : acc) {
        if (a.e.width > 2048 || a.e.height > 1024) continue;
        uint32_t best = 0;
        int n = -1;
        for (const auto& [pl, c] : a.uses) {
            if (c > n) n = c, best = pl;
            a.e.palettes.emplace(uint16_t(pl >> 8), uint8_t(pl & 0x7F));   // (the luma curve most used with it: first seen)
        }
        a.e.palette = uint16_t(best >> 8);
        a.e.lumaBase = uint8_t(best & 0x7F);
        a.e.label = sanitise(a.e.users.empty() ? std::string("tex") : *a.e.users.begin());
        for (int s = 0; s < nSets; ++s) {
            const TextureSet& ts = stage.textureSets[size_t(s)];
            if (!(a.sets >> s & 1) || ts.layers.size() < 2) continue;
            TexEntry e = a.e;
            e.set = s;
            out.push_back(std::move(e));
        }
    }
    // (perf: the texels' hashes, most of the time here, on several threads: each reads only its own rectangle)
    util::parallelFor(out.size(), util::loadThreads(true), [&](size_t i) {
        TexEntry& e = out[i];
        e.id = arcadeHash(stage.textureSets[size_t(e.set)], e.sheet, e.x, e.y, e.width, e.height);
    });
    return out;
}

bool textureRgba(const StageData& stage, const TexEntry& e, ReplImage& out)
{
    if (e.set < 0 || e.set >= int(stage.textureSets.size())) return false;
    const TextureSet& ts = stage.textureSets[size_t(e.set)];
    out.width = e.width;
    out.height = e.height;
    out.rgba.assign(size_t(e.width) * size_t(e.height) * 4, 0);
    if (ts.shading == Shading::DirectRgba) {
        if (e.key >= ts.layers.size() || ts.layers[e.key].size() < out.rgba.size()) return false;
        std::copy_n(ts.layers[e.key].begin(), out.rgba.size(), out.rgba.begin());
        return true;
    }
    if (ts.layers.size() < 2 || ts.luma.size() < 128 * 128 || ts.xlat.size() < 3 * 32 * 256) return false;
    // entry 1023 is the blood colour the view sets every frame (game/view.cpp: 0x801F red for the default setting), not
    // the loaded effect record's value
    const uint16_t pal = e.palette == 1023 ? 0x801F : e.palette < ts.basePalette.size() ? ts.basePalette[e.palette] : 0x7FFF;
    const int base[3] = {pal & 31, (pal >> 5) & 31, (pal >> 10) & 31};
    const std::vector<uint8_t>& sh = ts.layers[size_t(e.sheet)];
    for (int j = 0; j < e.height; ++j)
        for (int i = 0; i < e.width; ++i) {
            const int x = e.x + i, y = e.y + j;
            const int s = x < ts.width && y < ts.height ? sh[size_t(y) * size_t(ts.width) + size_t(x)] : 0;
            // the shader's pipeline at polygon luma 255: lum * 255 / 256, capped at 63, through the colour table
            const int lum = ts.luma[size_t(e.lumaBase) * 128 + size_t(s) * 8];
            const int b = std::min(lum * 255 / 256, 63);
            uint8_t* p = &out.rgba[(size_t(j) * size_t(e.width) + size_t(i)) * 4];
            for (int c = 0; c < 3; ++c) p[c] = ts.xlat[(size_t(c) * 32 + size_t(base[c])) * 256 + size_t(b)];
            p[3] = e.translucent && s == 15 ? 0 : 255;
        }
    return true;
}

bool parseModSetting(const std::string& key, const std::string& value, ModSetting& out)
{
    std::vector<std::string> f;
    std::string cur;
    for (char c : value + "|")
        if (c == '|') { f.push_back(trim(cur)); cur.clear(); }
        else cur += c;
    if (key.empty() || f.size() < 3 || f[0].empty())
        return false;
    out = ModSetting{};
    out.key = key;
    out.label = f[0];
    out.def = f[1];
    std::string item;
    for (char c : f[2] + ",")
        if (c == ',') { if (!trim(item).empty()) out.choices.push_back(trim(item)); item.clear(); }
        else item += c;
    if (f.size() > 3) out.help = f[3];
    if (out.choices.empty())
        return false;
    if (std::find(out.choices.begin(), out.choices.end(), out.def) == out.choices.end())
        out.def = out.choices.front();
    return true;
}

// the built-in Ragdoll mod's manifest (the same as data\mods\ragdoll\mod.ini, used when that folder is missing)
static ModPack builtinRagdoll()
{
    ModPack p;
    p.id = "ragdoll";
    p.name = "Ragdoll";
    p.author = "ReWrithe";
    p.version = "2";   // (ragrevert, user 2026-10-28: back to v2; only the Dismemberment setting kept from v3)
    p.description = "Dead creatures fall as ragdolls; your shots push the bodies along the floor (visual only)";
    p.type = "ragdoll";
    p.defaultOn = false;
    p.builtin = true;
    p.targets = 3;
    static const char* const kSettings[][2] = {
        // (leftovers, user 2026-10-26: no Shot Push, no hockey names; Floor is now Friction: Rough / Normal / Smooth)
        {"friction", "Friction | Normal | Rough, Normal, Smooth | How quickly a pushed body stops sliding (Rough: soon, Smooth: further)"},
        {"stay", "Bodies Stay | 8 s | Arcade, 4 s, 8 s, 15 s, 30 s | How long a body stays after the arcade would remove it"},
        {"gravity", "Gravity | Normal | Low, Normal, Heavy | How fast the bodies fall"},
        // (ragdoll2, user 2026-10-27: gore / dismemberment off "so the ragdoll potential is fully shown")
        {"gore", "Dismemberment | On | On, Off | Off: no heads or limbs come off, the bodies stay whole (a mod setting: visual only)"}};
    for (const auto& s : kSettings) {
        ModSetting st;
        if (parseModSetting(s[0], s[1], st)) p.settings.push_back(st);
    }
    return p;
}

// cosmods (GitHub #8 / #10, 2026-11-03): the built-in cosmetic mods' manifests (the same as data\mods\rainbow-blood
// and data\mods\big-head\mod.ini; game/cosmods.h)
static ModPack builtinCosmetic(const std::string& type)
{
    ModPack p;
    p.author = "ReWrithe";
    p.version = "1";
    p.type = type;
    p.defaultOn = false;
    p.builtin = true;
    p.targets = 3;
    std::vector<std::pair<const char*, const char*>> settings;
    if (type == "rainbowblood") {
        p.id = "rainbow-blood";
        p.name = "Rainbow Blood";
        p.description = "The blood, the gore and the blood marks cycle through the colors of the rainbow (visual only)";
        settings = {{"colours", "Blood | Each Splash | Each Splash, Together, Off | Each Splash: every splash and wound its own color; Together: all blood one color at a time"},
                    {"speed", "Speed | Normal | Still, Slow, Normal, Fast | How fast the colors change"},
                    // (user 2026-11-03: each creature its own colour for its painted wounds, chosen when it appears)
                    {"creature", "Creature Blood | Rainbow Cycle | Rainbow Cycle, Own Color Each, Off | The wounds painted on each creature: cycling with the rest, its own color for its whole life, or as the game paints them"},
                    // rainbow2 (user 2026-11-03): the players' sights and / or HUD in the rainbow too
                    {"hud", "HUD & Crosshair | Off | Off, Crosshair, HUD, Both | The players' crosshairs (each player its own phase) and / or HUD (bullets, 1P / 2P, torches, the score) in the rainbow too"},
                    // (user 2026-11-07, GitHub #54: the Magician's afterimages in the rainbow too, each its own colour, as
                    // the creatures; or any colour per phase: #RRGGBB in launcher.ini)
                    {"afterimage1", "Magician Afterimages 1 | Rainbow | Rainbow, Original, Red, Orange, Yellow, Green, Cyan, Blue, Purple, Pink, White | The Magician's afterimages as he flies around: each its own color, the game's (blue) or one color"},
                    {"afterimage2", "Magician Afterimages 2 | Rainbow | Rainbow, Original, Red, Orange, Yellow, Green, Cyan, Blue, Purple, Pink, White | His afterimages as he swoops and lunges: each its own color, the game's (red; PC: blue) or one color"},
                    // (user 2026-11-07: the menu's blood its own setting, Off by default: each color change draws the
                    // whole menu again)
                    {"menu", "Menu Color | Off | Off, Rainbow | The main menu's blood in the rainbow too (it changes color every few seconds: the menu is drawn again each time)"}};
    } else if (type == "hotd2effects") {
        // (hotd2fx, user 2026-12-19 "HOTD1.5": HOTD2's death effects; game/hotd2fx.h, docs/modding/hotd2-effects.md)
        p.id = "hotd2-effects";
        p.name = "HOTD2 Effects";
        p.description = "The House of the Dead 2's death effects in HOTD1: corpses sink into the ground and dissolve, with a blood pool under them (visual only)";
        settings = {{"sink", "Death Sink | On | On, Off | Dead bodies sink slowly into the ground, as in HOTD2"},
                    {"dissolve", "Dissolve | On | On, Off | Dead bodies dissolve before they go, instead of blinking out"},
                    {"time", "Corpse Time | HOTD2 | HOTD2, Arcade | How long a dead body stays: HOTD2 (2 seconds) or Arcade (HOTD1's own, 2/3 of a second)"},
                    {"pool", "Blood Pool | On | On, Off | A pool of blood spreads under each dead body (in the Blood Color)"},
                    {"poolsize", "Pool Size | Normal | Small, Normal, Large | How big the blood pools get"},
                    {"bleed", "Bleeding | On | On, Off | Dead bodies keep bleeding: 5 bursts of blood, a third of a second apart"},
                    {"fadein", "Fade In | Off | Off, On | Creatures fade in over a third of a second when they first appear"}};
    } else if (type == "bodiesstay") {
        // (user 2026-12-28, a player's wish; game/bodies_stay.h)
        p.id = "bodies-stay";
        p.name = "Bodies Stay";
        p.description = "Dead creatures stay where they fell instead of vanishing (visual only)";
        settings = {{"time", "How Long | Until You Leave | 30 s, 1 min, Until You Leave | How long a dead body stays. Cut-scenes and a finished Survival round clear them; past 30 bodies the oldest go first"}};
    } else if (type == "hermithead") {
        // (user 2026-11-09: the Hermit's unused second head with the glowing red eyes, boss31_kao; game/cosmods.h)
        p.id = "hermit-head";
        p.name = "Hermit Fly Head Mod";
        p.description = "The Hermit (the Chapter 3 boss) wears the game's own unused second head, with two big glowing red eyes (arcade models only; visual only)";
    } else {
        p.id = "big-head";
        p.name = "Big Head";
        p.description = "Big Head mode: the creatures' heads drawn big, the classic cheat (visual only: they are hit where the heads really are)";
        settings = {{"size", "Head Size | 2x | 1.5x, 2x, 3x | How big the heads are"},
                    {"who", "Heads | Everyone | Enemies, Everyone | Everyone: the people too (Rogan and G in the cut-scenes, Sophie, the researchers)"},
                    {"bosses", "Bosses | On | On, Off | The bosses' heads too"}};
    }
    for (const auto& [k, v] : settings) {
        ModSetting st;
        if (parseModSetting(k, v, st)) p.settings.push_back(st);
    }
    return p;
}

namespace {
std::string gModGameVersion;   // compat: setModGameVersion's ("": no game = check)
} // namespace

std::vector<ModPack> findMods(const std::vector<std::string>& roots)
{
    std::vector<ModRoot> r;
    for (const std::string& s : roots) r.push_back({s, false});
    return findMods(r);
}

std::vector<ModPack> findMods(const std::vector<ModRoot>& roots)
{
    std::vector<ModPack> all = findModPacks(roots);
    // ragdoll2: a Ragdoll folder from an older version (its mod.ini without a newer setting, e.g. Dismemberment) gets
    // the built-in's missing settings after its own
    // (cosmods: the same for Rainbow Blood / Big Head, e.g. Creature Blood)
    for (ModPack& p : all)
        if (p.type == "ragdoll" || p.type == "rainbowblood" || p.type == "bighead" || p.type == "hermithead" ||
            p.type == "hotd2effects" || p.type == "bodiesstay")
            for (const ModSetting& b : (p.type == "ragdoll" ? builtinRagdoll() : builtinCosmetic(p.type)).settings)
                if (std::none_of(p.settings.begin(), p.settings.end(), [&](const ModSetting& q) { return q.key == b.key; }))
                    p.settings.push_back(b);
    bool added = false;
    if (std::none_of(all.begin(), all.end(), [](const ModPack& p) { return p.type == "ragdoll"; }))
        all.push_back(builtinRagdoll()), added = true;
    for (const char* t : {"rainbowblood", "bighead", "hermithead", "hotd2effects", "bodiesstay"})   // cosmods (hotd2fx)
        if (std::none_of(all.begin(), all.end(), [t](const ModPack& p) { return p.type == t; }))
            all.push_back(builtinCosmetic(t)), added = true;
    if (added)
        std::sort(all.begin(), all.end(), [](const ModPack& a, const ModPack& b) { return lower(a.id) < lower(b.id); });
    // compat: game = newer than this game: the mod stays off (game/mod_rules.h), mods.log says why
    for (ModPack& p : all)
        if (!p.gameMin.empty() && !gModGameVersion.empty() && compareModVersions(gModGameVersion, p.gameMin) < 0) {
            p.incompatible = "needs game version " + p.gameMin + " or newer (this is " + gModGameVersion + ")";
            modlog::warn("mods: %s: game = %s: %s: the mod is not loaded\n", p.id.c_str(), p.gameMin.c_str(), p.incompatible.c_str());
        }
    // packuses: a pack's [uses] lines name a mod (and a setting of it, with one of its choices)
    for (ModPack& pk : all)
        for (auto& [k, v] : pk.uses) {
            const ModPack* m = nullptr;
            std::string setting;
            for (const ModPack& q : all)
                if (lower(q.id) == k) m = &q;
            if (!m)
                for (const ModPack& q : all)
                    if (const size_t dot = k.rfind('.'); dot != std::string::npos && lower(q.id) == k.substr(0, dot)) m = &q, setting = k.substr(dot + 1);
            if (!m) {
                modlog::warn("mods: %s: pack.ini [uses] %s: no such mod (left out)\n", pk.id.c_str(), k.c_str());
                v.clear();
                continue;
            }
            if (setting.empty()) {
                const std::string o = lower(v);
                if (o != "on" && o != "off") {
                    modlog::warn("mods: %s: pack.ini [uses] %s = %s: on or off (left out)\n", pk.id.c_str(), k.c_str(), v.c_str());
                    v.clear();
                } else
                    v = o;
                continue;
            }
            const ModSetting* st = nullptr;
            for (const ModSetting& s : m->settings)
                if (lower(s.key) == setting) st = &s;
            const std::string* ch = nullptr;
            for (size_t i = 0; st && i < st->choices.size() && !ch; ++i)
                if (lower(st->choices[i]) == lower(v)) ch = &st->choices[i];
            if (!ch) {
                modlog::warn("mods: %s: pack.ini [uses] %s = %s: %s (left out)\n", pk.id.c_str(), k.c_str(), v.c_str(),
                             st ? "not one of the setting's choices" : "no such setting of that mod");
                v.clear();
            } else
                v = *ch;   // (as the mod's page spells it)
        }
    for (ModPack& pk : all)
        pk.uses.erase(std::remove_if(pk.uses.begin(), pk.uses.end(), [](const auto& u) { return u.second.empty(); }), pk.uses.end());
    return all;
}

void setModGameVersion(const std::string& version) { gModGameVersion = version; }

int compareModVersions(const std::string& a, const std::string& b)
{
    auto parts = [](const std::string& s) {
        std::vector<long> v;
        std::stringstream ss(s);
        std::string t;
        while (std::getline(ss, t, '.')) v.push_back(std::atol(trim(t).c_str()));
        while (!v.empty() && v.back() == 0) v.pop_back();   // ("1.5" == "1.5.0")
        return v;
    };
    const std::vector<long> x = parts(a), y = parts(b);
    for (size_t i = 0; i < std::max(x.size(), y.size()); ++i) {
        const long p = i < x.size() ? x[i] : 0, q = i < y.size() ? y[i] : 0;
        if (p != q) return p < q ? -1 : 1;
    }
    return 0;
}

int parseModDepth(const std::string& value)
{
    const std::string m = lower(trim(value));
    return m == "auto" ? -1 : m == "buffer" ? 0 : m == "sort" ? 1 : -2;
}

int modDepthFor(const ModPack& p, bool model)
{
    // auto: a custom model per pixel (its own shape: no arcade sort keys, and new geometry crossing the old is drawn
    // right that way); pictures on arcade models: the game's setting (Arcade Sort unless --draw-depth says otherwise)
    return p.depth >= 0 ? p.depth : model ? 0 : -1;
}

namespace {
// one mod folder: found (by the folder's name, lower case; the first of a name wins). defaultType: what a folder with no
// mod.ini is (the category's; "" and needIni: it must have a mod.ini), a mod.ini's type = still wins
// compat: mod.ini [mod] / pack.ini [pack] game =, requires =, conflicts =, load_after = (false: not one of them)
bool parseCompatKey(ModPack& p, const std::string& k, const std::string& v)
{
    auto list = [&v](std::vector<std::string>& out) {
        std::stringstream ss(v);
        std::string t;
        while (std::getline(ss, t, ',')) {
            t = trim(t);
            if (!t.empty() && std::find(out.begin(), out.end(), t) == out.end()) out.push_back(t);
        }
    };
    if (k == "game") p.gameMin = v;
    else if (k == "requires") list(p.needs);
    else if (k == "conflicts") list(p.conflicts);
    else if (k == "load_after") list(p.loadAfter);
    else return false;
    return true;
}
// modsui: the folder's preview.png ("": none)
std::string previewOf(const fs::path& dir)
{
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(dir, ec))
        if (e.is_regular_file(ec) && lower(e.path().filename().string()) == "preview.png") return e.path().string();
    return {};
}

void scanPack(const fs::path& dp, const std::string& defaultType, const std::string& category, bool needIni,
              std::map<std::string, ModPack>& found, const std::string& parent = std::string())
{
    std::error_code ec;
    ModPack p;
    p.id = parent.empty() ? dp.filename().string() : parent + "/" + dp.filename().string();
    p.parent = parent;
    p.type = defaultType.empty() ? "textures" : defaultType;
    p.category = category;
    if (lower(p.id) == "lang") return;      // (lang: data/mods/lang/<code>/: the languages' own packs)
    if (found.count(lower(p.id))) return;   // the first folder's pack of that name wins (docs/modding.md "Same name")
    if (needIni && !fs::is_regular_file(dp / "mod.ini", ec)) {
        modlog::warn("mods: %s: %s needs a mod.ini (docs/modding.md)\n", p.id.c_str(), dp.string().c_str());
        return;
    }
    p.dir = dp.string();
    p.preview = previewOf(dp);
    p.name = dp.filename().string();   // (a pack member: its folder's name, not "<pack>/<mod>")
    std::ifstream ini(dp / "mod.ini");
    p.hasIni = bool(ini);
    std::string line, section = "mod";
    int lineNo = 0;
    std::set<std::string> unknownSections;
    while (std::getline(ini, line)) {
        ++lineNo;
        for (const char* c : {" ;", "\t;"})   // a comment after the value (docs/mods.md's examples)
            if (const size_t sc = line.find(c); sc != std::string::npos) line.resize(sc);
        line = trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line[0] == '[') {
            section = lower(trim(line.substr(1, line.find(']') - 1)));
            // modelpacks: every [model] header (also [model <anything>]) starts one replacement
            if (section == "model" || section.rfind("model ", 0) == 0 || section.rfind("model.", 0) == 0 ||
                section.rfind("model:", 0) == 0) {
                section = "model";
                p.modelRepls.emplace_back();
                p.modelRepls.back().line = lineNo;
            }
            // rigswap: every [rig] header (also [rig <anything>]) starts one rig
            else if (section == "rig" || section.rfind("rig ", 0) == 0 || section.rfind("rig.", 0) == 0 || section.rfind("rig:", 0) == 0) {
                section = "rig";
                p.rigs.emplace_back();
                p.rigs.back().line = lineNo;
            }
            // rigchars: every [character] header starts one playable character (a character-type mod's own [character]
            // lives in its other .ini files: the Character Maker's)
            else if (section == "character" || section.rfind("character ", 0) == 0 || section.rfind("character.", 0) == 0) {
                section = "character";
                p.chars.emplace_back();
                p.chars.back().line = lineNo;
            }
            else if (section == "item" || section.rfind("item ", 0) == 0 || section.rfind("item.", 0) == 0) {   // h2front: a Gallery item
                section = "item";
                p.items.emplace_back();
                p.items.back().line = lineNo;
            }
            else if (section != "mod" && section != "settings" && section != "recolour" && section != "recolor" && section != "arena" && section != "font" && unknownSections.insert(section).second)
                modlog::warn("mods: %s: mod.ini line %d: [%s]: not a section this game version knows (ignored; docs/modding.md)\n", p.id.c_str(), lineNo, section.c_str());
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos) {
            modlog::warn("mods: %s: mod.ini line %d: not a key = value line (ignored)\n", p.id.c_str(), lineNo);
            continue;
        }
        const std::string k = lower(trim(line.substr(0, eq))), v = trim(line.substr(eq + 1));
        if (section == "model") {
            if (!parseModelLine(p, p.modelRepls.back(), k, v))
                modlog::warn("mods: %s: mod.ini line %d: [model] %s = %s: not understood (docs/modding.md \"Model packs\")\n",
                             p.id.c_str(), lineNo, k.c_str(), v.c_str());
            continue;
        }
        if (section == "item") {
            ModPack::ItemDef& it = p.items.back();
            ModPack::CharDef ch;   // (chapter = is read as a [character]'s)
            bool ok = true;
            if (k == "name") it.name = v.substr(0, 40);
            else if (k == "text") it.text = v.substr(0, 200);
            else if (k == "file") it.file = importInsideDir(p.dir, v), ok = !it.file.empty();
            else if (k == "step") {
                if (const std::string f = importInsideDir(p.dir, v); (ok = !f.empty())) it.steps.push_back(f);
            } else if (k == "group") it.creature = lower(v) == "creature", ok = it.creature;
            else if (k == "chapter" || k == "chapters") {
                if ((ok = parseCharLine(p, ch, k, v))) it.chapters = ch.chapters;
            } else ok = false;
            if (!ok)
                modlog::warn("mods: %s: mod.ini line %d: [item] %s = %s: not understood (docs/modding/models.md)\n", p.id.c_str(), lineNo,
                             k.c_str(), v.c_str());
            continue;
        }
        if (section == "character") {
            if (!parseCharLine(p, p.chars.back(), k, v))
                modlog::warn("mods: %s: mod.ini line %d: [character] %s = %s: not understood (docs/rigged_characters.md \"Playable characters\")\n",
                             p.id.c_str(), lineNo, k.c_str(), v.c_str());
            continue;
        }
        if (section == "rig") {
            if (!parseRigLine(p, p.rigs.back(), k, v))
                modlog::warn("mods: %s: mod.ini line %d: [rig] %s = %s: not understood (docs/rigged_characters.md)\n",
                             p.id.c_str(), lineNo, k.c_str(), v.c_str());
            continue;
        }
        if (section == "mod") {
            if (k == "name") p.name = v;
            else if (k == "author") p.author = v;
            else if (k == "version") p.version = v;
            else if (k == "description") p.description = v;
            else if (k == "mix_looks") p.mixLooks = lower(v) == "on" || lower(v) == "yes";   // zombielook
            else if (k == "whole_types") {
                std::string one;
                for (char ch : lower(v) + ",")
                    if (ch == ',') { if (!one.empty()) p.wholeTypes.push_back(one); one.clear(); }
                    else if (ch != ' ') one += ch;
            } else if (k == "crosshair") p.crosshair = v;   // h2front: its crosshair while it is On (docs/modding/crosshairs.md)
            else if (k == "blood") {   // (game/body_blood.h)
                if ((p.bodyBlood = parseBodyBlood(v)) < 0) modlog::warn("mods: %s: blood = %s: red or a colour #RRGGBB\n", p.id.c_str(), v.c_str());
            } else if (k == "franchise" || k == "series") {   // gallery3: the mod's franchise (the Gallery's HOTD2 section; a [character]'s own wins)
                std::string f;
                for (char ch : lower(v))
                    if (ch != ' ' && ch != '-' && ch != '_') f += ch;
                p.franchise = (f == "hotd1" || f == "hotd" || f == "thehouseofthedead") ? 1 : (f == "hotd2" || f == "thehouseofthedead2") ? 2 : 0;
            } else if (k == "models") {
                const std::string m = lower(v);
                p.targets = m == "pc" ? 1 : m == "arcade" ? 2 : 3;
            } else if (k == "type") {
                p.type = lower(v);
                if (p.type == "models" || p.type == "model") p.type = "textures";   // modelpacks: a model pack is a texture pack's kind
                // modkit: sounds / music / weapons / pack: the same kind (the folders it holds say what it changes)
                if (p.type == "sounds" || p.type == "music" || p.type == "weapons" || p.type == "pack") p.type = "textures";
                // (menu141, GitHub #83: splash: a splash screen mod, its splash.png / .jpg: docs/modding.md "Splash screens")
                if (p.type != "textures" && p.type != "ragdoll" && p.type != "rainbowblood" && p.type != "bighead" &&
                    p.type != "hermithead" && p.type != "hotd2effects" && p.type != "bodiesstay" && p.type != "splash" && p.type != "arena" && p.type != "character" && p.type != "scene")   // (charmaker; recap: a scripted scene)
                    modlog::warn("mods: %s: type = %s: textures, splash, arena, character, scene, ragdoll, rainbowblood, bighead, hermithead, hotd2effects or bodiesstay (docs/modding.md)\n",
                                 p.id.c_str(), v.c_str());
            } else if (k == "group") {   // (findModPacks groupExamples)
                p.group = v;
            } else if (k == "default") {
                const std::string m = lower(v);
                p.defaultOn = !(m == "off" || m == "0" || m == "no");
            } else if (k == "lighting" || k == "normals") {   // modelfit
                const int lv = k == "lighting" ? parseModLighting(v) : parseModNormals(v);
                if (lv >= 0) (k == "lighting" ? p.lighting : p.normals) = lv;
                else modlog::warn("mods: %s: %s = %s: %s (docs/modding/models.md)\n", p.id.c_str(), k.c_str(), v.c_str(),
                                  k == "lighting" ? "native, flat or source" : "file or face");
            } else if (k == "source_light") {   // srcbright
                if (!parseSourceLight(v, p.srcAmbient, p.srcDiffuse)) modlog::warn("mods: %s: source_light = %s: <ambient>,<diffuse>, each 0 to 2 (docs/modding/models.md)\n", p.id.c_str(), v.c_str());
            } else if (k == "brightness") {
                if ((p.brightness = parseBrightness(v)) < 0) modlog::warn("mods: %s: brightness = %s: a number from 0.1 to 4 (docs/modding/models.md)\n", p.id.c_str(), v.c_str());
            } else if (k == "scene_tint") {   // srclook
                if ((p.sceneTint = parseSceneTint(v)) < 0) modlog::warn("mods: %s: scene_tint = %s: a number from 0 to 1 (docs/modding/models.md)\n", p.id.c_str(), v.c_str());
            } else if (k == "depth") {
                const int dm = parseModDepth(v);
                if (dm >= -1) p.depth = dm;
                else modlog::warn("mods: %s: depth = %s: auto, sort or buffer (docs/modding.md)\n", p.id.c_str(), v.c_str());
            } else if (k == "format") {
                p.format = std::atoi(v.c_str());
                if (p.format < 1) p.format = 1;
                if (p.format > kModFormat)
                    modlog::warn("mods: %s: format = %d: this game version reads format %d (the mod may use things it does not know; they are skipped)\n", p.id.c_str(), p.format, kModFormat);
            } else if (!parseCompatKey(p, k, v)) {
                modlog::warn("mods: %s: mod.ini line %d: [mod] %s = %s: not a key this game version knows (ignored; docs/modding.md)\n", p.id.c_str(), lineNo, k.c_str(), v.c_str());
            }
        } else if (section == "font") {   // subfont: [font] subtitles = <file>
            if (k == "subtitles") {
                p.subtitleFont = importInsideDir(p.dir, v);
                std::error_code fec;
                if (p.subtitleFont.empty() || !fs::is_regular_file(fs::path(p.subtitleFont), fec))
                    modlog::warn("mods: %s: mod.ini line %d: [font] subtitles = %s: not a font file in the mod's folder (ignored)\n", p.id.c_str(), lineNo, v.c_str()), p.subtitleFont.clear();
            } else {
                modlog::warn("mods: %s: mod.ini line %d: [font] %s: not a key this game version knows (subtitles = <font file>)\n", p.id.c_str(), lineNo, k.c_str());
            }
        } else if (section == "settings") {
            ModSetting st;
            if (parseModSetting(k, v, st))
                p.settings.push_back(st);
            else
                modlog::warn("mods: %s: [settings] %s: <label> | <default> | <choice>, <choice> | <help>\n", p.id.c_str(), k.c_str());
        } else if (section == "recolour" || section == "recolor") {
            Recolour r;
            if (k == "blood") {
                if (parseRecolour(v, r) && r.op == Recolour::Tint)
                    p.bloodRgb = r.rgb[0] << 16 | r.rgb[1] << 8 | r.rgb[2];
                else
                    modlog::warn("mods: %s: blood = %s: a colour #RRGGBB\n", p.id.c_str(), v.c_str());
            } else if (parseRecolour(v, r)) {
                p.rules.push_back({k, r});
            } else {
                modlog::warn("mods: %s: [recolour] %s = %s: not tint / hue / multiply\n", p.id.c_str(), k.c_str(), v.c_str());
            }
        }
    }
    const fs::path tex = dp / "textures";
    std::map<std::string, std::string> shapes;   // bloodmask: arcade <id>-c1023.blood.png files (merged into pngs below)
    if (fs::is_directory(tex, ec))
        for (auto it = fs::recursive_directory_iterator(tex, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
            if (ec || !it->is_regular_file(ec) || lower(it->path().extension().string()) != ".png") continue;
            const std::string stem = lower(it->path().stem().string());
            if (std::string bid; true) {   // bloodmask: <id>-c1023.blood.png / p<page>.blood.png
                const BloodShapeKind bk = bloodShapeKind(stem, bid);
                if (bk == BloodShapeKind::Arcade || bk == BloodShapeKind::PcMask) {
                    (bk == BloodShapeKind::Arcade ? shapes : p.bloodMasks).emplace(bid, it->path().string());
                    continue;
                }
                if (bk == BloodShapeKind::Bad) {
                    modlog::warn("mods: %s: %s: a blood shape is <16 hex>-c1023.blood.png (arcade) or p<page>.blood.png (PC); the file is left out\n",
                                 p.id.c_str(), it->path().filename().string().c_str());
                    continue;
                }
            }
            const size_t us = stem.find_last_of('_');
            const std::string id = us == std::string::npos ? stem : stem.substr(us + 1);
            if (!validId(id)) {
                modlog::warn("mods: %s: %s: no texture ID at the end of the name (p<page> or 16 hex digits)\n",
                             p.id.c_str(), it->path().filename().string().c_str());
                continue;
            }
            p.pngs.emplace(normaliseId(id), it->path().string());
        }
    // bloodmask: a blood shape is the picture of its ID (a plain <id>-c1023.png beside it wins and the shape is left out); a PC
    // mask needs the page's own picture (p<page>.png) in this pack
    for (const auto& [id, file] : shapes) {
        if (p.pngs.count(id)) {
            modlog::warn("mods: %s: %s: the plain picture of %s is there too (the blood shape is left out)\n", p.id.c_str(),
                         fs::path(file).filename().string().c_str(), id.c_str());
            continue;
        }
        p.pngs.emplace(id, file);
        p.bloodShapes.insert(id);
    }
    for (auto it = p.bloodMasks.begin(); it != p.bloodMasks.end();) {
        if (!p.pngs.count(it->first)) {
            modlog::warn("mods: %s: %s: no picture of the page %s in this pack to mask (the file is left out)\n", p.id.c_str(),
                         fs::path(it->second).filename().string().c_str(), it->first.c_str());
            it = p.bloodMasks.erase(it);
        } else {
            ++it;
        }
    }
    // modelpacks: a [model] needs an id and a file (or game:<id>); a broken one is left out with a message
    std::set<std::string> named;  // the files [model] sections name (not also read by their file name below)
    for (auto it = p.modelRepls.begin(); it != p.modelRepls.end();) {
        const char* why = !it->id ? "no id = <object ID in hex>" : it->file.empty() && !it->gameId && it->frames.empty() ? "no file = <.obj / .gltf / .glb> or game:<object ID>" : nullptr;
        if (!why && !it->file.empty() && !fs::is_regular_file(fs::path(it->file), ec)) why = "its file is missing";
        // fxanim: a loop: a pattern (frameFile) with frame_count = 2 .. 240, every frame's file there
        std::string whyFrames;
        if (!why && (!it->frames.empty() || !it->overlay.empty())) {
            if (it->gameId) why = "frames / overlay with file = game:<id> (not supported)";
            for (const std::string* pat : {&it->frames, &it->overlay}) {
                if (why || !whyFrames.empty() || pat->empty()) continue;
                if (frameFile(*pat, 0).empty()) {
                    if (pat == &it->frames) whyFrames = "frames = needs a number in its file name (e.g. worms_%02d.glb)";
                    else if (!fs::is_regular_file(fs::path(*pat), ec)) whyFrames = "its overlay file is missing";
                    else named.insert(lower(fs::path(*pat).lexically_normal().string()));
                    continue;
                }
                if (it->frameCount < 2) { whyFrames = "frames / overlay patterns need frame_count = 2 .. 240"; continue; }
                for (int f = 0; f < it->frameCount && whyFrames.empty(); ++f) {
                    const std::string ff = frameFile(*pat, f);
                    if (!fs::is_regular_file(fs::path(ff), ec)) whyFrames = "frame " + std::to_string(f) + " is missing (" + fs::path(ff).filename().string() + ")";
                    else named.insert(lower(fs::path(ff).lexically_normal().string()));
                }
            }
        }
        if (!why && !whyFrames.empty()) why = whyFrames.c_str();
        if (why) {
            modlog::warn("mods: %s: mod.ini line %d: [model] left out: %s\n", p.id.c_str(), it->line, why);
            it = p.modelRepls.erase(it);
            continue;
        }
        if (!it->file.empty()) named.insert(lower(fs::path(it->file).lexically_normal().string()));
        ++it;
    }
    for (ModPack::ItemDef& it : p.items)
        std::erase_if(it.steps, [&](const std::string& f) { return !fs::is_regular_file(fs::path(f), ec); });
    p.items.erase(std::remove_if(p.items.begin(), p.items.end(), [&](const ModPack::ItemDef& it) {   // h2front
        if (!it.name.empty() && !it.file.empty() && fs::is_regular_file(fs::path(it.file), ec)) {
            named.insert(lower(fs::path(it.file).lexically_normal().string()));
            for (const std::string& f : it.steps) named.insert(lower(fs::path(f).lexically_normal().string()));
            return false;
        }
        modlog::warn("mods: %s: mod.ini line %d: [item] left out: it needs a name and a file that is there\n", p.id.c_str(), it.line);
        return true;
    }), p.items.end());
    auto nameAttach = [&](const ModAttach& a) {   // (fxanim: a loop's every frame file)
        if (a.frames < 2 || frameFile(a.second, 0).empty()) named.insert(lower(fs::path(a.second).lexically_normal().string()));
        else
            for (int f = 0; f < a.frames; ++f) named.insert(lower(fs::path(frameFile(a.second, f)).lexically_normal().string()));
    };
    // rigchars: a [character] needs a name and its rig file (which then replaces no one by its file name in rig\)
    for (auto it = p.chars.begin(); it != p.chars.end();) {
        const char* why = it->name.empty() ? "no name =" : it->rig.empty() ? "no rig = <.gltf / .glb>"
                          : !fs::is_regular_file(fs::path(it->rig), ec) ? "its rig file is missing" : nullptr;
        if (why) {
            modlog::warn("mods: %s: mod.ini line %d: [character] left out: %s\n", p.id.c_str(), it->line, why);
            it = p.chars.erase(it);
            continue;
        }
        named.insert(lower(fs::path(it->rig).lexically_normal().string()));
        for (const auto& a : it->opt.attach) nameAttach(a);   // (attach.<bone> = parts\wings.glb)
        ++it;
    }
    // rigswap: a [rig] needs a file; rig\<name>.glb / .gltf without one: a rig replacing <name> (its file name)
    for (auto it = p.rigs.begin(); it != p.rigs.end();) {
        const char* why = it->file.empty() ? "no file = <.gltf / .glb>" : !fs::is_regular_file(fs::path(it->file), ec) ? "its file is missing" : nullptr;
        if (why) {
            modlog::warn("mods: %s: mod.ini line %d: [rig] left out: %s\n", p.id.c_str(), it->line, why);
            it = p.rigs.erase(it);
            continue;
        }
        named.insert(lower(fs::path(it->file).lexically_normal().string()));
        for (const auto& a : it->attach) nameAttach(a);
        if (it->replaces.empty()) it->replaces = {lower(fs::path(it->file).stem().string())};   // (no replaces =: the file's name)
        ++it;
    }
    if (const fs::path rd = dp / "rig"; fs::is_directory(rd, ec))
        for (const auto& f : fs::directory_iterator(rd, ec)) {
            const std::string ext = lower(f.path().extension().string());
            if (!f.is_regular_file(ec) || (ext != ".glb" && ext != ".gltf")) continue;
            if (named.count(lower(f.path().lexically_normal().string()))) continue;
            ModPack::RigRepl r;
            r.file = f.path().string();
            r.replaces = {lower(f.path().stem().string())};
            p.rigs.push_back(r);
        }
    // custom models: models\<label>_o<object ID in hex>.obj (with its .mtl and PNGs)
    const fs::path mdl = dp / "models";
    if (fs::is_directory(mdl, ec) && p.type != "scene")   // (recap: a scene's models\ are its own files: docs/modding/scenes.md)
        for (auto it = fs::recursive_directory_iterator(mdl, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
            if (ec || !it->is_regular_file(ec)) continue;
            const std::string mext = lower(it->path().extension().string());   // modkit: .gltf / .glb by their names too
            if (mext != ".obj" && mext != ".gltf" && mext != ".glb") continue;
            if (named.count(lower(it->path().lexically_normal().string()))) continue;
            const std::string stem = lower(it->path().stem().string());
            const size_t us = stem.find_last_of('_');
            const std::string id = us == std::string::npos ? stem : stem.substr(us + 1);
            char* end = nullptr;
            const unsigned long v = id.size() > 1 && id[0] == 'o' ? std::strtoul(id.c_str() + 1, &end, 16) : 0;
            if (!end || *end || v == 0) {
                modlog::warn("mods: %s: %s: no object ID at the end of the name (o<hex>, e.g. fountain_o0a23.obj)\n",
                             p.id.c_str(), it->path().filename().string().c_str());
                continue;
            }
            p.objs.emplace(uint32_t(v), it->path().string());
        }
    // modkit: what the folders hold (the Mods page's tags): sounds\ / music\ files, weapons\weapons.ini
    auto countFiles = [&](const char* sub, std::initializer_list<const char*> exts) {
        int n = 0;
        const fs::path f = dp / sub;
        if (fs::is_directory(f, ec))
            for (auto it = fs::recursive_directory_iterator(f, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
                if (ec || !it->is_regular_file(ec)) continue;
                const std::string e = lower(it->path().extension().string());
                for (const char* x : exts) n += e == x;
            }
        return n;
    };
    p.nSounds = countFiles("sounds", {".wav", ".ogg", ".remap"});
    p.nSongs = countFiles("music", {".wav", ".ogg", ".mp3", ".remap"});
    p.hasWeapons = fs::is_directory(dp / "weapons", ec);
    p.hasHud = fs::is_directory(dp / "hud", ec);
    {   // modsfolder: what the game does not use in this folder is said in the mods log, never silently left (a modder sees why)
        auto known = [&](const fs::directory_entry& e) {
            const std::string n = lower(e.path().filename().string()), ext = lower(e.path().extension().string());
            if (e.is_directory(ec)) {   // (a folder holding a file a mod.ini key names, e.g. attach.<bone> = parts\wings.glb, is used)
                const std::string d = lower(e.path().lexically_normal().generic_string()) + "/";
                for (const std::string& nm : named) {
                    std::string g = nm;
                    std::replace(g.begin(), g.end(), '\\', '/');
                    if (g.rfind(d, 0) == 0) return true;
                }
            }
            if (e.is_directory(ec)) return p.type == "scene" || n == "textures" || n == "models" || n == "sounds" || n == "music" || n == "weapons" || n == "subtitles" || n == "hud" || n == "rig" || n == "fonts" || n == "jukebox" || n == "crosshairs" || n == "cards";   // (rigswap: rig\; recap: a scene's folders are its own; launchqa #L4: a music mod's jukebox\, game/jukebox.cpp)
            if (named.count(lower(e.path().lexically_normal().string()))) return true;   // (a file a [model] / [rig] names)
            return n == "mod.ini" || ext == ".ini" || ext == ".md" || ext == ".txt" || ext == ".url" || n.rfind("splash.", 0) == 0 ||
                   n.rfind("preview.", 0) == 0 || n.rfind("icon.", 0) == 0 || n.rfind("license", 0) == 0;
        };
        for (const auto& e : fs::directory_iterator(dp, ec))
            if (!known(e))
                modlog::warn("mods: %s: %s: not something this game version uses (ignored; folders: textures, models, sounds, music, weapons, subtitles, hud, cards, rig)\n",
                             p.id.c_str(), e.path().filename().string().c_str());
        for (const char* sub : {"textures", "sounds", "music"}) {   // (a file of a kind the folder never holds)
            const fs::path f = dp / sub;
            if (!fs::is_directory(f, ec)) continue;
            for (auto it = fs::recursive_directory_iterator(f, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
                if (ec || !it->is_regular_file(ec)) continue;
                const std::string e = lower(it->path().extension().string());
                const bool ok = sub[0] == 't' ? e == ".png" : e == ".wav" || e == ".ogg" || e == ".remap" || (sub[0] == 'm' && e == ".mp3") ||
                                (sub[0] == 's' && e == ".txt");   // civvoices: a voice's caption beside it
                if (!ok)
                    modlog::warn("mods: %s: %s: not a file this folder uses (%s; ignored)\n", p.id.c_str(), it->path().string().c_str(),
                                 sub[0] == 't' ? ".png" : sub[0] == 's' ? ".wav, .ogg, .remap" : ".wav, .ogg, .mp3, .remap");
            }
        }
    }
    found.emplace(lower(p.id), std::move(p));
}

// modsfolder: mods\packs\<pack>\: a pack of mods (docs/modding.md "Mod packs"). The pack has the same category folders inside as mods\
// (textures\<mod>\, models\<mod>\ ...) and an optional pack.ini ([pack] name, author, version, description, format, default,
// order = <mod>, <mod> ...). The pack is one entry (type "pack") that switches its members as a unit; each member is a mod of its own,
// id "<pack>/<mod>", found after the pack in the pack's own order (pack.ini's order first, then category by category, by name)
void scanPackFolders(const fs::path& packsDir, std::map<std::string, ModPack>& found)
{
    std::error_code ec;
    std::vector<fs::path> dirs;
    for (const auto& pd : fs::directory_iterator(packsDir, ec)) {
        if (pd.is_directory(ec)) dirs.push_back(pd.path());
        else if (lower(pd.path().filename().string()).rfind("readme", 0) != 0)
            modlog::warn("mods: %s: %s: a file straight in packs\\ (a pack is a folder): ignored\n", pd.path().filename().string().c_str(),
                         pd.path().string().c_str());
    }
    std::sort(dirs.begin(), dirs.end());
    for (const fs::path& dp : dirs) {
        ModPack pk;
        pk.id = dp.filename().string();
        pk.name = pk.id;
        pk.dir = dp.string();
        pk.type = "pack";
        pk.category = "packs";
        if (found.count(lower(pk.id))) continue;
        pk.preview = previewOf(dp);
        std::vector<std::string> order;
        struct RawChoice {
            std::string name, label;
            std::vector<std::string> options, names;   // names: labels = (the shown names, in the options' order)
            std::string def;
        };
        std::vector<RawChoice> rawChoices;
        std::vector<std::pair<std::string, std::vector<std::pair<std::string, std::string>>>> rawParts;   // [part.<name>]
        std::ifstream ini(dp / "pack.ini");
        pk.hasIni = bool(ini);
        std::string line, section = "pack";
        int lineNo = 0;
        while (std::getline(ini, line)) {
            ++lineNo;
            for (const char* c : {" ;", "\t;"})
                if (const size_t sc = line.find(c); sc != std::string::npos) line.resize(sc);
            line = trim(line);
            if (line.empty() || line[0] == ';' || line[0] == '#') continue;
            if (line[0] == '[') {
                section = lower(trim(line.substr(1, line.find(']') - 1)));
                continue;
            }
            const size_t eq = line.find('=');
            if (eq == std::string::npos) {
                modlog::warn("mods: %s: pack.ini line %d: not a key = value line (ignored)\n", pk.id.c_str(), lineNo);
                continue;
            }
            const std::string k = lower(trim(line.substr(0, eq))), v = trim(line.substr(eq + 1));
            if (section.rfind("choice.", 0) == 0) {   // [choice.<name>]: a group of alternative members (docs/modding.md "Choices")
                const std::string cn = section.substr(7);
                auto it = std::find_if(rawChoices.begin(), rawChoices.end(), [&](const RawChoice& r) { return r.name == cn; });
                if (it == rawChoices.end()) {
                    rawChoices.push_back({cn, cn, {}, {}, ""});
                    it = rawChoices.end() - 1;
                }
                if (k == "label") it->label = v;
                else if (k == "default") it->def = v;
                else if (k == "options") {
                    std::stringstream ss(v);
                    std::string o;
                    while (std::getline(ss, o, ',')) {
                        o = trim(o);
                        if (!o.empty()) it->options.push_back(o);
                    }
                } else if (k == "labels") {   // bossopt: the shown name of each option, in order (translated by the language files)
                    std::stringstream ss(v);
                    std::string o;
                    while (std::getline(ss, o, ',')) it->names.push_back(trim(o));
                } else {
                    modlog::warn("mods: %s: pack.ini line %d: [choice.%s] %s: not a key this game version knows (label, options, labels, default)\n", pk.id.c_str(),
                                 lineNo, cn.c_str(), k.c_str());
                }
                continue;
            }
            if (section.rfind("part.", 0) == 0) {   // (game/pack_page.h)
                auto it = std::find_if(rawParts.begin(), rawParts.end(), [&](const auto& r) { return r.first == section; });
                if (it == rawParts.end()) rawParts.push_back({section, {}}), it = rawParts.end() - 1;
                if (k == "label" || k == "about" || k == "members" || k == "choices" || k == "blood" || k == "rainbow" || k == "preview" || k.rfind("preview.", 0) == 0)
                    it->second.push_back({k, v});
                else
                    modlog::warn("mods: %s: pack.ini line %d: [%s] %s: not a key this game version knows (label, about, members, choices, blood, rainbow, preview)\n",
                                 pk.id.c_str(), lineNo, section.c_str(), k.c_str());
                continue;
            }
            if (section == "blood.creature" || section == "blood.player") {   // (game/pack_blood.h)
                ModPack::BloodSet& b = pk.blood[section == "blood.player" ? 1 : 0];
                const std::string lv = lower(v);
                if (k == "default" || k == "optional") {
                    const std::string hex = !v.empty() && v[0] == '#' ? v.substr(1) : v;
                    if (hex.size() == 6 && hex.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos) {
                        b.rgb[k == "optional" ? 1 : 0] = uint32_t(std::strtoul(hex.c_str(), nullptr, 16));
                        b.have = true;
                    } else
                        modlog::warn("mods: %s: pack.ini line %d: [%s] %s = %s: a color is #RRGGBB (ignored)\n", pk.id.c_str(), lineNo,
                                     section.c_str(), k.c_str(), v.c_str());
                } else if (k == "labels") {
                    std::stringstream ss(v);
                    std::string o;
                    for (int i = 0; i < 2 && std::getline(ss, o, ','); ++i)
                        if (!trim(o).empty()) b.label[i] = trim(o);
                } else if (k == "start")
                    b.start = lv == "optional" ? 1 : lv == "custom" ? 2 : 0;
                else
                    modlog::warn("mods: %s: pack.ini line %d: [%s] %s: not a key this game version knows (default, optional, labels, start)\n",
                                 pk.id.c_str(), lineNo, section.c_str(), k.c_str());
                continue;
            }
            if (section == "uses") {   // packuses: the game's own mods it switches / sets (checked by findMods)
                pk.uses.push_back({k, v});
                continue;
            }
            if (section != "pack" && section != "mod") continue;
            if (k == "name") pk.name = v;
            else if (k == "author") pk.author = v;
            else if (k == "version") pk.version = v;
            else if (k == "description") pk.description = v;
            else if (k == "default") {
                const std::string m = lower(v);
                pk.defaultOn = !(m == "off" || m == "0" || m == "no");
            } else if (k == "format") {
                pk.format = std::max(1, std::atoi(v.c_str()));
                if (pk.format > kModFormat)
                    modlog::warn("mods: %s: pack.ini format = %d: this game version reads format %d (what is newer is skipped)\n", pk.id.c_str(),
                                 pk.format, kModFormat);
            } else if (k == "order") {
                std::stringstream ss(v);
                std::string it;
                while (std::getline(ss, it, ',')) {
                    it = trim(it);
                    if (!it.empty()) order.push_back(it);
                }
            } else if (k == "boss_players") {   // h2play
                std::stringstream ss(v);
                for (std::string it; std::getline(ss, it, ',');) pk.bossPlayers.push_back(trim(it));
            } else if (!parseCompatKey(pk, k, v)) {
                modlog::warn("mods: %s: pack.ini line %d: %s = %s: not a key this game version knows (ignored)\n", pk.id.c_str(), lineNo, k.c_str(), v.c_str());
            }
        }
        for (const auto& e : fs::directory_iterator(dp, ec)) {   // what is in the pack that is not a category
            const std::string n = lower(e.path().filename().string());
            bool cat = false;
            for (const ModCategory& c : modCategories()) cat |= n == c.folder && e.is_directory(ec);
            if (!cat && n != "pack.ini" && n != "preview.png" && n.rfind("readme", 0) != 0)   // (modsui: its picture)
                modlog::warn("mods: %s: %s: not a category folder of a pack (textures, models, sounds, music, weapons, hud, maps, characters, gameplay): ignored\n",
                             pk.id.c_str(), e.path().filename().string().c_str());
        }
        std::vector<std::string> ids;
        for (const ModCategory& c : modCategories()) {
            std::vector<fs::path> mods;
            for (const auto& e : fs::directory_iterator(dp, ec))
                if (lower(e.path().filename().string()) == c.folder && e.is_directory(ec))
                    for (const auto& m : fs::directory_iterator(e.path(), ec))
                        if (m.is_directory(ec)) mods.push_back(m.path());
            std::sort(mods.begin(), mods.end());
            for (const fs::path& m : mods) {
                const std::string id = pk.id + "/" + m.filename().string();
                const bool had = found.count(lower(id)) != 0;
                scanPack(m, c.type, c.folder, c.type.empty(), found, pk.id);
                if (!had && found.count(lower(id))) {
                    ids.push_back(id);
                    found[lower(id)].parentName = pk.name;
                }
            }
        }
        std::vector<std::string> sorted;   // pack.ini's order first (a name or the whole id), the rest as found
        for (const std::string& o : order)
            for (const std::string& id : ids)
                if ((lower(id) == lower(o) || lower(id) == lower(pk.id + "/" + o)) && std::find(sorted.begin(), sorted.end(), id) == sorted.end())
                    sorted.push_back(id);
        for (const std::string& id : ids)
            if (std::find(sorted.begin(), sorted.end(), id) == sorted.end()) sorted.push_back(id);
        // the choice groups: options resolved to members (a name or the whole id), each group of two or more
        for (const RawChoice& rc : rawChoices) {
            ModPack::Choice ch;
            ch.key = "choice." + rc.name;
            ch.label = rc.label;
            // bossopt: the option "none" = no member of the group on (the game's own, e.g. HOTD1's model); its id is ""
            auto isNone = [](const std::string& t) { return lower(t) == "none"; };
            auto resolve = [&](const std::string& t) -> std::string {
                for (const std::string& id : sorted)
                    if (lower(id) == lower(t) || lower(id) == lower(pk.id + "/" + t)) return id;
                return {};
            };
            std::vector<std::string> shown;   // (labels =, matched to the options kept)
            for (size_t oi = 0; oi < rc.options.size(); ++oi) {
                const std::string& o = rc.options[oi];
                const std::string label = oi < rc.names.size() ? rc.names[oi] : std::string();
                if (isNone(o)) {
                    if (std::find(ch.optionIds.begin(), ch.optionIds.end(), std::string()) == ch.optionIds.end()) {
                        ch.optionIds.push_back({});
                        shown.push_back(label.empty() ? "Off" : label);
                    }
                    continue;
                }
                const std::string id = resolve(o);
                if (id.empty())
                    modlog::warn("mods: %s: pack.ini [choice.%s]: option %s is not a mod of this pack (left out)\n", pk.id.c_str(), rc.name.c_str(), o.c_str());
                else if (std::find(ch.optionIds.begin(), ch.optionIds.end(), id) == ch.optionIds.end()) {
                    ch.optionIds.push_back(id);
                    shown.push_back(label);
                }
            }
            if (!rc.names.empty() && rc.names.size() != rc.options.size())
                modlog::warn("mods: %s: pack.ini [choice.%s]: labels = has %d names for %d options (the rest show their mod's name)\n", pk.id.c_str(),
                             rc.name.c_str(), int(rc.names.size()), int(rc.options.size()));
            if (ch.optionIds.size() < 2) {
                modlog::warn("mods: %s: pack.ini [choice.%s]: needs two or more options that are mods of this pack (the group is not used)\n", pk.id.c_str(), rc.name.c_str());
                continue;
            }
            bool taken = false;   // (a member in two groups: the first group keeps it)
            for (const ModPack::Choice& other : pk.choices)
                for (const std::string& id : ch.optionIds)   // (none is in every group that has it: not a member)
                    taken |= !id.empty() && std::find(other.optionIds.begin(), other.optionIds.end(), id) != other.optionIds.end();
            if (taken) {
                modlog::warn("mods: %s: pack.ini [choice.%s]: a mod is in another group already (the group is not used)\n", pk.id.c_str(), rc.name.c_str());
                continue;
            }
            const bool defNone = isNone(rc.def) && std::find(ch.optionIds.begin(), ch.optionIds.end(), std::string()) != ch.optionIds.end();
            ch.defId = defNone ? std::string() : resolve(rc.def).empty() ? ch.optionIds[0] : resolve(rc.def);
            if (!rc.def.empty() && !defNone && resolve(rc.def).empty())
                modlog::warn("mods: %s: pack.ini [choice.%s]: default = %s is not one of the options (the first is used)\n", pk.id.c_str(), rc.name.c_str(), rc.def.c_str());
            for (size_t oi = 0; oi < ch.optionIds.size(); ++oi) {   // the names shown: labels =, else the mod's name (a name twice: its id)
                const std::string& id = ch.optionIds[oi];
                std::string nm = !shown[oi].empty() ? shown[oi] : found.count(lower(id)) ? found.at(lower(id)).name : id;
                if (std::find(ch.optionNames.begin(), ch.optionNames.end(), nm) != ch.optionNames.end()) nm = id.empty() ? "none" : id;
                ch.optionNames.push_back(nm);
            }
            ModSetting st;
            st.key = ch.key;
            st.label = ch.label;
            st.help = ch.label + ": one of these is on, the others of the group are off";
            st.choices = ch.optionNames;
            for (size_t i = 0; i < ch.optionIds.size(); ++i)
                if (ch.optionIds[i] == ch.defId) st.def = ch.optionNames[i];
            pk.settings.push_back(st);
            pk.choices.push_back(std::move(ch));
        }
        for (const auto& [name, keys] : rawParts) {   // [part.<name>]: the lines of the pack's options page
            ModPack::PagePart pp;
            pp.label = name.substr(5);
            for (const auto& [k, v] : keys) {
                if (k == "label") pp.label = v;
                else if (k == "about") pp.about = v;
                else if (k == "blood") pp.blood = lower(v) == "yes" || lower(v) == "on";
                else if (k == "rainbow") pp.rainbow = lower(v) == "yes" || lower(v) == "on";
                else if (k == "preview") pp.preview = v;
                else if (k.rfind("preview.", 0) == 0) pp.choicePreview["choice." + k.substr(8)] = v;
                else {
                    std::stringstream ss(v);
                    for (std::string it; std::getline(ss, it, ',');) {
                        it = trim(it);
                        if (it.empty()) continue;
                        if (k == "choices") {
                            const std::string key = "choice." + lower(it);
                            if (std::any_of(pk.choices.begin(), pk.choices.end(), [&](const ModPack::Choice& c) { return c.key == key; })) pp.choices.push_back(key);
                        } else {
                            std::string id = it;   // (a member of the pack, else one of the game's own mods it uses)
                            for (const std::string& m : sorted)
                                if (lower(m) == lower(it) || lower(m) == lower(pk.id + "/" + it)) id = m;
                            pp.members.push_back(id);
                        }
                    }
                }
            }
            pk.pageParts.push_back(std::move(pp));
        }
        pk.members = sorted;
        found.emplace(lower(pk.id), std::move(pk));
    }
}

// every mod folder of one root. A plain root (data\mods, the settings folder's mods\, --mods-dir): each folder is a mod.
// A categorized root (the game folder's mods\): the folders inside each category folder, the category giving the type
// when there is no mod.ini; a folder straight in mods\ is a mod only with a mod.ini
void scanRoot(const ModRoot& root, std::map<std::string, ModPack>& found)
{
    std::error_code ec;
    if (!fs::is_directory(root.path, ec)) return;
    for (const auto& d : fs::directory_iterator(root.path, ec)) {
        if (!d.is_directory(ec)) {
            const std::string fn = lower(d.path().filename().string());
            if (root.categorized && fn.rfind("readme", 0) != 0 && fn[0] != '.')
                modlog::warn("mods: %s: a file straight in the mods folder (mods go in a folder inside a category folder): ignored\n", d.path().filename().string().c_str());
            continue;
        }
        if (!root.categorized) {
            scanPack(d.path(), "textures", "", false, found);
            continue;
        }
        const std::string name = lower(d.path().filename().string());
        if (name == "packs") {
            scanPackFolders(d.path(), found);
            continue;
        }
        const ModCategory* cat = nullptr;
        for (const ModCategory& c : modCategories())
            if (name == c.folder) cat = &c;
        if (!cat) {
            if (fs::is_regular_file(d.path() / "mod.ini", ec)) {
                scanPack(d.path(), "textures", "", true, found);   // (a mod dropped straight into mods\: it says what it is itself)
            } else {
                modlog::warn("mods: %s: %s: not a mods category (textures, models, sounds, music, weapons, hud, maps, characters, gameplay) and no mod.ini: skipped\n",
                             d.path().filename().string().c_str(), d.path().string().c_str());
            }
            continue;
        }
        for (const auto& m : fs::directory_iterator(d.path(), ec)) {
            if (m.is_directory(ec)) scanPack(m.path(), cat->type, cat->folder, cat->type.empty(), found);
            else if (lower(m.path().filename().string()).rfind("readme", 0) != 0)
                modlog::warn("mods: %s: %s: a file straight in a category folder (a mod is a folder in it): ignored\n", m.path().filename().string().c_str(), m.path().string().c_str());
        }
    }
}
} // namespace

const std::vector<ModCategory>& modCategories()
{
    static const std::vector<ModCategory> v = {
        {"textures", "textures", "texture packs: pictures that replace the game's (a folder of PNGs named by texture ID)"},
        {"models", "textures", "model packs: your own 3D models in place of the game's (OBJ, glTF or GLB); rig\\<character>.glb: a rigged character (docs/rigged_characters.md, Highly Experimental)"},
        {"sounds", "textures", "sound mods: your sounds in place of the game's (WAV or OGG)"},
        {"music", "textures", "music mods: your songs in place of the CD tracks (OGG, MP3 or WAV)"},
        {"weapons", "textures", "weapon mods: changed weapons for Horde and Survival (weapons.ini and their sounds)"},
        {"hud", "textures", "HUD mods: your own pictures for the HUD (hud\\<label>_<id>.png and hud.ini: docs/modding.md \"Custom HUDs\")"},
        {"maps", "arena", "maps: custom Survival arenas"},
        {"characters", "character", "characters: Character Creator characters (.ini files) to play as"},
        {"gameplay", "", "gameplay mods: mods that change how the game plays or looks (they need a mod.ini)"}};
    return v;
}

void ensureModsFolders(const std::string& modsDir)
{
    std::error_code ec;
    fs::create_directories(modsDir, ec);
    for (const ModCategory& c : modCategories()) fs::create_directories(fs::path(modsDir) / c.folder, ec);
    fs::create_directories(fs::path(modsDir) / "packs", ec);
}

// the example mods as one entry of the Mods page (user 2026-12-28 "put them all together in one pack they take up too much
// space"): the mods named example* whose mod.ini says "group = <name>" become the members of a pack of that name. Their folders
// and ids stay (docs/modding: --mod example-model, the folder to copy); a copy under another name is a mod of its own again.
// The pack is Off until one of them is On (menu_pages.cpp modOrder), so one switch turns an example on
static void groupExamples(std::map<std::string, ModPack>& found)
{
    std::map<std::string, std::vector<std::string>> groups;
    for (const auto& [key, p] : found)
        if (p.parent.empty() && !p.group.empty() && key.rfind("example", 0) == 0) groups[p.group].push_back(key);
    for (const auto& [name, keys] : groups) {
        ModPack pk;
        for (char c : lower(name)) pk.id += std::isalnum(static_cast<unsigned char>(c)) ? c : '-';
        if (keys.size() < 2 || found.count(pk.id)) continue;
        pk.name = name;
        pk.type = "pack";
        pk.category = "packs";
        pk.author = "ReWrithe";
        pk.version = "1";
        pk.description = "One example of each kind of mod, to try and to copy for your own (docs\\modding.md)";
        pk.defaultOn = false;
        for (const std::string& k : keys) {
            ModPack& m = found[k];
            m.parent = pk.id, m.parentName = name;
            pk.members.push_back(m.id);
        }
        found.emplace(pk.id, std::move(pk));
    }
}

std::vector<ModPack> findModPacks(const std::vector<ModRoot>& roots)
{
    std::map<std::string, ModPack> found;
    for (const ModRoot& root : roots) scanRoot(root, found);
    groupExamples(found);
    std::vector<ModPack> out;
    for (auto& [k, p] : found) out.push_back(std::move(p));
    return out;
}

std::vector<ModPack> findModPacks(const std::vector<std::string>& roots)
{
    std::vector<ModRoot> r;
    for (const std::string& s : roots) r.push_back({s, false});
    return findModPacks(r);
}

void TexturePacks::setActive(std::vector<ModPack> packs)
{
    std::lock_guard<std::mutex> lk(mu_);
    active_ = std::move(packs);
    ++generation_;
    cache_.clear();
}

void TexturePacks::forgetPictures() const
{
    std::lock_guard<std::mutex> lk(mu_);
    cache_.clear();
}

int TexturePacks::bloodRgb() const
{
    for (const ModPack& p : active_)
        if (p.bloodRgb >= 0) return p.bloodRgb;
    return -1;
}

std::shared_ptr<const ReplImage> TexturePacks::load(const std::string& file) const
{
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (auto it = cache_.find(file); it != cache_.end()) return it->second;
    }
    auto img = std::make_shared<ReplImage>();
    std::string err;
    modlog::AssetScope scope(file);
    if (!readPngRgba(file, img->width, img->height, img->rgba, err)) {
        modlog::warn("mods: %s (the game's own picture is used)\n", err.c_str());
        img.reset();
    } else {
        while (img->width > 2048 || img->height > 2048) {   // the atlas holds up to 2048 x 2048: halved (box filter)
            const int w = std::max(img->width / 2, 1), h = std::max(img->height / 2, 1);
            std::vector<uint8_t> o(size_t(w) * size_t(h) * 4);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    for (int c = 0; c < 4; ++c) {
                        int s = 0;
                        for (int k = 0; k < 4; ++k) {
                            const int sx = std::min(x * 2 + (k & 1), img->width - 1), sy = std::min(y * 2 + (k >> 1), img->height - 1);
                            s += img->rgba[(size_t(sy) * size_t(img->width) + size_t(sx)) * 4 + size_t(c)];
                        }
                        o[(size_t(y) * size_t(w) + size_t(x)) * 4 + size_t(c)] = uint8_t(s / 4);
                    }
            img->width = w, img->height = h, img->rgba.swap(o);
        }
    }
    std::lock_guard<std::mutex> lk(mu_);
    cache_[file] = img;
    return img;
}

StageReplacements TexturePacks::build(const StageData& stage) const
{
    StageReplacements r;
    if (active_.empty()) return r;
    const int bit = stage.source == Source::PC ? 1 : 2;
    bool any = false;
    for (const ModPack& p : active_)
        any |= ((p.targets & bit) && (!p.pngs.empty() || !p.rules.empty() || !p.objs.empty() || !p.modelRepls.empty())) || !p.rigs.empty() || !p.chars.empty();
    if (!any) return r;
    r.sets.resize(stage.textureSets.size());
    std::map<const ReplImage*, uint32_t> index;
    auto add = [&](const std::shared_ptr<const ReplImage>& img) {
        auto [it, fresh] = index.emplace(img.get(), uint32_t(r.images.size()));
        if (fresh) r.images.push_back(img);
        return it->second;
    };
    size_t fromPng = 0, fromRules = 0, unchanged = 0, bloodShapes = 0;
    // the picture for texture `e` under ID `id`: the first pack's PNG, then every matching recolour rule over it (or over
    // the original's colours); null = none (the original stays)
    std::map<std::string, std::shared_ptr<const ReplImage>> generated;   // ID -> recoloured picture (one per ID)
    const ModPack* from = nullptr;   // depthopt: the pack whose picture / rule the last resolve took (its depth =)
    auto resolve = [&](const TexEntry& e, const std::string& id) -> std::shared_ptr<const ReplImage> {
        std::shared_ptr<const ReplImage> img;
        from = nullptr;
        for (const ModPack& p : active_) {
            if (!(p.targets & bit)) continue;
            if (auto f = p.pngs.find(id); f != p.pngs.end()) {
                img = load(f->second);
                if (img) { from = &p; break; }
            }
        }
        // the recolour rules of every active pack (the lowest priority first, so the first pack's rule ends on top)
        std::vector<const Recolour*> ops;
        const std::string full = e.label + "_" + id;
        for (auto p = active_.rbegin(); p != active_.rend(); ++p) {
            if (!(p->targets & bit)) continue;
            for (const ModPack::Rule& rule : p->rules)
                if (glob(rule.pattern.c_str(), full.c_str()) || glob(rule.pattern.c_str(), id.c_str())) {
                    ops.push_back(&rule.op);
                    if (!img) from = &*p;   // (the last one here: the highest priority)
                }
        }
        if (ops.empty()) return img;
        if (auto g = generated.find(id); g != generated.end()) return g->second;
        auto out = std::make_shared<ReplImage>();
        if (img) *out = *img;
        else if (!textureRgba(stage, e, *out)) out.reset();
        if (out)
            for (const Recolour* op : ops) recolourRgba(out->rgba.data(), out->rgba.size() / 4, *op);
        generated[id] = out;
        return out;
    };
    // arcade: the original's colours under this ID (what the export wrote): the shader matches the picture's brightness
    // to the game's own colour of the pixel through it. A picture equal to it is the original: left out
    std::map<std::string, std::shared_ptr<const ReplImage>> refs;
    std::map<std::string, std::vector<const TexEntry*>> idEntries;   // texture ID -> every (set, rectangle) with its texels
    std::map<uint32_t, int> texDepth;   // depthopt: shader key -> the depth mode its picture's pack sets (depth = sort / buffer)
    auto place = [&](const TexEntry& e, const std::string& id, uint32_t key) {
        std::shared_ptr<const ReplImage> img = resolve(e, id);
        if (!img) return false;
        // bloodmask: the picture is a blood shape (<id>-c1023.blood.png): drawn as the game's blood colour times its brightness
        const bool bloodShape = stage.source == Source::Arcade && from && from->bloodShapes.count(id) != 0;
        const ModPack* pngFrom = from;   // (the pack of the picture: its PC blood mask)
        uint32_t ref = StageReplacements::kNoRef;
        bool additive = false;
        if (stage.source == Source::Arcade) {
            // which palette entry the picture was exported in: a texture drawn in several polygon colours was written in
            // the one its export saw most (which can differ from this stage's); the candidate whose colours lie closest
            // to the picture (on a 16 x 16 grid of samples) is taken. Recoloured pictures and -c<entry> ones: their own
            // candidates: (set, palette entry) of every rectangle drawn with these texels in this stage (the export may
            // have written it from another set: the same entry has other colours in another texture area)
            std::vector<TexEntry> cand;
            auto addCand = [&](const TexEntry& src, uint16_t pal, uint8_t luma) {
                for (const TexEntry& c : cand)
                    if (c.set == src.set && c.palette == pal) return;
                TexEntry et = src;
                et.palette = pal;
                et.lumaBase = luma;
                cand.push_back(et);
            };
            addCand(e, e.palette, e.lumaBase);
            if (!generated.count(id) && id.find("-c") == std::string::npos)
                for (const TexEntry* o : idEntries[id])
                    for (const auto& [pal, luma] : o->palettes) addCand(*o, pal, luma);
            std::shared_ptr<const ReplImage> rf;
            double best = 1e300;
            for (const TexEntry& et : cand) {
                auto& slot = refs[id + "/" + std::to_string(et.set) + "/" + std::to_string(et.palette)];
                if (!slot) {
                    auto t = std::make_shared<ReplImage>();
                    if (!textureRgba(stage, et, *t)) continue;
                    slot = t;
                }
                double d = 0;
                for (int j = 0; j < 16; ++j)
                    for (int i = 0; i < 16; ++i) {
                        const uint8_t* a = &slot->rgba[(size_t(j * slot->height / 16) * size_t(slot->width) + size_t(i * slot->width / 16)) * 4];
                        const uint8_t* b = &img->rgba[(size_t(j * img->height / 16) * size_t(img->width) + size_t(i * img->width / 16)) * 4];
                        for (int c = 0; c < 3; ++c) {
                            if (!bloodShape) d += std::abs(int(a[c]) - int(b[c]));
                        }
                        if (bloodShape) d += 3.0 * std::abs((0.299 * a[0] + 0.587 * a[1] + 0.114 * a[2]) - (0.299 * b[0] + 0.587 * b[1] + 0.114 * b[2]));
                    }
                if (d < best) best = d, rf = slot;
            }
            static const bool keepSame = std::getenv("HOTD_MODS_KEEP_SAME") != nullptr;   // testing: the shader path on an unchanged export
            if (!keepSame && !bloodShape && rf && rf->width == img->width && rf->height == img->height && (rf->rgba == img->rgba || best / (16.0 * 16.0 * 3.0) < 1.0)) {
                ++unchanged;
                return false;
            }
            if (rf) ref = add(rf);
            // close to the reference (the export's palette entry found here): the change is added to the game's own colour
            // (every polygon colour kept); else (repainted, or exported in another chapter's colours) the picture's colours
            // at the game's brightness
            additive = rf && !bloodShape && best / (16.0 * 16.0 * 3.0) < 6.0;
        }
        (generated.count(id) ? fromRules : fromPng)++;
        // bloodmask (PC): the page's blood mask picture rides in the reference slot (the shader tints the page's blood texels)
        bool pcMask = false;
        if (stage.source == Source::PC && pngFrom) {
            if (auto m = pngFrom->bloodMasks.find(id); m != pngFrom->bloodMasks.end()) {
                if (auto mimg = load(m->second)) {
                    ref = add(mimg);
                    pcMask = true;
                    ++bloodShapes;
                }
            }
        }
        if (bloodShape) ++bloodShapes;
        r.sets[size_t(e.set)].push_back({key, add(img), ref, additive, bloodShape || pcMask});
        if (from && modDepthFor(*from, false) >= 0) texDepth[key] = modDepthFor(*from, false);
        return true;
    };
    const std::vector<TexEntry> entries = listStageTextures(stage, true);
    for (const TexEntry& e : entries) {
        idEntries[e.id].push_back(&e);
    }
    for (const TexEntry& e : entries) {
        place(e, e.id, e.key);
        // arcade: pictures for one polygon colour (<id>-c<entry>) over the general one
        for (const auto& [pal, luma] : e.palettes) {
            TexEntry ep = e;
            ep.palette = pal;
            ep.lumaBase = luma;
            const std::string pid = paletteId(e.id, pal);
            if (!resolve(ep, pid)) continue;
            auto [vk, fresh] = r.virtualKeys.emplace(uint64_t(e.key) << 10 | pal, uint32_t(r.virtualKeys.size()));
            if (vk->second >= kMaxVirtual || !place(ep, pid, kVirtualKey + vk->second)) {
                if (fresh) r.virtualKeys.erase(vk);
                continue;
            }
        }
    }
    // custom models (models\<label>_o<object ID>.obj): the first pack's OBJ for a model this stage has. A material named
    // as the export names it (arcade tex_<texture ID>-c<palette entry>, PC page_p<page>) draws the original texture
    // (its rectangle / page, polygon colour, the game's colours) while its picture is the export's; a repainted one is
    // drawn over the original's colours as texture pictures are (arcade) or keyed on its own (PC). Any other material:
    // its picture, keyed on its own (PC: a layer past the pages; arcade: a virtual key, lit by the polygon's light), or
    // its Kd colour untextured
    const uint32_t pcLayers = stage.textureSets.empty() ? 0 : uint32_t(stage.textureSets[0].layers.size());
    uint32_t pcExtra = 0;
    std::map<std::string, const TexEntry*> byId;   // arcade: a rectangle of each texture ID
    for (const TexEntry& e : entries)
        if (!byId.count(e.id)) byId[e.id] = &e;
    // modelfit: lighting = native pictures, made once per picture, colour table + polygon palette (sets often share them)
    // and the replaced model's entries
    std::map<std::tuple<const ReplImage*, uint64_t, std::vector<uint16_t>>, std::shared_ptr<const ReplImage>> nativePics;
    std::vector<std::shared_ptr<const ReplImage>> nativeSources;
    std::map<std::pair<uint64_t, std::vector<uint16_t>>, std::shared_ptr<OwnColours>> ownColours;
    std::map<uint64_t, std::shared_ptr<NeutralTable>> neutralTables;
    std::map<const TextureSet*, uint64_t> tableHashes;
    auto tableHash = [&](const TextureSet& ts) {
        auto [it, fresh] = tableHashes.emplace(&ts, 1469598103934665603ull);
        if (fresh) {
            auto mix = [&](uint8_t b) { it->second = (it->second ^ b) * 1099511628211ull; };
            for (uint8_t b : ts.xlat) mix(b);
            for (uint16_t p : ts.basePalette) mix(uint8_t(p)), mix(uint8_t(p >> 8));
        }
        return it->second;
    };
    bool keysFullSaid = false;   // (the 2047 picture keys ran out: said once, ownKey)
    SharedPictures sharedKeys;   // (the same picture drawn the same way in many models: one key)
    int rigIndex = 0;   // rigswap: the active mods' rigs in order (rigKey)
    std::vector<uint32_t> rigFirst;   // the rigs' slot 0 models made here (copied to the other slots below)
    int charIndex = 0;   // rigchars: the [character]s' rigs, numbered after every [rig] (game/rigswap.cpp)
    for (const ModPack& p : active_) charIndex += int(p.rigs.size());
    for (const ModPack& p : active_) {
        // rigswap: a rig's bind-pose mesh as the custom model of its slot 0 (the stage holds the slots' keys when the
        // view adds them: game/rigswap.h); its corners in the file's order, turned over as the rig's are (scale -1:
        // the glTF -> game conversion mirrors). The renderer re-sends each slot posed
        std::vector<ModPack::ModelRepl> jobs;
        for (const ModPack::RigRepl& rg : p.rigs) {
            const int ri = rigIndex++;
            if (ri >= kMaxRigs || !stage.models.count(rigKey(ri, 0))) continue;
            ModPack::ModelRepl m;
            m.id = rigKey(ri, 0), m.file = rg.file;
            m.attach = rg.attach;
            m.scale[0] = -1;
            jobs.push_back(m);
            rigFirst.push_back(m.id);
        }
        for (const ModPack::CharDef& c : p.chars) {
            const int ri = charIndex++;
            if (ri >= kMaxRigs || !stage.models.count(rigKey(ri, 0))) continue;
            ModPack::ModelRepl m;
            m.id = rigKey(ri, 0), m.file = c.rig;
            m.attach = c.opt.attach;
            m.scale[0] = -1;
            jobs.push_back(m);
            rigFirst.push_back(m.id);
        }
        if (!(p.targets & bit) && jobs.empty()) continue;
        // modelpacks: the [model] sections first (for this model source), then models\<label>_o<id>.obj as they are
        for (const ModPack::ModelRepl& m : p.modelRepls)
            if ((p.targets & bit) && (m.targets & bit)) jobs.push_back(m);
        for (const auto& [oid, file] : p.objs) {
            if (!(p.targets & bit)) break;
            ModPack::ModelRepl m;
            m.id = oid, m.file = file;
            jobs.push_back(m);
        }
        for (const ModPack::ModelRepl& job : jobs) {
            const uint32_t id = job.id;
            const std::string& path = job.file.empty() ? job.frames : job.file;   // (fxanim: a loop alone: its pattern in the messages)
            if (r.models.count(id) || !stage.models.count(id)) continue;
            // scale, then rotate, then move (the model's own space); a mirroring scale turns the triangles over
            float rot[9];
            importRotation(job.rotation, rot);
            const bool mirror = job.scale[0] * job.scale[1] * job.scale[2] < 0;
            auto xf = [&](const float in[3], float o[3]) {
                const float s[3] = {in[0] * job.scale[0], in[1] * job.scale[1], in[2] * job.scale[2]};
                for (int c = 0; c < 3; ++c) o[c] = rot[c * 3] * s[0] + rot[c * 3 + 1] * s[1] + rot[c * 3 + 2] * s[2] + job.offset[c];
            };
            if (job.gameId) {
                // game:<id>: another model of this stage (the player's own files), its meshes of the preferred variant as
                // the export takes them, with their own textures and colours
                auto src = stage.models.find(job.gameId);
                if (src == stage.models.end() || src->second.triangleCount() == 0) {
                    modlog::warn("mods: %s stage %d: model %X: game:%X is not in this stage (left as it is)\n",
                                 sourceName(stage.source), stage.stage, unsigned(id), unsigned(job.gameId));
                    continue;
                }
                std::vector<Vertex> verts;
                for (const Mesh& me : src->second.meshes) {
                    if (me.variant >= 0 && me.variant != src->second.preferredVariant) continue;
                    for (size_t i = 0; i + 2 < me.vertices.size(); i += 3) {
                        Vertex tri[3] = {me.vertices[i], me.vertices[i + 1], me.vertices[i + 2]};
                        for (Vertex& v : tri) {
                            float pp[3];
                            xf(v.pos, pp);
                            // the normal: rotated, by the inverse scale (a non-uniform scale keeps it upright on the surface)
                            float n[3] = {v.normal[0] / (job.scale[0] ? job.scale[0] : 1), v.normal[1] / (job.scale[1] ? job.scale[1] : 1),
                                          v.normal[2] / (job.scale[2] ? job.scale[2] : 1)};
                            float rn[3];
                            for (int c = 0; c < 3; ++c) rn[c] = rot[c * 3] * n[0] + rot[c * 3 + 1] * n[1] + rot[c * 3 + 2] * n[2];
                            const float len = std::sqrt(rn[0] * rn[0] + rn[1] * rn[1] + rn[2] * rn[2]);
                            for (int c = 0; c < 3; ++c) {
                                v.pos[c] = pp[c];
                                v.normal[c] = len > 0 ? rn[c] / len : 0.0f;
                            }
                        }
                        if (mirror) std::swap(tri[1], tri[2]);
                        verts.insert(verts.end(), tri, tri + 3);
                    }
                }
                if (verts.empty()) continue;
                r.models[id] = std::move(verts);
                if (modDepthFor(p, true) >= 0) r.modelDepth[id] = modDepthFor(p, true);   // depthopt (auto: buffer)
                std::fprintf(stderr, "mods: %s stage %d: model %X drawn as game model %X (%zu triangles)\n", sourceName(stage.source),
                             stage.stage, unsigned(id), unsigned(job.gameId), r.models[id].size() / 3);
                continue;
            }
            ObjModel om;
            std::string err;
            // fxanim: a loop (frames = / overlay = with frame_count): every frame read (its file, then its overlay's
            // triangles), the materials shared (om: frame 0 holding all of them), the others' triangles in `more`
            std::vector<std::vector<ObjModel::Tri>> more;
            if (!isRigKey(id) && (!job.frames.empty() || !job.overlay.empty())) {
                if (!readFrameModels(job, om, more, err)) { modlog::warn("mods: %s: %s (model %X left as it is)\n", path.c_str(), err.c_str(), unsigned(id)); continue; }
            } else if (!(isRigKey(id) ? rig::readRigFile(path, job.attach, om, err) : readModelFile(path, om, err))) {
                modlog::warn("mods: %s: %s (model %X left as it is)\n", path.c_str(), err.c_str(), unsigned(id));
                continue;
            }
            // modelfit: normals = file (the default): the file's own corner normals (smooth shading), turned as game:<id>'s are
            const bool fileNormals = modNormalsFor(p, &job) == kNormalsFile && !isRigKey(id);   // (a rig: posed per frame)
            // smooth: a rig with normals = file: its corners marked kSmoothNormal, their normals re-sent posed each frame
            // (Renderer::updateRigModel: rig::skinRig turns the file's, or ones made from the rest mesh)
            const bool rigSmooth = isRigKey(id) && modNormalsFor(p, &job) == kNormalsFile;
            for (size_t fi = 0; fi <= more.size(); ++fi)
            for (ObjModel::Tri& t : fi == 0 ? om.tris : more[fi - 1]) {
                for (auto& pt : t.p) {
                    const float in[3] = {pt[0], pt[1], pt[2]};
                    xf(in, pt);
                }
                t.hasN = t.hasN && fileNormals;
                if (t.hasN)
                    for (auto& nv : t.n) {
                        const float n[3] = {nv[0] / (job.scale[0] ? job.scale[0] : 1), nv[1] / (job.scale[1] ? job.scale[1] : 1),
                                            nv[2] / (job.scale[2] ? job.scale[2] : 1)};
                        float rn[3];
                        for (int c = 0; c < 3; ++c) rn[c] = rot[c * 3] * n[0] + rot[c * 3 + 1] * n[1] + rot[c * 3 + 2] * n[2];
                        const float len = std::sqrt(rn[0] * rn[0] + rn[1] * rn[1] + rn[2] * rn[2]);
                        for (int c = 0; c < 3; ++c) nv[c] = len > 0 ? rn[c] / len : 0.0f;
                    }
                if (mirror) {
                    for (int c = 0; c < 3; ++c) std::swap(t.p[1][c], t.p[2][c]);
                    std::swap(t.t[1][0], t.t[2][0]);
                    std::swap(t.t[1][1], t.t[2][1]);
                    for (int c = 0; c < 3; ++c) std::swap(t.n[1][c], t.n[2][c]);
                }
            }
            // modelfit: lighting = native (arcade): the replaced model's own light (its polygons' most used lighting
            // parameter: the creatures' brightness, not parameter 0's) and palette entries (the picture's colour match)
            const bool nativeLit = stage.source == Source::Arcade && modLightingFor(p, &job) == kLightingNative && !isRigKey(id);
            // srclook: lighting = source (arcade): the pictures in full colour, lit smoothly by the shader (map y bit 12); a
            // material without a picture gets a 1 x 1 white one (its Kd colour on the corners, the textured ones' multiplier too)
            const bool sourceLit = stage.source == Source::Arcade && modLightingFor(p, &job) == kLightingSource;   // (srcbright: a rig too: the pack says so)
            const uint8_t sourceTint = uint8_t(std::lround(modSceneTintFor(p, &job) * 127.0f));
            if (sourceLit)
                if (const SourceLight sl = modSourceLightFor(p, &job); sl.any()) r.sourceLight[id] = {sl.ambient, sl.diffuse, sl.brightness};   // srcbright
            if (job.afterimageHotd2) r.afterimageHotd2.insert(id);   // (bossopt)
            if (job.flatHitOnly) r.flatHitOnly.insert(id);
            if (job.frontOnly) r.frontOnly.insert(id);
            int lightParam = -1;
            std::vector<uint16_t> ownEntries;
            if (nativeLit)
                if (auto orig = stage.models.find(id); orig != stage.models.end()) {
                    std::map<int, size_t> params;
                    std::set<uint16_t> pals;
                    for (const Mesh& me : orig->second.meshes) {
                        if (me.variant >= 0 && me.variant != orig->second.preferredVariant) continue;
                        for (const Vertex& v : me.vertices) {
                            ++params[(v.flags >> kLightParamShift) & 31];
                            if (v.palette < 1024) pals.insert(v.palette);
                        }
                    }
                    size_t most = 0;
                    for (const auto& [pi, cnt] : params)
                        if (cnt > most) most = cnt, lightParam = pi;
                    ownEntries.assign(pals.begin(), pals.end());
                }
            struct Mat { int64_t key = -1; Vertex base{}; bool native = false; float w = 1, h = 1; };
            std::vector<Mat> mats(om.mats.size());
            auto ownKey = [&](size_t m) -> int64_t {
                if (stage.source == Source::PC) return pcLayers + pcExtra++;
                const uint32_t n = uint32_t(r.virtualKeys.size());
                if (n >= kMaxVirtual) {
                    // (the shader's key: Vertex::lodCoef bits 5-15, 2047 at most. Said once a stage: the rest draw untextured)
                    if (!keysFullSaid) {
                        keysFullSaid = true;
                        modlog::warn("mods: %s: %s stage %d: model %X (%s): no picture key left (%u pictures a stage at most, "
                                     "one per material: give each part one material / one atlas picture; docs/modding/models.md); "
                                     "this and later models' pictures are drawn plain\n",
                                     p.id.c_str(), sourceName(stage.source), stage.stage, unsigned(id), path.c_str(), unsigned(kMaxVirtual));
                    }
                    return -1;
                }
                r.virtualKeys.emplace(1ull << 63 | uint64_t(id) << 16 | m, n);
                return kVirtualKey + n;
            };
            for (size_t m = 0; m < om.mats.size(); ++m) {
                const ObjMaterial& om2 = om.mats[m];
                Mat& mt = mats[m];
                std::shared_ptr<const ReplImage> img = om2.picture.empty() ? nullptr : load(om2.picture);
                if (om2.image) {   // modelpacks: a glTF's embedded picture (the atlas holds up to 2048 x 2048)
                    if (om2.image->width <= 2048 && om2.image->height <= 2048) img = om2.image;
                    else modlog::warn("mods: %s: material %s: embedded picture larger than 2048 x 2048 (left out)\n", path.c_str(), om2.name.c_str());
                }
                const std::string name = lower(om2.name);
                // the export's own material: the original texture
                if (stage.source == Source::Arcade && name.rfind("tex_", 0) == 0 && name.find("-c") != std::string::npos) {
                    const std::string tid = name.substr(4, name.find("-c") - 4);
                    const uint16_t pal = uint16_t(std::atoi(name.c_str() + name.find("-c") + 2) & 0x3FF);
                    if (auto b = byId.find(tid); b != byId.end()) {
                        TexEntry ep = *b->second;
                        ep.palette = pal;
                        if (auto pl = ep.palettes.find(pal); pl != ep.palettes.end()) ep.lumaBase = pl->second;
                        mt.native = true;
                        mt.w = float(ep.width), mt.h = float(ep.height);
                        Vertex& v = mt.base;
                        v.rect[0] = uint16_t(ep.x), v.rect[1] = uint16_t(ep.y), v.rect[2] = uint16_t(ep.width), v.rect[3] = uint16_t(ep.height);
                        v.layer = uint16_t(ep.sheet);
                        v.palette = pal;
                        v.color[3] = ep.lumaBase;
                        v.flags = uint16_t(kTextured | (ep.translucent ? kTranslucent : 0));
                        ReplImage orig;
                        const bool have = textureRgba(stage, ep, orig);
                        const bool same = !img || (have && orig.width == img->width && orig.height == img->height && orig.rgba == img->rgba);
                        if (!same && (mt.key = ownKey(m)) >= 0) {   // repainted: over the original (reference: the export's colours)
                            const uint32_t ref = have ? add(std::make_shared<ReplImage>(orig)) : StageReplacements::kNoRef;
                            const uint32_t idx = add(img);
                            for (size_t s = 0; s < r.sets.size(); ++s) r.sets[s].push_back({uint32_t(mt.key), idx, ref, true});
                        }
                        continue;
                    }
                }
                if (stage.source == Source::PC && name.rfind("page_p", 0) == 0 && !stage.textureSets.empty()) {
                    const TextureSet& ts = stage.textureSets[0];
                    const unsigned page = unsigned(std::atoi(name.c_str() + 6));
                    for (size_t l = 0; l < ts.pageIds.size() && l < ts.layers.size(); ++l)
                        if (ts.pageIds[l] == page) {
                            if (!img || (img->width == ts.width && img->height == ts.height && img->rgba == ts.layers[l])) {
                                mt.native = true;
                                mt.w = float(ts.width), mt.h = float(ts.height);
                                mt.base.rect[2] = uint16_t(ts.width), mt.base.rect[3] = uint16_t(ts.height);
                                mt.base.layer = uint16_t(l);
                                mt.base.flags = kTextured;
                            }
                            break;
                        }
                    if (mt.native) continue;
                }
                if (!img && sourceLit) {
                    static const auto white = std::make_shared<const ReplImage>(ReplImage{1, 1, std::vector<uint8_t>{255, 255, 255, 255}});
                    img = white;
                }
                if (!img) continue;
                const uint32_t how = om2.bloodShape ? 1u : nativeLit ? 2u : 4u | (sourceLit ? 8u : 0u) | (om2.bloodWound ? 16u : 0u);
                const std::vector<uint16_t> rows = how == 2u ? ownEntries : std::vector<uint16_t>{};
                if ((mt.key = sharedKeys.find(img, how, rows)) >= 0) continue;
                if ((mt.key = ownKey(m)) < 0) continue;
                sharedKeys.add(img, how, rows, mt.key);
                if (om2.bloodShape) {   // fxanim: a blood shape: the blood colour times its brightness (renderer: map y bit 14, no reference)
                    const uint32_t idx = add(img);
                    for (size_t s = 0; s < r.sets.size(); ++s)
                        if (stage.source == Source::Arcade || s == 0) r.sets[s].push_back({uint32_t(mt.key), idx, StageReplacements::kNoRef, false, true});
                    continue;
                }
                if (nativeLit) {   // modelfit: per texture set (its colour table) the picture as colour-table indices
                    for (size_t s = 0; s < r.sets.size(); ++s) {
                        const TextureSet& ts = stage.textureSets[s];
                        if (ts.xlat.size() < 3 * 32 * 256) continue;
                        // the model's own picture: per colour table and entries; any other: the neutral rows' (one for all sets)
                        auto& oc = ownColours[{tableHash(ts), ownEntries}];
                        if (!oc) oc = std::make_shared<OwnColours>(makeOwn(ts.xlat, ts.basePalette, ownEntries));
                        const bool mine = ownPicture(*oc, *img);
                        const uint64_t nh = neutralHash(ts.xlat);
                        auto& nt = neutralTables[nh];
                        if (!nt) nt = std::make_shared<NeutralTable>(makeNeutral(ts.xlat));
                        auto& slot = nativePics[{img.get(), mine ? tableHash(ts) : nh, mine ? ownEntries : std::vector<uint16_t>{}}];
                        if (!slot) {
                            slot = std::make_shared<const ReplImage>(indexPicture(*img, *nt, mine ? oc.get() : nullptr));
                            nativeSources.push_back(img);   // (its address stays a valid key)
                        }
                        StageReplacements::Entry en{uint32_t(mt.key), add(slot), StageReplacements::kNoRef, false};
                        en.native = true;
                        r.sets[s].push_back(en);
                    }
                    continue;
                }
                const uint32_t idx = add(img);
                for (size_t s = 0; s < r.sets.size(); ++s)
                    if (stage.source == Source::Arcade || s == 0) {
                        StageReplacements::Entry en{uint32_t(mt.key), idx, StageReplacements::kNoRef, false, false, false, sourceLit};
                        en.wound = om2.bloodWound;   // h2look: its blood-red texels in the blood colour (renderer: map y bit 11)
                        r.sets[s].push_back(en);
                    }
            }
            if (modDepthFor(p, true) >= 0) r.modelDepth[id] = modDepthFor(p, true);   // depthopt (auto: buffer)
            // fxanim: frame 0 into models[id], a loop's other frames into animFrames[id] (each its own fringe / additive copies)
            for (size_t fi = 0; fi <= more.size(); ++fi) {
            std::vector<Vertex> frameOut;
            std::vector<Vertex>& out = fi == 0 ? r.models[id] : frameOut;
            for (const ObjModel::Tri& t : fi == 0 ? om.tris : more[fi - 1]) {
                const int m = t.mat;
                const Mat* mt = m >= 0 ? &mats[size_t(m)] : nullptr;
                const float* kd = m >= 0 ? om.mats[size_t(m)].kd : nullptr;
                float e1[3], e2[3], nr[3];
                for (int c = 0; c < 3; ++c) { e1[c] = t.p[1][c] - t.p[0][c]; e2[c] = t.p[2][c] - t.p[0][c]; }
                nr[0] = e1[1] * e2[2] - e1[2] * e2[1];
                nr[1] = e1[2] * e2[0] - e1[0] * e2[2];
                nr[2] = e1[0] * e2[1] - e1[1] * e2[0];
                const float len = std::sqrt(nr[0] * nr[0] + nr[1] * nr[1] + nr[2] * nr[2]);
                const bool native = mt && mt->native;
                for (int k = 0; k < 3; ++k) {
                    Vertex v{};
                    if (native) v = mt->base;
                    for (int c = 0; c < 3; ++c) {
                        v.pos[c] = t.p[k][c];
                        v.normal[c] = t.hasN ? t.n[k][c] : len > 0 ? nr[c] / len : 0.0f;
                    }
                    // OBJ v runs up, texture rows down; native materials in texels of the original texture
                    const float w = native ? mt->w : 1.0f, h = native ? mt->h : 1.0f;
                    v.uv[0] = t.t[k][0] * w;
                    v.uv[1] = (1.0f - t.t[k][1]) * h;
                    v.flags = uint16_t(v.flags | kDoubleSided | (t.hasN || rigSmooth ? kSmoothNormal : 0));
                    if (!native) {
                        v.rect[0] = v.rect[1] = 0;
                        v.rect[2] = v.rect[3] = 1;   // the shader scales uv by the picture's size over this
                        // (fxanim: a blood shape's corners on the blood colour entry 1023: the arcade shader takes its colour from it)
                        v.palette = m >= 0 && om.mats[size_t(m)].bloodShape && stage.source == Source::Arcade ? 1023 : 0xFFFF;
                        if (m >= 0 && om.mats[size_t(m)].bloodMark) v.palette = kBloodMarkPalette;
                        if (mt && mt->key >= 0) v.flags = uint16_t(v.flags | kTextured);
                        if (stage.source == Source::PC) {
                            v.layer = uint16_t(mt && mt->key >= 0 ? mt->key : 0);
                            for (int c = 0; c < 3; ++c) v.color[c] = uint8_t(std::clamp(kd ? kd[c] : 1.0f, 0.0f, 1.0f) * 255.0f);
                            v.color[3] = 255;
                        } else if (nativeLit && !(v.flags & kTextured) && !stage.textureSets.empty()) {
                            // modelfit: a plain colour through the neutral rows (the odd rows are the area's colour ramps)
                            uint8_t kd8[4];
                            for (int c = 0; c < 3; ++c) kd8[c] = uint8_t(std::clamp(kd ? kd[c] : 1.0f, 0.0f, 1.0f) * 255.0f + 0.5f);
                            for (int c = 0; c < 3; ++c) v.color[c] = uint8_t(neutralRowFor(stage.textureSets[0].xlat, c, kd8[c]));
                            v.color[3] = 0;
                        } else {
                            for (int c = 0; c < 3; ++c) v.color[c] = uint8_t(std::clamp(kd ? kd[c] : 1.0f, 0.0f, 1.0f) * 31.0f);
                            v.color[3] = sourceLit ? sourceTint : 0;   // srclook: lighting = source: the scene tint, 0..127 (Kd 0..31: the multiplier)
                        }
                    }
                    if (nativeLit && lightParam >= 0 && id != kBackPropModelId)
                        v.flags = uint16_t((v.flags & ~(31 << kLightParamShift)) | (lightParam << kLightParamShift));
                    if (stage.source == Source::Arcade && mt && mt->key >= 0) v.lodCoef = uint16_t((uint32_t(mt->key) - kVirtualKey + 1) << 5);
                    if (id == kBackPropModelId && !native) {   // totd-typewriter: lit like the built-in typewriter (docs/modding.md)
                        if (stage.source == Source::Arcade) v.flags = uint16_t(v.flags | (13 << kLightParamShift));   // the typewriter's light table row
                        else if (!(v.flags & kTextured))   // (the PC has no lighting: shaded colors; a PC picture stays as drawn)
                            for (int c = 0; c < 3; ++c) v.color[c] = uint8_t(std::min(255.0f, v.color[c] * backPropPcShade(v.normal)));
                    }
                    // srclook: glTF alpha: a MASK material's own cutoff (Vertex::lodCoef bits 0-4: 1 + cutoff x 30; 0 = 0.5),
                    // a BLEND material's soft texels (kSoftAlpha; the fringe copies follow below)
                    if (!native && mt && mt->key >= 0 && m >= 0) {   // (rigfix: rigs too: their fringe copies re-posed by Renderer::updateRigModel)
                        const ImportMaterial& im = om.mats[size_t(m)];
                        if (im.additive) v.flags = uint16_t((v.flags & ~kSoftAlpha) | kSoftFringe);   // (rigfix: additive: left out here, its copy at the end)
                        else if (im.alphaMode == kAlphaBlend) v.flags = uint16_t(v.flags | kSoftAlpha);
                        else if (im.alphaMode == kAlphaMask && std::fabs(im.alphaCutoff - 0.5f) > 1e-3f)
                            v.lodCoef = uint16_t((v.lodCoef & ~31u) | uint32_t(1 + std::lround(im.alphaCutoff * 30.0f)));
                    }
                    out.push_back(v);
                }
            }
            // srclook: the BLEND triangles once more at the end, as their soft fringe (drawn after the opaque polygons)
            const size_t solidEnd = out.size();
            for (size_t i = 0; i + 2 < solidEnd; i += 3)
                if (out[i].flags & kSoftAlpha)
                    for (int k = 0; k < 3; ++k) {
                        Vertex f = out[i + size_t(k)];
                        f.flags = uint16_t(f.flags | kSoftFringe);
                        out.push_back(f);
                    }
            if (out.size() > solidEnd && fi == 0) r.blendFrom[id] = solidEnd;
            // rigfix (additive): the additive triangles once more after the fringe (kSoftFringe without kSoftAlpha: left
            // out of the other passes, drawn added in the blended one)
            const size_t addStart = out.size();
            for (size_t i = 0; i + 2 < solidEnd; i += 3)
                if ((out[i].flags & (kSoftFringe | kSoftAlpha)) == kSoftFringe)
                    for (int k = 0; k < 3; ++k) out.push_back(out[i + size_t(k)]);
            if (fi > 0) {
                const size_t n = out.size();
                r.animFrames[id].push_back({std::move(frameOut), n > solidEnd ? solidEnd : n, n > addStart ? addStart : n});
                continue;
            }
            if (out.size() > addStart) {
                r.addFrom[id] = addStart;
                if (!r.blendFrom.count(id)) r.blendFrom[id] = solidEnd;
            }
            }
            std::fprintf(stderr, "mods: %s stage %d: model %X from %s (%zu triangles, %zu materials%s)\n", sourceName(stage.source),
                         stage.stage, unsigned(id), path.c_str(), om.tris.size(), om.mats.size(),
                         more.empty() ? "" : (", " + std::to_string(more.size() + 1) + " frames: a loop").c_str());
        }
    }
    // rigswap: the other slots of each rig: the same vertices (each re-sent posed for its own body)
    for (uint32_t k0 : rigFirst) {
        auto f = r.models.find(k0);
        if (f == r.models.end()) continue;
        for (int sl = 1; sl < kRigSlots; ++sl)
            if (stage.models.count(k0 + uint32_t(sl))) {
                r.sameAs[k0 + uint32_t(sl)] = k0;
                if (auto d = r.modelDepth.find(k0); d != r.modelDepth.end()) r.modelDepth[k0 + uint32_t(sl)] = d->second;
                if (auto sl2 = r.sourceLight.find(k0); sl2 != r.sourceLight.end()) r.sourceLight[k0 + uint32_t(sl)] = sl2->second;
                if (auto bf = r.blendFrom.find(k0); bf != r.blendFrom.end()) r.blendFrom[k0 + uint32_t(sl)] = bf->second;   // (rigfix: the BLEND fringe)
                if (auto af = r.addFrom.find(k0); af != r.addFrom.end()) r.addFrom[k0 + uint32_t(sl)] = af->second;   // (rigfix: the additive copies)
            }
    }
    std::fprintf(stderr, "mods: %s stage %d: %zu textures from pack pictures, %zu recoloured, %zu unchanged (left out), %zu "
                 "pictures, %zu colour-only, %zu models\n", sourceName(stage.source), stage.stage, fromPng, fromRules, unchanged,
                 r.images.size(), r.virtualKeys.size(), r.models.size() + r.sameAs.size());
    if (bloodShapes) std::fprintf(stderr, "mods: %s stage %d: %zu blood shapes (pictures drawn in the blood colour the player chose)\n", sourceName(stage.source), stage.stage, bloodShapes);
    // depthopt: the models drawing a picture of a pack with depth = sort / buffer get that mode (a custom model keeps its own)
    if (!texDepth.empty())
        for (const auto& [key, m] : stage.models) {
            if (r.models.count(key)) continue;
            auto modeOf = [&]() {
                for (const Mesh& me : m.meshes)
                    for (size_t i = 0; i + 2 < me.vertices.size(); i += 3) {
                        const Vertex& v = me.vertices[i];
                        if (!(v.flags & kTextured)) continue;
                        uint32_t k = stage.source == Source::PC ? uint32_t(v.layer) : arcadeTextureKey(v);
                        if (stage.source == Source::Arcade)
                            if (auto vk = r.virtualKeys.find(uint64_t(k) << 10 | (v.palette & 0x3FF)); vk != r.virtualKeys.end())
                                k = kVirtualKey + vk->second;
                        if (auto t = texDepth.find(k); t != texDepth.end()) return t->second;
                    }
                return -1;
            };
            if (const int dm = modeOf(); dm >= 0) r.modelDepth.emplace(key, dm);
        }
    if (r.images.empty()) r.sets.clear();
    return r;
}

namespace {
std::mutex gModelWarmMu;
std::vector<std::string> gModelWarm;
} // namespace

void setModelWarmList(std::vector<std::string> files)
{
    std::lock_guard<std::mutex> lk(gModelWarmMu);
    gModelWarm = std::move(files);
}

void forgetModelFiles()
{
    std::lock_guard<std::mutex> lk(modelFileCache().mu);
    modelFileCache().map.clear();
}

void warmModelFiles()
{
    std::vector<std::string> files;
    {
        std::lock_guard<std::mutex> lk(gModelWarmMu);
        files = gModelWarm;
    }
    util::parallelFor(files.size(), util::loadThreads(true), [&](size_t i) {   // (perf: one file a thread; the cache has its lock)
        ObjModel m;
        std::string err;
        readModelFile(files[i], m, err);   // (a failure is said where the file is used)
    });
}

static bool ownHotd2(const ModPack& p)
{
    if (p.franchise == 2) return true;
    for (const ModPack::CharDef& c : p.chars)
        if (c.franchise == 2) return true;
    return false;
}

bool modIsHotd2(const ModPack& p, const std::vector<ModPack>& active)
{
    if (ownHotd2(p)) return true;
    if (p.parent.empty()) return false;
    for (const ModPack& o : active)
        if (o.parent == p.parent && ownHotd2(o)) return true;
    return false;
}

std::vector<ModPack> castOf(const std::vector<ModPack>& all, const std::vector<ModPack>& active)
{
    std::vector<ModPack> cast;
    for (const ModPack& p : all) {
        if (p.chars.empty() || p.parent.empty() || p.type != "textures" || !p.incompatible.empty() || !ownHotd2(p)) continue;
        if (std::any_of(active.begin(), active.end(), [&](const ModPack& a) { return a.id == p.id || a.id == p.parent || a.parent == p.parent; })) continue;
        ModPack c;
        c.castOnly = true;
        c.id = p.id, c.dir = p.dir, c.category = p.category, c.format = p.format, c.hasIni = p.hasIni;
        c.parent = p.parent, c.parentName = p.parentName, c.name = p.name, c.author = p.author, c.version = p.version;
        c.type = p.type, c.franchise = p.franchise, c.targets = p.targets, c.chars = p.chars;
        c.depth = p.depth, c.lighting = p.lighting, c.normals = p.normals, c.sceneTint = p.sceneTint;
        c.srcAmbient = p.srcAmbient, c.srcDiffuse = p.srcDiffuse, c.brightness = p.brightness;
        cast.push_back(std::move(c));
    }
    return cast;
}

int& BaseGameScope::depth()
{
    static thread_local int d = 0;
    return d;
}

TexturePacks& texturePacks()
{
    static TexturePacks p;
    static TexturePacks& none = [] () -> TexturePacks& {   // (its count never the other's: what is kept by the count is worked out again)
        static TexturePacks e;
        e.standsForNone();
        return e;
    }();
    return BaseGameScope::on() ? none : p;
}

int modDepthTest()
{
    // a mod folder in the temp folder: mod.ini with depth = <value>, models\test_o1.obj (one triangle) for model 1 of a
    // small PC stage (models 1 and 2); the stage's modelDepth for model 1 is checked, model 2 must have none
    int checks = 0, failed = 0;
    std::error_code ec;
    const fs::path root = fs::temp_directory_path(ec) / ("hotd_mods_depth_test_" + std::to_string(std::rand()));
    fs::create_directories(root / "depthmod" / "models", ec);
    {
        std::ofstream o(root / "depthmod" / "models" / "test_o1.obj");
        o << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    }
    StageData st;
    st.source = Source::PC;
    st.models[1].key = 1;
    st.models[2].key = 2;
    struct Case { const char* line; int want; };
    for (const Case& c : {Case{"", 0}, Case{"depth = auto", 0}, Case{"depth = buffer", 0}, Case{"depth = sort", 1}}) {
        {
            std::ofstream o(root / "depthmod" / "mod.ini");
            o << "[mod]\nname = Depth Test\n" << c.line << "\n";
        }
        TexturePacks tp;
        tp.setActive(findModPacks({root.string()}));
        const StageReplacements r = tp.build(st);
        auto m1 = r.modelDepth.find(1);
        const int got = m1 == r.modelDepth.end() ? -1 : m1->second;
        const bool ok = r.models.count(1) && got == c.want && !r.modelDepth.count(2);
        ++checks;
        if (!ok) ++failed;
        std::printf("mods test: depth: mod.ini \"%s\": custom model drawn with %s%s\n", c.line,
                    got == 0 ? "Depth Buffer" : got == 1 ? "Arcade Sort" : "the game's setting", ok ? "" : "   FAILED");
    }
    // the values (and a picture-only pack's auto: the game's own)
    ModPack p;
    ++checks;
    if (parseModDepth(" Buffer") != 0 || parseModDepth("sort") != 1 || parseModDepth("auto") != -1 || parseModDepth("x") != -2 ||
        modDepthFor(p, false) != -1 || modDepthFor(p, true) != 0)
        ++failed, std::printf("mods test: depth: the values   FAILED\n");
    fs::remove_all(root, ec);
    return failed;
}

int modelPackTest(int& checks)
{
    // modelpacks: one mod folder in the temp folder with a [model] section per case, each replacing its own model of a
    // small PC stage (models 1..15; model 2 is a one-triangle game model for game:2). Good files must give their model
    // the expected first vertex; malformed ones must leave their model alone (a message, no crash)
    int failed = 0;
    std::error_code ec;
    const fs::path root = fs::temp_directory_path(ec) / ("hotd_model_pack_test_" + std::to_string(std::rand()));
    const fs::path dir = root / "modelpack";
    fs::create_directories(dir / "models", ec);
    auto write = [&](const std::string& name, const std::string& data) {
        std::ofstream o(dir / name, std::ios::binary);
        o.write(data.data(), std::streamsize(data.size()));
    };
    // one triangle (0,0,0) (1,0,0) (0,1,0) as glTF: 36 bytes of positions, 6 of u16 indices, 2 of padding
    std::string bin(44, '\0');
    const float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    const uint16_t idx[3] = {0, 1, 2};
    std::memcpy(&bin[0], pos, 36);
    std::memcpy(&bin[36], idx, 6);
    auto b64 = [](const std::string& s) {
        static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string o;
        for (size_t i = 0; i < s.size(); i += 3) {
            const uint32_t n = uint32_t(uint8_t(s[i])) << 16 | (i + 1 < s.size() ? uint32_t(uint8_t(s[i + 1])) << 8 : 0) |
                               (i + 2 < s.size() ? uint32_t(uint8_t(s[i + 2])) : 0);
            o += t[n >> 18 & 63];
            o += t[n >> 12 & 63];
            o += i + 1 < s.size() ? t[n >> 6 & 63] : '=';
            o += i + 2 < s.size() ? t[n & 63] : '=';
        }
        return o;
    };
    auto gltfJson = [](const std::string& bufferUri, int posCount) {
        std::string j = "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],"
                        "\"nodes\":[{\"mesh\":0,\"translation\":[0,5,0]}],"
                        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1}]}],"
                        "\"buffers\":[{\"byteLength\":44" + (bufferUri.empty() ? std::string() : ",\"uri\":\"" + bufferUri + "\"") + "}],"
                        "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}],"
                        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":" + std::to_string(posCount) + ",\"type\":\"VEC3\"},"
                        "{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}]}";
        return j;
    };
    auto glb = [&](const std::string& json, uint32_t binLenField) {
        std::string js = json;
        while (js.size() % 4) js += ' ';
        std::string o;
        auto u32 = [&](uint32_t v) { o.append(reinterpret_cast<const char*>(&v), 4); };
        u32(0x46546C67u), u32(2), u32(uint32_t(12 + 8 + js.size() + 8 + bin.size()));
        u32(uint32_t(js.size())), u32(0x4E4F534Au);
        o += js;
        u32(binLenField), u32(0x004E4942u);
        o += bin;
        return o;
    };
    write("models/tri.obj", "mtllib tri.mtl\nusemtl red\nv 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 0 1\nf 1/1 2/2 3/3\n");
    write("models/tri.mtl", "newmtl red\nKd 1 0 0\n");
    write("models/tri.gltf", gltfJson("data:application/octet-stream;base64," + b64(bin), 3));
    write("models/tri_file.gltf", gltfJson("tri.bin", 3));
    write("models/tri.bin", bin);
    write("models/tri.glb", glb(gltfJson("", 3), uint32_t(bin.size())));
    // malformed
    write("models/badindex.obj", "v 0 0 0\nv 1 0 0\nf 1 2 9\n");
    write("models/badvertex.obj", "v 0 zero 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");
    write("models/empty.obj", "# nothing\n");
    write("models/truncated.gltf", gltfJson("tri.bin", 3).substr(0, 120));
    write("models/notjson.gltf", "this is not a glTF file");
    write("models/v1.gltf", "{\"asset\":{\"version\":\"1.0\"},\"meshes\":[]}");
    write("models/overrun.gltf", gltfJson("tri.bin", 300));   // the accessor runs past its bufferView
    write("models/outside.gltf", gltfJson("../escape.bin", 3));
    write("models/brokenchunk.glb", glb(gltfJson("", 3), 0x7FFFFFF0u));
    write("models/random.glb", std::string("glTF\x02\0\0\0\xff\xff", 10));
    write("mod.ini",
          "[mod]\nname = Model Pack Test\ntype = models\n"
          "[model]\nid = 3\nfile = models/tri.obj\nscale = 2\nrotation = 0, 90, 0\noffset = 1 0 0\n"   // (1,0,0) -> (1,0,-2)
          "[model gltf]\nid = 0x4\nfile = models/tri.gltf\n"            // node translation: (0,5,0) first
          "[model]\nid = 5\nfile = models/tri.glb\nscale = 1, 2, 1\n"   // (0,10,0)
          "[model]\nid = 6\nfile = game:2\noffset = 0, 0, 3\n"          // game model 2's (7,8,9) -> (7,8,12)
          "[model]\nid = 7\nfile = models/tri_file.gltf\nmodels = arcade\n"   // not for the PC models: left alone
          "[model]\nid = 8\nfile = models/badindex.obj\n"
          "[model]\nid = 9\nfile = models/truncated.gltf\n"
          "[model]\nid = a\nfile = models/notjson.gltf\n"
          "[model]\nid = b\nfile = models/overrun.gltf\n"
          "[model]\nid = c\nfile = models/outside.gltf\n"
          "[model]\nid = d\nfile = models/brokenchunk.glb\n"
          "[model]\nid = e\nfile = models/random.glb\n"
          "[model]\nid = f\nfile = models/v1.gltf\n"
          "[model]\nid = 10\nfile = models/badvertex.obj\n"
          "[model]\nid = 11\nfile = models/empty.obj\n"
          "[model]\nid = 12\nfile = game:999\n"
          "[model]\nid = 13\nfile = ../../outside.obj\n"
          "[model]\nfile = models/tri.obj\n"                            // no id: left out
          "[model]\nid = 14\nfile = models/missing.obj\n"
          "[model]\nid = 15\nfile = models/tri_file.gltf\nscale = big\n");   // a bad value: said, the rest kept
    StageData st;
    st.source = Source::PC;
    for (uint32_t k = 1; k <= 0x15; ++k) st.models[k].key = k;
    {
        Mesh me;
        me.vertices.resize(3);
        for (int i = 0; i < 3; ++i) me.vertices[size_t(i)].pos[0] = 7, me.vertices[size_t(i)].pos[1] = 8, me.vertices[size_t(i)].pos[2] = 9;
        me.vertices[1].pos[0] = 8;
        st.models[2].meshes.push_back(me);
    }
    const std::vector<ModPack> packs = findModPacks({root.string()});
    TexturePacks tp;
    tp.setActive(packs);
    const StageReplacements r = tp.build(st);
    auto near = [](const float* a, float x, float y, float z) { return std::fabs(a[0] - x) < 1e-4f && std::fabs(a[1] - y) < 1e-4f && std::fabs(a[2] - z) < 1e-4f; };
    auto expect = [&](const char* what, bool ok) {
        ++checks;
        if (!ok) ++failed;
        std::printf("mods test: model packs: %-58s %s\n", what, ok ? "ok" : "FAILED");
    };
    auto vert = [&](uint32_t id, size_t i) -> const float* {
        auto m = r.models.find(id);
        return m != r.models.end() && m->second.size() > i ? m->second[i].pos : nullptr;
    };
    expect("mod.ini: type = models is a texture pack, 17 of 20 [model] kept", packs.size() == 1 && packs[0].type == "textures" &&
           packs[0].modelRepls.size() == 17);
    expect("OBJ with scale 2, rotation 0 90 0, offset 1 0 0", vert(3, 1) && near(vert(3, 1), 1, 0, -2));
    expect("glTF (data: URI buffer), its node's translation", vert(4, 0) && near(vert(4, 0), 0, 5, 0) && near(vert(4, 1), 1, 5, 0));
    expect("GLB, scale 1 2 1", vert(5, 0) && near(vert(5, 0), 0, 10, 0));
    expect("game:2 with offset 0 0 3", vert(6, 0) && near(vert(6, 0), 7, 8, 12) && near(vert(6, 1), 8, 8, 12));
    expect("models = arcade: not on the PC models", !r.models.count(7));
    expect("glTF with a .bin file, a bad scale value ignored", vert(0x15, 0) && near(vert(0x15, 0), 0, 5, 0));
    bool none = true;
    for (uint32_t id : {8u, 9u, 0xAu, 0xBu, 0xCu, 0xDu, 0xEu, 0xFu, 0x10u, 0x11u, 0x12u, 0x13u, 0x14u})
        if (r.models.count(id)) none = false, std::printf("mods test: model packs: malformed model %X was loaded\n", unsigned(id));
    expect("13 malformed files / lines: their models left alone", none);
    {
        ImportModel im;
        std::string err;
        expect("readGltf: a broken GLB chunk gives a message", !readGltf((dir / "models" / "brokenchunk.glb").string(), im, err) && !err.empty());
    }
    fs::remove_all(root, ec);
    return failed;
}

int modelFitTest(int& checks)
{
    // modelfit: lighting = / normals = parsing ([mod] and [model]), glTF NORMAL read and turned with its node, the
    // built model's normals (file / face) and kSmoothNormal, and xlatIndexPicture's matches on a small colour table
    int failed = 0;
    auto expect = [&](const char* what, bool ok) {
        ++checks;
        if (!ok) ++failed;
        std::printf("mods test: model fit: %-60s %s\n", what, ok ? "ok" : "FAILED");
    };
    expect("parse lighting = native / FLAT / x", parseModLighting(" native") == kLightingNative && parseModLighting("FLAT") == kLightingFlat &&
           parseModLighting("x") == -2);
    expect("parse normals = file / Face / smooth", parseModNormals("file") == kNormalsFile && parseModNormals("Face ") == kNormalsFace &&
           parseModNormals("smooth") == -2);
    std::error_code ec;
    const fs::path root = fs::temp_directory_path(ec) / ("hotd_model_fit_test_" + std::to_string(std::rand()));
    const fs::path dir = root / "fitpack";
    fs::create_directories(dir / "models", ec);
    // one triangle (0,0,0) (1,0,0) (0,1,0) (face normal +z) with NORMAL (1,0,0) at every corner, its node turned 90
    // degrees about z (quaternion (0, 0, 0.7071, 0.7071)): the normal read as (0,1,0)
    std::string bin(80, '\0');
    const float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0}, nrm[9] = {1, 0, 0, 1, 0, 0, 1, 0, 0};
    const uint16_t idx[3] = {0, 1, 2};
    std::memcpy(&bin[0], pos, 36), std::memcpy(&bin[36], nrm, 36), std::memcpy(&bin[72], idx, 6);
    {
        std::ofstream(dir / "models" / "n.bin", std::ios::binary).write(bin.data(), std::streamsize(bin.size()));
        std::ofstream(dir / "models" / "n.gltf") <<
            "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],"
            "\"nodes\":[{\"mesh\":0,\"rotation\":[0,0,0.70710678,0.70710678]}],"
            "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1},\"indices\":2}]}],"
            "\"buffers\":[{\"byteLength\":80,\"uri\":\"n.bin\"}],"
            "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":36},"
            "{\"buffer\":0,\"byteOffset\":72,\"byteLength\":6}],"
            "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
            "{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
            "{\"bufferView\":2,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}]}";
        std::ofstream(dir / "mod.ini") << "[mod]\nname = Fit\ntype = models\nlighting = flat\nnormals = face\n"
                                          "[model]\nid = 1\nfile = models/n.gltf\nnormals = file\nlighting = native\n"
                                          "[model]\nid = 2\nfile = models/n.gltf\n";
    }
    {
        ImportModel im;
        std::string err;
        const bool ok = readGltf((dir / "models" / "n.gltf").string(), im, err);
        const ImportModel::Tri* t = ok && im.tris.size() == 1 ? &im.tris[0] : nullptr;
        expect("readGltf: NORMAL read, turned with the node", t && t->hasN && std::fabs(t->n[0][0]) < 1e-4f &&
               std::fabs(t->n[0][1] - 1) < 1e-4f && std::fabs(t->n[2][2]) < 1e-4f);
    }
    const std::vector<ModPack> packs = findModPacks({root.string()});
    const bool parsed = packs.size() == 1 && packs[0].modelRepls.size() == 2;
    expect("mod.ini: [mod] lighting / normals, a [model]'s own win", parsed && packs[0].lighting == kLightingFlat &&
           packs[0].normals == kNormalsFace && modLightingFor(packs[0], &packs[0].modelRepls[0]) == kLightingNative &&
           modNormalsFor(packs[0], &packs[0].modelRepls[0]) == kNormalsFile && modLightingFor(packs[0], &packs[0].modelRepls[1]) == kLightingFlat &&
           modNormalsFor(packs[0], &packs[0].modelRepls[1]) == kNormalsFace);
    expect("defaults: lighting native, normals file", modLightingFor(ModPack{}, nullptr) == kLightingNative &&
           modNormalsFor(ModPack{}, nullptr) == kNormalsFile);
    StageData st;
    st.source = Source::PC;
    st.models[1].key = 1, st.models[2].key = 2;
    TexturePacks tp;
    tp.setActive(packs);
    const StageReplacements r = tp.build(st);
    auto vtx = [&](uint32_t id) -> const Vertex* { auto m = r.models.find(id); return m != r.models.end() && !m->second.empty() ? &m->second[0] : nullptr; };
    const Vertex* v1 = vtx(1);
    const Vertex* v2 = vtx(2);
    expect("normals = file: the file's normal, kSmoothNormal", v1 && std::fabs(v1->normal[1] - 1) < 1e-4f && (v1->flags & kSmoothNormal));
    expect("normals = face: the face's normal, no kSmoothNormal", v2 && std::fabs(std::fabs(v2->normal[2]) - 1) < 1e-4f && !(v2->flags & kSmoothNormal));
    fs::remove_all(root, ec);
    // xlatIndexPicture on a made-up table: neutral rows value = row * 8 * l / 63 in every channel; odd rows 1-27 a ramp
    // of (row * 9, 200, 40) * l / 63. Entry 7 = rows (3, 5, 9)
    std::vector<uint8_t> xlat(3 * 32 * 256, 0);
    for (int c = 0; c < 3; ++c)
        for (int row = 0; row < 32; ++row)
            for (int l = 0; l < 64; ++l) {
                const int top = (row & 1) && row < 29 ? (c == 0 ? row * 9 : c == 1 ? 200 : 40) : row * 8;
                xlat[(size_t(c) * 32 + size_t(row)) * 256 + size_t(l)] = uint8_t(top * l / 63);
            }
    std::vector<uint16_t> pal(1024, 0);
    pal[7] = uint16_t(3 | 5 << 5 | 9 << 10);
    ReplImage own, other;
    own.width = other.width = 8, own.height = other.height = 8;
    own.rgba.resize(256), other.rgba.resize(256);
    for (int i = 0; i < 64; ++i) {
        const int l = 20 + (i % 40);   // the export's colours of entry 7 at brightness l
        for (int c = 0; c < 3; ++c) own.rgba[size_t(i) * 4 + size_t(c)] = xlat[(size_t(c) * 32 + size_t((pal[7] >> (5 * c)) & 31)) * 256 + size_t(l)];
        own.rgba[size_t(i) * 4 + 3] = i == 0 ? 0 : 255;
        other.rgba[size_t(i) * 4] = 150, other.rgba[size_t(i) * 4 + 1] = 90, other.rgba[size_t(i) * 4 + 2] = uint8_t(i * 3), other.rgba[size_t(i) * 4 + 3] = 255;
    }
    const ReplImage a = xlatIndexPicture(own, xlat, pal, {7});
    bool entryOk = a.rgba[3] == 0;   // (the transparent texel)
    for (int i = 1; i < 64; ++i)
        entryOk = entryOk && a.rgba[size_t(i) * 4] == 7 && a.rgba[size_t(i) * 4 + 1] == 0x80 && a.rgba[size_t(i) * 4 + 3] == uint8_t(128 | (20 + i % 40));
    expect("index picture: the model's own colours -> its entry and brightness", entryOk);
    const ReplImage b = xlatIndexPicture(other, xlat, pal, {7});
    bool neutralOk = true;
    for (int i = 0; i < 64; ++i)
        for (int c = 0; c < 3; ++c) {
            const int row = b.rgba[size_t(i) * 4 + size_t(c)];
            neutralOk = neutralOk && row < 32 && (!(row & 1) || row >= 29) && (b.rgba[size_t(i) * 4 + 3] & 128);
        }
    expect("index picture: another picture -> neutral rows only, opaque", neutralOk);
    return failed;
}

int modelSourceTest(int& checks)
{
    // srclook: lighting = source and scene_tint = parsing ([mod] and [model]), and an arcade build: a material without a
    // picture gets a 1 x 1 white one keyed as a source picture (map y bit 12), its corners the Kd colour (0..31) and the
    // scene tint (0..127); lighting = native beside it stays native
    int failed = 0;
    auto expect = [&](const char* what, bool ok) {
        ++checks;
        if (!ok) ++failed;
        std::printf("mods test: source light: %-58s %s\n", what, ok ? "ok" : "FAILED");
    };
    expect("parse lighting = source / Source", parseModLighting("source") == kLightingSource && parseModLighting(" Source ") == kLightingSource);
    expect("parse scene_tint = 0.5 / 0 / 1 / 1.5 / x / empty", parseSceneTint("0.5") == 0.5f && parseSceneTint(" 0 ") == 0.0f &&
           parseSceneTint("1") == 1.0f && parseSceneTint("1.5") < 0 && parseSceneTint("x") < 0 && parseSceneTint("") < 0);
    std::error_code ec;
    const fs::path root = fs::temp_directory_path(ec) / ("hotd_model_source_test_" + std::to_string(std::rand()));
    const fs::path dir = root / "srcpack";
    fs::create_directories(dir / "models", ec);
    std::string bin(44, '\0');
    const float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    const uint16_t idx[3] = {0, 1, 2};
    std::memcpy(&bin[0], pos, 36), std::memcpy(&bin[36], idx, 6);
    std::ofstream(dir / "models" / "s.bin", std::ios::binary).write(bin.data(), std::streamsize(bin.size()));
    std::ofstream(dir / "models" / "s.gltf") <<
        "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],"
        "\"materials\":[{\"name\":\"m\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.5,1,1,1]}}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":0}]}],"
        "\"buffers\":[{\"byteLength\":44,\"uri\":\"s.bin\"}],"
        "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
        "{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}]}";
    std::ofstream(dir / "mod.ini") << "[mod]\nname = Src\ntype = models\nlighting = source\nscene_tint = 0.4\n"
                                      "[model]\nid = 1\nfile = models/s.gltf\nscene_tint = 0.1\n"
                                      "[model]\nid = 2\nfile = models/s.gltf\n"
                                      "[model]\nid = 3\nfile = models/s.gltf\nlighting = native\n";
    const std::vector<ModPack> packs = findModPacks({root.string()});
    const bool parsed = packs.size() == 1 && packs[0].modelRepls.size() == 3;
    expect("mod.ini: [mod] lighting = source, scene_tint; a [model]'s own wins", parsed && packs[0].lighting == kLightingSource &&
           std::fabs(packs[0].sceneTint - 0.4f) < 1e-6f && std::fabs(modSceneTintFor(packs[0], &packs[0].modelRepls[0]) - 0.1f) < 1e-6f &&
           std::fabs(modSceneTintFor(packs[0], &packs[0].modelRepls[1]) - 0.4f) < 1e-6f &&
           modLightingFor(packs[0], &packs[0].modelRepls[2]) == kLightingNative);
    expect("default scene_tint 0.25", std::fabs(modSceneTintFor(ModPack{}, nullptr) - kSceneTintDefault) < 1e-6f && kSceneTintDefault == 0.25f);
    {   // srcbright: source_light = <ambient>,<diffuse> and brightness = <x>
        float a = -1, d = -1;
        expect("parse source_light = 0.8, 0.5 / 0,0 / 2,2", parseSourceLight("0.8, 0.5", a, d) && a == 0.8f && d == 0.5f && parseSourceLight("0,0", a, d) &&
               a == 0.0f && d == 0.0f && parseSourceLight(" 2 , 2 ", a, d) && a == 2.0f && d == 2.0f);
        a = 0.3f, d = 0.4f;
        expect("source_light: one number / 3 / -1 / x / empty are refused (values kept)", !parseSourceLight("0.5", a, d) && !parseSourceLight("2.5,1", a, d) &&
               !parseSourceLight("-1,1", a, d) && !parseSourceLight("x,1", a, d) && !parseSourceLight("", a, d) && !parseSourceLight("0.5,", a, d) && a == 0.3f && d == 0.4f);
        expect("parse brightness = 1.2 / 0.1 / 4 / 0 / 5 / x", parseBrightness("1.2") == 1.2f && parseBrightness("0.1") == 0.1f && parseBrightness("4") == 4.0f &&
               parseBrightness("0") < 0 && parseBrightness("5") < 0 && parseBrightness("x") < 0 && parseBrightness("") < 0);
        ModPack pk;
        ModPack::ModelRepl mr;
        expect("no source_light / brightness: nothing set", !modSourceLightFor(pk, nullptr).any() && !modSourceLightFor(pk, &mr).any());
        pk.srcAmbient = 0.5f, pk.srcDiffuse = 0.6f, pk.brightness = 1.3f;
        mr.srcAmbient = 0.9f, mr.srcDiffuse = 0.2f;
        const SourceLight own = modSourceLightFor(pk, &mr), inh = modSourceLightFor(pk, nullptr);
        expect("a [model]'s own source_light wins, brightness comes from the pack", own.ambient == 0.9f && own.diffuse == 0.2f && own.brightness == 1.3f &&
               inh.ambient == 0.5f && inh.diffuse == 0.6f && inh.brightness == 1.3f);
        const fs::path root2 = fs::temp_directory_path(ec) / ("hotd_model_srcbright_test_" + std::to_string(std::rand()));
        fs::create_directories(root2 / "bp" / "models", ec);
        fs::copy_file(dir / "models" / "s.gltf", root2 / "bp" / "models" / "s.gltf", ec);
        fs::copy_file(dir / "models" / "s.bin", root2 / "bp" / "models" / "s.bin", ec);
        std::ofstream(root2 / "bp" / "mod.ini") << "[mod]\nname = Bright\ntype = models\nlighting = source\nsource_light = 0.5,0.8\nbrightness = 1.25\n"
                                                   "[model]\nid = 1\nfile = models/s.gltf\nbrightness = 2\n"
                                                   "[model]\nid = 2\nfile = models/s.gltf\nsource_light = 1,0\nbrightness = 9\n";
        const std::vector<ModPack> bp = findModPacks({root2.string()});
        const bool ok2 = bp.size() == 1 && bp[0].modelRepls.size() == 2;
        expect("mod.ini: [mod] source_light / brightness, a [model]'s own; a bad value is ignored", ok2 && bp[0].srcAmbient == 0.5f && bp[0].srcDiffuse == 0.8f &&
               bp[0].brightness == 1.25f && modSourceLightFor(bp[0], &bp[0].modelRepls[0]).brightness == 2.0f &&
               modSourceLightFor(bp[0], &bp[0].modelRepls[0]).ambient == 0.5f && modSourceLightFor(bp[0], &bp[0].modelRepls[1]).ambient == 1.0f &&
               modSourceLightFor(bp[0], &bp[0].modelRepls[1]).diffuse == 0.0f && modSourceLightFor(bp[0], &bp[0].modelRepls[1]).brightness == 1.25f);
        fs::remove_all(root2, ec);
    }
    StageData st;
    st.source = Source::Arcade;
    st.textureSets.resize(1);
    st.textureSets[0].shading = Shading::Model2Indexed;
    st.textureSets[0].xlat.assign(3 * 32 * 256, 128);
    st.textureSets[0].basePalette.assign(1024, 0);
    st.models[1].key = 1, st.models[2].key = 2, st.models[3].key = 3;
    TexturePacks tp;
    if (parsed) tp.setActive(packs);
    const StageReplacements r = tp.build(st);
    auto vtx = [&](uint32_t id) -> const Vertex* { auto m = r.models.find(id); return m != r.models.end() && !m->second.empty() ? &m->second[0] : nullptr; };
    auto entryOf = [&](const Vertex* v) -> const StageReplacements::Entry* {
        if (!v || r.sets.empty() || !(v->flags & kTextured) || (v->lodCoef >> 5) == 0) return nullptr;
        for (const StageReplacements::Entry& e : r.sets[0])
            if (e.key == kVirtualKey + (v->lodCoef >> 5) - 1u) return &e;
        return nullptr;
    };
    const Vertex* v1 = vtx(1);
    const Vertex* v2 = vtx(2);
    const StageReplacements::Entry* e1 = entryOf(v1);
    expect("source: a white 1 x 1 picture, keyed as source", e1 && e1->source && !e1->native && e1->image < r.images.size() &&
           r.images[e1->image]->width == 1 && r.images[e1->image]->rgba[0] == 255);
    expect("source: Kd on the corners (0..31), the scene tint (0..127)", v1 && v1->color[0] == 15 && v1->color[1] == 31 && v1->color[2] == 31 &&
           v1->color[3] == 13 && v2 && v2->color[3] == 51);
    const StageReplacements::Entry* e3 = entryOf(vtx(3));
    expect("lighting = native beside it: not a source picture", !e3 || !e3->source);
    fs::remove_all(root, ec);
    return failed;
}

int modelAlphaTest(int& checks)
{
    // srclook: glTF alphaMode: BLEND (kSoftAlpha on its triangles, a kSoftFringe copy of each at the end, blendFrom),
    // MASK's alphaCutoff (Vertex::lodCoef bits 0-4), OPAQUE / none as before (no flags, no cutoff)
    int failed = 0;
    auto expect = [&](const char* what, bool ok) {
        ++checks;
        if (!ok) ++failed;
        std::printf("mods test: glTF alpha: %-60s %s\n", what, ok ? "ok" : "FAILED");
    };
    std::error_code ec;
    const fs::path root = fs::temp_directory_path(ec) / ("hotd_model_alpha_test_" + std::to_string(std::rand()));
    const fs::path dir = root / "alphapack";
    fs::create_directories(dir / "models", ec);
    writePngRgba((dir / "models" / "p.png").string(), 2, 2, std::vector<uint8_t>(16, 128));
    // two triangles (material 0 and 1) of one mesh, the same corners
    std::string bin(48, '\0');
    const float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    const uint16_t idx[3] = {0, 1, 2};
    std::memcpy(&bin[0], pos, 36), std::memcpy(&bin[36], idx, 6);
    std::ofstream(dir / "models" / "a.bin", std::ios::binary).write(bin.data(), std::streamsize(bin.size()));
    auto gltf = [&](const std::string& name, const std::string& mat0, const std::string& mat1) {
        std::ofstream(dir / "models" / name) <<
            "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],"
            "\"images\":[{\"uri\":\"p.png\"}],\"textures\":[{\"source\":0}],"
            "\"materials\":[{\"name\":\"a\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}" + mat0 + "},"
            "{\"name\":\"b\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}" + mat1 + "}],"
            "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":0},"
            "{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":1}]}],"
            "\"buffers\":[{\"byteLength\":48,\"uri\":\"a.bin\"}],"
            "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}],"
            "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
            "{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}]}";
    };
    gltf("blend.gltf", ",\"alphaMode\":\"BLEND\"", "");
    gltf("mask.gltf", ",\"alphaMode\":\"MASK\",\"alphaCutoff\":0.3", ",\"alphaMode\":\"OPAQUE\"");
    gltf("add.gltf", ",\"alphaMode\":\"BLEND\",\"extras\":{\"hotd2_blend\":\"add\"}", ",\"alphaMode\":\"BLEND\"");   // (rigfix: additive)
    std::ofstream(dir / "mod.ini") << "[mod]\nname = Alpha\ntype = models\n"
                                      "[model]\nid = 1\nfile = models/blend.gltf\n"
                                      "[model]\nid = 2\nfile = models/mask.gltf\n"
                                      "[model]\nid = 3\nfile = models/add.gltf\n";
    {
        ImportModel im;
        std::string err;
        const bool ok = readGltf((dir / "models" / "mask.gltf").string(), im, err);
        expect("readGltf: alphaMode MASK + alphaCutoff 0.3, OPAQUE", ok && im.mats.size() == 2 && im.mats[0].alphaMode == kAlphaMask &&
               std::fabs(im.mats[0].alphaCutoff - 0.3f) < 1e-6f && im.mats[1].alphaMode == kAlphaOpaque);
    }
    {
        ImportModel im;
        std::string err;
        const bool ok = readGltf((dir / "models" / "add.gltf").string(), im, err);
        expect("readGltf: extras hotd2_blend = add: additive", ok && im.mats.size() == 2 && im.mats[0].additive && !im.mats[1].additive);
    }
    const std::vector<ModPack> packs = findModPacks({root.string()});
    for (const Source src : {Source::Arcade, Source::PC}) {
        StageData st;
        st.source = src;
        st.textureSets.resize(1);
        st.textureSets[0].shading = src == Source::Arcade ? Shading::Model2Indexed : Shading::DirectRgba;
        if (src == Source::Arcade) st.textureSets[0].xlat.assign(3 * 32 * 256, 128), st.textureSets[0].basePalette.assign(1024, 0);
        st.models[1].key = 1, st.models[2].key = 2;
        st.models[3].key = 3;
        TexturePacks tp;
        tp.setActive(packs);
        const StageReplacements r = tp.build(st);
        const auto m1 = r.models.find(1), m2 = r.models.find(2);
        const auto bf = r.blendFrom.find(1);
        const bool blendOk = m1 != r.models.end() && m1->second.size() == 9 && bf != r.blendFrom.end() && bf->second == 6 &&
                             (m1->second[0].flags & kSoftAlpha) && !(m1->second[0].flags & kSoftFringe) && !(m1->second[3].flags & kSoftAlpha) &&
                             (m1->second[6].flags & (kSoftAlpha | kSoftFringe)) == (kSoftAlpha | kSoftFringe);
        expect(src == Source::Arcade ? "arcade: BLEND: soft triangles + their fringe copies at the end" : "PC: BLEND: soft triangles + their fringe copies at the end", blendOk);
        const bool maskOk = m2 != r.models.end() && m2->second.size() == 6 && !r.blendFrom.count(2) &&
                            (m2->second[0].lodCoef & 31) == 10 && (m2->second[3].lodCoef & 31) == 0 && !(m2->second[0].flags & kSoftAlpha);
        expect(src == Source::Arcade ? "arcade: MASK's cutoff in lodCoef bits 0-4, OPAQUE none" : "PC: MASK's cutoff in lodCoef bits 0-4, OPAQUE none", maskOk);
        // rigfix: an additive material (extras hotd2_blend = add): left out of the solid triangles (kSoftFringe alone),
        // the BLEND one's fringe copy, then the additive copy at the very end (addFrom)
        const auto m3 = r.models.find(3);
        const auto a3 = r.addFrom.find(3), b3 = r.blendFrom.find(3);
        const bool addOk = m3 != r.models.end() && m3->second.size() == 12 && a3 != r.addFrom.end() && a3->second == 9 && b3 != r.blendFrom.end() &&
                           b3->second == 6 && (m3->second[0].flags & (kSoftAlpha | kSoftFringe)) == kSoftFringe &&
                           (m3->second[9].flags & (kSoftAlpha | kSoftFringe)) == kSoftFringe && (m3->second[6].flags & kSoftAlpha);
        expect(src == Source::Arcade ? "arcade: additive: left out of the solid, its copy last (addFrom)" : "PC: additive: left out of the solid, its copy last (addFrom)", addOk);
    }
    fs::remove_all(root, ec);
    return failed;
}

int exportStageTextures(const StageData& stage, const std::string& folder, ExportIndex& index, const std::set<int>* bloodLayers)
{
    std::error_code ec;
    fs::create_directories(folder, ec);
    int written = 0;
    for (TexEntry& e : listStageTextures(stage, false)) {
        if (bloodLayers && bloodLayers->count(int(e.key))) e.blood = true;
        auto [it, fresh] = index.rows.emplace(e.id, ExportIndex::Row{});
        ExportIndex::Row& row = it->second;
        row.chapters.insert(stage.stage + 1);
        row.translucent |= e.translucent;
        row.blood |= e.blood;
        for (const std::string& u : e.users)
            if (row.users.size() < 16) row.users.insert(u);
        for (const auto& [pal, luma] : e.palettes) row.palettes.insert(pal);
        // arcade blood: the texture again in the blood colour entry (1023) alone, <id>-c1023 (a yellow-blood pack
        // recolours these)
        if (e.palettes.count(1023) && row.bloodFile.empty()) {
            TexEntry eb = e;
            eb.palette = 1023;
            eb.lumaBase = e.palettes.at(1023);
            ReplImage img;
            if (textureRgba(stage, eb, img)) {
                row.bloodFile = "blood-" + e.label + "_" + paletteId(e.id, 1023) + ".png";
                if (writePngRgba((fs::path(folder) / row.bloodFile).string(), img.width, img.height, img.rgba)) ++written;
            }
        }
        if (!fresh) continue;
        ReplImage img;
        if (!textureRgba(stage, e, img)) continue;
        row.file = e.label + "_" + e.id + ".png";
        row.width = img.width;
        row.height = img.height;
        if (writePngRgba((fs::path(folder) / row.file).string(), img.width, img.height, img.rgba)) ++written;
    }
    return written;
}

bool writeExportIndex(const ExportIndex& index, const std::string& file, const std::string& source)
{
    std::ofstream f(file);
    if (!f) return false;
    f << "# hotd --export-textures (" << source << " models): one line per texture. The ID (the name's last part, after the\n"
         "# last '_') is what a pack's PNG must end with; the rest of the name is free. docs/mods.md\n"
         "# Arcade: the picture applies to every polygon colour (palette entry) the texture is drawn in; <id>-c<entry>\n"
         "# applies to that entry only (palettes column; 1023 = the blood colour, written as blood-*-c1023.png).\n"
         "# id\tfile\twidth\theight\tflags\tchapters\tpalettes\tused by\n";
    for (const auto& [id, r] : index.rows) {
        if (r.file.empty()) continue;
        std::string flags;
        if (r.blood) flags += "blood ";
        if (r.translucent) flags += "translucent ";
        if (flags.empty()) flags = "-";
        else flags.pop_back();
        std::string ch, us, pl;
        for (int c : r.chapters) ch += (ch.empty() ? "" : ",") + std::to_string(c);
        for (const std::string& u : r.users) us += (us.empty() ? "" : " ") + u;
        for (uint16_t p : r.palettes) pl += (pl.empty() ? "" : ",") + std::to_string(p);
        f << id << '\t' << r.file << '\t' << r.width << '\t' << r.height << '\t' << flags << '\t' << ch << '\t'
          << (pl.empty() ? "-" : pl) << '\t' << us << '\n';
        if (!r.bloodFile.empty())
            f << paletteId(id, 1023) << '\t' << r.bloodFile << '\t' << r.width << '\t' << r.height << "\tblood\t" << ch << "\t1023\t" << us << '\n';
    }
    return true;
}

} // namespace hotd

#include "assets/arcade_loader.h"
#include "assets/pc_loader.h"

namespace hotd {

int exportTextures(const std::string& folder, int models, const std::string& regions, const std::string& pcDir, std::string& err)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    const std::string src = models == 1 ? "pc" : "arcade";
    const std::string dir = (fs::path(folder) / src).string();
    fs::create_directories(dir, ec);
    if (ec) { err = "cannot make " + dir + ": " + ec.message(); return -1; }
    std::vector<uint32_t> ids;
    for (uint32_t id = 1; id < 0x2000; ++id) ids.push_back(id);   // every model the game may draw (as GameView::init)
    ExportIndex index;
    int written = 0, stages = 0;
    if (models == 1) {
        if (pcDir.empty()) { err = "no PC files (the launcher's PC folder, or --pc)"; return -1; }
        PcSource pc(PcConfig{pcDir, 0});
        if (!pc.available()) { err = pc.status(); return -1; }
        for (int c = 0; c <= 6; ++c) {   // chapters 1-4, then WORLD5 / WORLD6 (the prologue / ending scenes)
            pc.requestModels(c, ids);
            std::string e;
            std::unique_ptr<StageData> st = pc.loadStage(c, e);
            if (!st) { std::fprintf(stderr, "export: PC stage %d: %s\n", c, e.c_str()); continue; }
            ++stages;
            // the blood texels: where the green blood set differs from the red one (BIGGER.VMC / B_RED)
            std::set<int> blood;
            if (!st->textureSets.empty()) {
                const TextureSet& ts = st->textureSets[0];
                std::vector<std::vector<uint8_t>> green;
                std::string be;
                if (pcBloodPages(pcDir, 1, ts.pageIds, green, be) && green.size() == ts.layers.size())
                    for (size_t l = 0; l < green.size(); ++l)
                        for (size_t i = 0; i + 3 < green[l].size() && i + 3 < ts.layers[l].size(); i += 4)
                            if (green[l][i + 3] && ts.layers[l][i + 3] && (green[l][i] != ts.layers[l][i] || green[l][i + 1] != ts.layers[l][i + 1])) {
                                blood.insert(int(l));
                                break;
                            }
            }
            written += exportStageTextures(*st, dir, index, &blood);
            std::fprintf(stderr, "export: PC stage %d: %d files so far\n", c, written);
        }
    } else {
        ArcadeSource arc(ArcadeConfig{regions, std::string(), std::string(), true, false});
        if (!arc.available()) { err = arc.status(); return -1; }
        for (int c = 0; c < arc.stageCount(); ++c) {
            arc.requestModels(c, ids);
            std::string e;
            std::unique_ptr<StageData> st = arc.loadStage(c, e);
            if (!st) { std::fprintf(stderr, "export: arcade chapter %d: %s\n", c + 1, e.c_str()); continue; }
            ++stages;
            written += exportStageTextures(*st, dir, index);
            std::fprintf(stderr, "export: arcade chapter %d: %d files so far\n", c + 1, written);
        }
    }
    if (!stages) { err = "no stage could be loaded"; return -1; }
    writeExportIndex(index, (fs::path(dir) / "index.tsv").string(), src);
    return written;
}

} // namespace hotd

namespace hotd {

namespace {

// one model as OBJ + MTL + its pictures (custom models start from it: the same space, the same parts)
bool writeModelObj(const StageData& stage, const Model& model, const std::string& dir, std::string& err, bool gltf = false)
{
    struct Prim { std::vector<float> pos, uv; };   // modkit: the same triangles for the glTF file (--export-all)
    std::map<std::string, Prim> prims;
    std::map<std::string, std::array<float, 3>> matRgb;
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories(dir, ec);
    char base[64];
    std::snprintf(base, sizeof base, "%s_o%04x", sanitise(model.name.empty() ? "model" : model.name).c_str(), unsigned(model.key));
    std::ofstream obj(fs::path(dir) / (std::string(base) + ".obj")), mtl(fs::path(dir) / (std::string(base) + ".mtl"));
    if (!obj || !mtl) { err = "cannot write " + dir; return false; }
    obj << "# hotd --export-models: model " << std::hex << model.key << std::dec << " (" << model.name << "), "
        << sourceName(stage.source) << " models, in its own space (left-handed: x right, y up, z forward). docs/mods.md\n"
        << "mtllib " << base << ".mtl\n";
    std::map<std::string, std::string> mats;   // material name -> picture file ("" = untextured)
    std::string cur;
    size_t nv = 0;
    const int set = std::clamp(model.preferredVariant, 0, std::max(int(stage.textureSets.size()) - 1, 0));
    for (const Mesh& me : model.meshes) {
        if (me.variant >= 0 && me.variant != model.preferredVariant) continue;
        for (size_t i = 0; i + 2 < me.vertices.size(); i += 3) {
            const Vertex& v0 = me.vertices[i];
            std::string mat;
            float w = 1, h = 1;
            if (v0.flags & kTextured) {
                TexEntry e;
                const TextureSet& ts = stage.textureSets[size_t(stage.source == Source::PC ? 0 : set)];
                if (stage.source == Source::PC) {
                    if (v0.layer >= ts.pageIds.size()) continue;
                    char b[24];
                    std::snprintf(b, sizeof b, "page_p%04u", unsigned(ts.pageIds[v0.layer]));
                    mat = b;
                    e.set = 0;
                    e.key = v0.layer;
                    e.width = e.height = ts.width;
                } else {
                    e.set = set;
                    e.sheet = v0.layer & 1;
                    e.x = v0.rect[0];
                    e.y = v0.rect[1];
                    e.width = v0.rect[2];
                    e.height = v0.rect[3];
                    e.translucent = (v0.flags & kTranslucent) != 0;
                    e.palette = v0.palette;
                    e.lumaBase = uint8_t(v0.color[3] & 0x7F);
                    if (ts.layers.size() < 2 || e.width > 2048 || e.height > 1024) continue;
                    mat = "tex_" + arcadeHash(ts, e.sheet, e.x, e.y, e.width, e.height) + "-c" + std::to_string(e.palette);
                }
                w = float(e.width);
                h = float(e.height);
                if (!mats.count(mat)) {
                    ReplImage img;
                    if (!fs::exists(fs::path(dir) / (mat + ".png"), ec) && textureRgba(stage, e, img)) writePngRgba((fs::path(dir) / (mat + ".png")).string(), img.width, img.height, img.rgba);
                    mats[mat] = mat + ".png";
                    mtl << "newmtl " << mat << "\nKd 1 1 1\nmap_Kd " << mat << ".png\n\n";
                }
            } else {
                char b[32];
                float rgb[3];
                if (stage.source == Source::PC) {
                    for (int c = 0; c < 3; ++c) rgb[c] = v0.color[c] / 255.0f;
                } else {
                    const TextureSet& ts = stage.textureSets[size_t(set)];
                    const uint16_t p = v0.palette < ts.basePalette.size() ? ts.basePalette[v0.palette] : 0x7FFF;
                    rgb[0] = (p & 31) / 31.0f, rgb[1] = ((p >> 5) & 31) / 31.0f, rgb[2] = ((p >> 10) & 31) / 31.0f;
                }
                std::snprintf(b, sizeof b, "colour_%02x%02x%02x", int(rgb[0] * 255), int(rgb[1] * 255), int(rgb[2] * 255));
                mat = b;
                if (!mats.count(mat)) {
                    mats[mat] = "";
                    matRgb[mat] = {rgb[0], rgb[1], rgb[2]};
                    mtl << "newmtl " << mat << "\nKd " << rgb[0] << ' ' << rgb[1] << ' ' << rgb[2] << "\n\n";
                }
            }
            if (mat != cur) { obj << "usemtl " << mat << "\n"; cur = mat; }
            { Prim& pr = prims[mat]; for (int k = 0; k < 3; ++k) { const Vertex& v = me.vertices[i + size_t(k)]; pr.pos.insert(pr.pos.end(), {v.pos[0], v.pos[1], v.pos[2]}); pr.uv.insert(pr.uv.end(), {v.uv[0] / w, v.uv[1] / h}); } }
            for (int k = 0; k < 3; ++k) {
                const Vertex& v = me.vertices[i + size_t(k)];
                obj << "v " << v.pos[0] << ' ' << v.pos[1] << ' ' << v.pos[2] << "\n";
                obj << "vt " << v.uv[0] / w << ' ' << 1.0f - v.uv[1] / h << "\n";
            }
            obj << "f " << nv + 1 << '/' << nv + 1 << ' ' << nv + 2 << '/' << nv + 2 << ' ' << nv + 3 << '/' << nv + 3 << "\n";
            nv += 3;
        }
    }
    if (!nv) { err = "model has no triangles"; return false; }
    if (gltf) {   // model.gltf + model.bin (the same pictures): Blender opens it directly; the same space and units as the OBJ
        std::vector<unsigned char> bin;
        std::string accessors, views, prs, mts, imgs, texs;
        int ai = 0, mi = 0, ii = 0;
        auto put = [&](const std::vector<float>& a) { const size_t at = bin.size(); bin.resize(at + a.size() * 4); std::memcpy(bin.data() + at, a.data(), a.size() * 4); return at; };
        for (const auto& [mat, pr] : prims) {
            const size_t pAt = put(pr.pos), uAt = put(pr.uv), n = pr.pos.size() / 3;
            float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
            for (size_t k = 0; k < n; ++k) for (int c = 0; c < 3; ++c) { lo[c] = std::min(lo[c], pr.pos[k * 3 + size_t(c)]); hi[c] = std::max(hi[c], pr.pos[k * 3 + size_t(c)]); }
            char b[640];
            std::snprintf(b, sizeof b, "{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu},{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu}", pAt, n * 12, uAt, n * 8);
            views += (views.empty() ? "" : ",") + std::string(b);
            std::snprintf(b, sizeof b, "{\"bufferView\":%d,\"componentType\":5126,\"count\":%zu,\"type\":\"VEC3\",\"min\":[%g,%g,%g],\"max\":[%g,%g,%g]},{\"bufferView\":%d,\"componentType\":5126,\"count\":%zu,\"type\":\"VEC2\"}", ai * 2, n, lo[0], lo[1], lo[2], hi[0], hi[1], hi[2], ai * 2 + 1, n);
            accessors += (accessors.empty() ? "" : ",") + std::string(b);
            std::snprintf(b, sizeof b, "{\"attributes\":{\"POSITION\":%d,\"TEXCOORD_0\":%d},\"material\":%d,\"mode\":4}", ai * 2, ai * 2 + 1, mi);
            prs += (prs.empty() ? "" : ",") + std::string(b);
            if (mats[mat].empty()) {
                const auto& c = matRgb[mat];
                std::snprintf(b, sizeof b, "{\"name\":\"%s\",\"doubleSided\":true,\"pbrMetallicRoughness\":{\"baseColorFactor\":[%g,%g,%g,1],\"metallicFactor\":0,\"roughnessFactor\":1}}", mat.c_str(), c[0], c[1], c[2]);
            } else {
                imgs += (imgs.empty() ? "" : ",") + std::string("{\"uri\":\"") + mats[mat] + "\"}";
                texs += (texs.empty() ? "" : ",") + std::string("{\"source\":") + std::to_string(ii) + "}";
                std::snprintf(b, sizeof b, "{\"name\":\"%s\",\"doubleSided\":true,\"alphaMode\":\"MASK\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":%d},\"metallicFactor\":0,\"roughnessFactor\":1}}", mat.c_str(), ii);
                ++ii;
            }
            mts += (mts.empty() ? "" : ",") + std::string(b);
            ++ai;
            ++mi;
        }
        { std::ofstream bf(fs::path(dir) / (std::string(base) + ".bin"), std::ios::binary); bf.write(reinterpret_cast<const char*>(bin.data()), std::streamsize(bin.size())); }
        std::ofstream gf(fs::path(dir) / (std::string(base) + ".gltf"));
        gf << "{\"asset\":{\"version\":\"2.0\",\"generator\":\"hotd --export-all (the player\u0027s own files; never share)\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0,\"name\":\"" << base
           << "\"}],\"meshes\":[{\"primitives\":[" << prs << "]}],\"materials\":[" << mts << "],"
           << (imgs.empty() ? "" : "\"images\":[" + imgs + "],\"textures\":[" + texs + "],")
           << "\"accessors\":[" << accessors << "],\"bufferViews\":[" << views << "],\"buffers\":[{\"uri\":\"" << base << ".bin\",\"byteLength\":" << bin.size() << "}]}\n";
    }
    return true;
}

} // namespace

int exportModels(const std::string& folder, int models, const std::string& regions, const std::string& pcDir,
                 const std::vector<uint32_t>& ids, std::string& err)
{
    namespace fs = std::filesystem;
    const std::string dir = (fs::path(folder) / (models == 1 ? "pc" : "arcade") / "models").string();
    std::set<uint32_t> left(ids.begin(), ids.end());
    int written = 0;
    auto take = [&](const StageData& st) {
        for (auto it = left.begin(); it != left.end();) {
            auto m = st.models.find(*it);
            std::string e;
            if (m != st.models.end() && m->second.triangleCount() > 0 && writeModelObj(st, m->second, dir, e)) {
                ++written;
                it = left.erase(it);
            } else {
                ++it;
            }
        }
    };
    if (models == 1) {
        PcSource pc(PcConfig{pcDir, 0});
        if (!pc.available()) { err = pc.status(); return -1; }
        for (int c = 0; c <= 6 && !left.empty(); ++c) {
            pc.requestModels(c, ids);
            std::string e;
            if (auto st = pc.loadStage(c, e)) take(*st);
        }
    } else {
        ArcadeSource arc(ArcadeConfig{regions, std::string(), std::string(), true, false});
        if (!arc.available()) { err = arc.status(); return -1; }
        for (int c = 0; c < arc.stageCount() && !left.empty(); ++c) {
            arc.requestModels(c, ids);
            std::string e;
            if (auto st = arc.loadStage(c, e)) take(*st);
        }
    }
    for (uint32_t id : left) std::fprintf(stderr, "export: model %X: not found (or no triangles)\n", unsigned(id));
    return written;
}

// hotd --export-all: every model of every stage as OBJ + glTF (+ .mtl, .bin, PNG) in <folder>/<arcade|pc>/models/, each ID once (the first stage
// that has it); index rows: id, label, file, triangles, stage
int exportAllModels(const std::string& folder, int models, const std::string& regions, const std::string& pcDir,
                    std::vector<std::string>& index, std::string& err)
{
    namespace fs = std::filesystem;
    const std::string src = models == 1 ? "pc" : "arcade", dir = (fs::path(folder) / src).string();
    std::vector<uint32_t> ids;
    for (uint32_t id = 1; id < 0x2000; ++id) ids.push_back(id);
    std::set<uint32_t> done;
    int written = 0;
    auto take = [&](const StageData& st, const std::string& stageName) {
        for (const auto& [id, m] : st.models) {
            if (done.count(id) || m.triangleCount() <= 0) continue;
            std::string e;
            if (!writeModelObj(st, m, dir, e, true)) continue;
            done.insert(id);
            ++written;
            char base[64], row[256];
            std::snprintf(base, sizeof base, "%s_o%04x", sanitise(m.name.empty() ? "model" : m.name).c_str(), unsigned(m.key));
            std::snprintf(row, sizeof row, "%04x\t%s\t%s/%s.gltf\t%s/%s.obj\t%d\t%s", unsigned(id), m.name.c_str(), src.c_str(), base, src.c_str(), base, int(m.triangleCount()), stageName.c_str());
            index.push_back(row);
        }
    };
    if (models == 1) {
        PcSource pc(PcConfig{pcDir, 0});
        if (!pc.available()) { err = pc.status(); return -1; }
        for (int c = 0; c <= 6; ++c) {
            pc.requestModels(c, ids);
            std::string e;
            if (auto st = pc.loadStage(c, e)) take(*st, "pc stage " + std::to_string(c));
            std::fprintf(stderr, "export: PC stage %d: %d models so far\n", c, written);
        }
    } else {
        ArcadeSource arc(ArcadeConfig{regions, std::string(), std::string(), true, false});
        if (!arc.available()) { err = arc.status(); return -1; }
        for (int c = 0; c < arc.stageCount(); ++c) {
            arc.requestModels(c, ids);
            std::string e;
            if (auto st = arc.loadStage(c, e)) take(*st, "arcade chapter " + std::to_string(c + 1));
            std::fprintf(stderr, "export: arcade chapter %d: %d models so far\n", c + 1, written);
        }
    }
    return written;
}


// totd-typewriter: id = totd-typewriter replaces the Typing of the Dead 0 back prop (a synthetic model the game adds to
// each stage), with the arcade light row / the PC's shaded colors; a stage without it, and no active pack, change nothing
int backPropModTest(int& checks)
{
    int failed = 0;
    std::error_code ec;
    const std::filesystem::path root = std::filesystem::temp_directory_path(ec) / ("hotd_backprop_test_" + std::to_string(std::rand()));
    std::filesystem::create_directories(root / "prop" / "models", ec);
    {
        std::ofstream o(root / "prop" / "models" / "t.obj");
        o << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
        std::ofstream m(root / "prop" / "mod.ini");
        m << "[mod]\nname = Back Prop Test\ntype = models\nmodels = both\n[model]\nid = totd-typewriter\nfile = models\\t.obj\n";
    }
    const std::vector<ModPack> packs = findModPacks({root.string()});
    auto expect = [&](const char* what, bool ok) {
        ++checks;
        if (!ok) ++failed;
        std::printf("mods test: back prop: %-58s %s\n", what, ok ? "ok" : "FAILED");
    };
    expect("id = totd-typewriter parses as the back prop", packs.size() == 1 && packs[0].modelRepls.size() == 1 &&
           packs[0].modelRepls[0].id == kBackPropModelId);
    for (const Source src : {Source::Arcade, Source::PC}) {
        StageData st;
        st.source = src;
        st.models[kBackPropModelId].key = kBackPropModelId;
        st.models[1].key = 1;
        TexturePacks tp;
        tp.setActive(packs);
        const StageReplacements r = tp.build(st);
        auto it = r.models.find(kBackPropModelId);
        const bool there = it != r.models.end() && it->second.size() == 3;
        expect(src == Source::PC ? "PC: the prop's mesh replaced, the other model not" : "arcade: the prop's mesh replaced, the other model not",
               there && !r.models.count(1));
        if (there && src == Source::Arcade)
            expect("arcade: lit by the typewriter's light row (13)", ((it->second[0].flags >> kLightParamShift) & 31) == 13);
        if (there && src == Source::PC)
            expect("PC: its colors shaded by the face's direction", it->second[0].color[0] >= 60 && it->second[0].color[0] <= 68);
        TexturePacks none;   // (mods Off: the built-in typewriter stays)
        expect("no active pack: nothing replaced", none.build(st).models.empty());
        StageData bare;   // (a stage without the prop: nothing is added)
        bare.source = src;
        bare.models[1].key = 1;
        expect("a stage without the prop: left alone", !tp.build(bare).models.count(kBackPropModelId));
    }
    std::filesystem::remove_all(root, ec);
    return failed;
}

} // namespace hotd
