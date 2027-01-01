// Scripted scenes: the scene.ini format and its evaluation (game/scene_script.h, docs/modding/scenes.md)
#include "game/scene_script.h"

#include "assets/model_import.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace hotd::scene {

namespace {

constexpr float kPi = 3.14159265358979f;

std::string trim(const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) --b;
    return s.substr(a, b - a);
}
std::string lower(std::string s)
{
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
// comma separated numbers; false: anything that is not one
bool numbers(const std::string& v, std::vector<float>& out)
{
    out.clear();
    std::stringstream ss(v);
    std::string part;
    while (std::getline(ss, part, ',')) {
        part = trim(part);
        if (part.empty()) return false;
        char* end = nullptr;
        const float f = std::strtof(part.c_str(), &end);
        if (!end || *end) return false;
        out.push_back(f);
    }
    return !out.empty();
}
bool onOff(const std::string& v) { const std::string l = lower(v); return l == "on" || l == "1" || l == "yes" || l == "true"; }

} // namespace

float evalCurve(const std::vector<Key>& k, float t, float fallback)
{
    if (k.empty()) return fallback;
    if (t <= k.front().time) return k.front().value;
    if (t >= k.back().time) return k.back().value;
    // the segment holding t (keys sorted by time)
    size_t i = size_t(std::upper_bound(k.begin(), k.end(), t, [](float x, const Key& a) { return x < a.time; }) - k.begin()) - 1;
    const Key& a = k[i];
    const Key& b = k[i + 1];
    const float dt = b.time - a.time;
    if (dt <= 0) return b.value;
    const float s = (t - a.time) / dt, s2 = s * s, s3 = s2 * s;
    const float h00 = 2 * s3 - 3 * s2 + 1, h10 = s3 - 2 * s2 + s, h01 = -2 * s3 + 3 * s2, h11 = s3 - s2;
    return h00 * a.value + h10 * dt * a.out + h01 * b.value + h11 * dt * b.in;
}

bool parse(const std::string& text, const std::string& dir, Script& out)
{
    out = Script{};
    out.dir = dir;
    std::istringstream in(text);
    std::string line, section;
    int lineNo = 0;
    std::vector<float> n;
    auto problem = [&](const std::string& m) { out.problems.push_back("line " + std::to_string(lineNo) + ": " + m); };
    auto file = [&](const std::string& v) {
        const std::string f = importInsideDir(dir, v);
        if (f.empty()) problem(v + ": not a file inside the mod's folder");
        return f;
    };
    auto vec3 = [&](const std::string& k, const std::string& v, V3& o) {
        if (!numbers(v, n) || n.size() != 3) { problem(k + " = x, y, z"); return; }
        o = {n[0], n[1], n[2]};
    };
    static const char* const kChan[kChannels] = {"pos.x", "pos.y", "pos.z", "target.x", "target.y", "target.z", "roll", "fov"};
    while (std::getline(in, line)) {
        ++lineNo;
        if (const size_t sc = line.find(';'); sc != std::string::npos) line.resize(sc);
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        if (line[0] == '[') {
            section = lower(trim(line.substr(1, line.find(']') - 1)));
            if (section == "piece") out.pieces.emplace_back(), out.pieces.back().line = lineNo;
            else if (section == "camera") out.cameras.emplace_back(), out.cameras.back().line = lineNo;
            else if (section == "actor") out.actors.emplace_back(), out.actors.back().line = lineNo;
            else if (section == "sound") out.sounds.emplace_back(), out.sounds.back().line = lineNo;
            else if (section == "picture" || section == "caption") out.pictures.emplace_back(), out.pictures.back().line = lineNo;
            else if (section != "scene" && section != "environment") problem("[" + section + "]: not a scene section");
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos) { problem("expected key = value"); continue; }
        const std::string k = lower(trim(line.substr(0, eq))), v = trim(line.substr(eq + 1));
        const float f = std::strtof(v.c_str(), nullptr);
        const int i = std::atoi(v.c_str());
        if (section == "scene") {
            if (k == "name") out.name = v;
            else if (k == "rate") out.rate = f > 0 ? f : 60;
            else if (k == "length") out.length = std::max(0, i);
            else if (k == "fov") out.fov = f;
            else if (k == "near") out.nearZ = f;
            else if (k == "far") out.farZ = f;
            else if (k == "ambient") out.ambient = f;
            else if (k == "diffuse") out.diffuse = f;
            else if (k == "intro") out.intro = onOff(v);
            else if (k == "menu_filter") out.menuFilter = onOff(v);
            else if (k == "rigs_with") out.rigsWith = lower(v);
            else if (k == "caption_font") out.captionFont = file(v);
            else if (k == "caption_size") out.captionSize = std::max(4.0f, f);
            else if (k == "caption_spacing") out.captionSpacing = std::clamp(f, -0.5f, 2.0f);
            else if (k == "caption_bold") out.captionBold = onOff(v);
            else if (k == "clear") {
                out.clearFog = lower(v) == "fog";
                if (!out.clearFog) { vec3(k, v, out.clear); for (float& c : out.clear) c /= 255.0f; }
            }
            else problem("[scene] " + k + ": not understood");
        } else if (section == "environment") {
            if (!numbers(v, n)) { problem(k + ": numbers expected"); continue; }
            if (k == "fog" && n.size() == 6) out.fog.push_back({int(n[0]), {n[1] / 255.0f, n[2] / 255.0f, n[3] / 255.0f}, n[4], n[5]});
            else if (k == "light" && n.size() == 5) out.light.push_back({int(n[0]), {n[1], n[2], n[3]}, n[4]});
            else if (k == "light_dir" && n.size() == 3) out.lightDir.push_back({int(n[0]), n[1], n[2]});
            else if (k == "black" && n.size() == 2) out.black.push_back({int(n[0]), int(n[1])});
            else if (k == "actor_light" && n.size() == 5) out.actorLight.push_back({int(n[0]), {n[1], n[2], n[3]}, n[4]});
            else if (k == "actor_light_dir" && n.size() == 3) out.actorLightDir.push_back({int(n[0]), n[1], n[2]});
            else problem(k + ": fog = frame, r, g, b, near, far | light = frame, r, g, b, intensity | light_dir = frame, pitch, yaw | black = from, to");
        } else if (section == "piece" && !out.pieces.empty()) {
            Piece& p = out.pieces.back();
            if (k == "file") p.file = file(v);
            else if (k == "from") p.from = i;
            else if (k == "to") p.to = i;
            else if (k == "offset") vec3(k, v, p.offset);
            else if (k == "sky") p.follow = lower(v) == "follow", p.sky = !p.follow && onOff(v);
            else if (k == "rotation") vec3(k, v, p.rotation);
            else if (k == "scale") {
                if (numbers(v, n) && n.size() == 1) p.scale = {n[0], n[0], n[0]};
                else vec3(k, v, p.scale);
            } else problem("[piece] " + k + ": not understood");
        } else if (section == "camera" && !out.cameras.empty()) {
            CameraSeg& c = out.cameras.back();
            const auto ch = std::find(kChan, kChan + kChannels, k);
            if (k == "from") c.from = i;
            else if (k == "to") c.to = i;
            else if (k == "start") c.start = f;
            else if (ch != kChan + kChannels) {
                // one key a line: time, value [, out [, in]] (the slopes 0 when left out; in = out when only out is given)
                if (!numbers(v, n) || n.size() < 2 || n.size() > 4) { problem(k + " = time, value, out, in"); continue; }
                Key key{n[0], n[1], n.size() > 2 ? n[2] : 0.0f, n.size() > 3 ? n[3] : (n.size() > 2 ? n[2] : 0.0f)};
                c.curves[size_t(ch - kChan)].push_back(key);
            } else problem("[camera] " + k + ": not understood");
        } else if (section == "actor" && !out.actors.empty()) {
            Actor& a = out.actors.back();
            if (k == "name") a.name = v;
            else if (k == "rig") a.rig = file(v);
            else if (k == "clip") a.clip = v;
            else if (k == "clip_start") a.clipStart = f;
            else if (k == "clip_speed") a.clipSpeed = f;
            else if (k == "loop") a.loop = onOff(v);
            else if (k == "from") a.from = i;
            else if (k == "to") a.to = i;
            else if (k == "pos") vec3(k, v, a.pos);
            else if (k == "rotation") vec3(k, v, a.rotation);
            else if (k == "scale") a.scale = f;
            else if (k == "space") a.gameSpace = lower(v) == "game";
            else if (k == "attach") {
                const size_t c = v.find(',');
                const std::string f = c == std::string::npos ? std::string() : file(trim(v.substr(c + 1)));
                if (f.empty()) problem("attach = <bone>, <file>");
                else a.attach.push_back({lower(trim(v.substr(0, c))), f});
            }
            else if (k == "move") {
                if (!numbers(v, n) || n.size() != 4) { problem("move = frame, x, y, z"); continue; }
                a.moves.push_back({int(n[0]), {n[1], n[2], n[3]}});
            } else if (k == "standin") a.standIn = v;
            else if (k == "standin_motion") a.standInMotion = v;
            else if (k == "standin_speed") a.standInSpeed = f;
            else if (k == "standin_scale") a.standInScale = f;
            else if (k == "standin_offset") vec3(k, v, a.standInOffset);
            else if (k == "standin_rotation") vec3(k, v, a.standInRotation);
            else if (k == "standin_loop") a.standInLoop = onOff(v);
            else problem("[actor] " + k + ": not understood");
        } else if (section == "sound" && !out.sounds.empty()) {
            Sound& s = out.sounds.back();
            if (k == "file") s.file = file(v);
            else if (k == "at") s.at = i;
            else if (k == "volume") s.volume = f;
            else if (k == "music") s.music = onOff(v);
            else problem("[sound] " + k + ": not understood");
        } else if ((section == "picture" || section == "caption") && !out.pictures.empty()) {
            Picture& p = out.pictures.back();
            if (k == "file" && section == "picture") p.file = file(v);
            else if (k == "text" && section == "caption") p.text = v;
            else if (k == "from") p.from = i;
            else if (k == "to") p.to = i;
            else if (k == "fade") p.fade = std::max(0, i);
            else if (k == "rect") {
                if (!numbers(v, n) || n.size() != 4) { problem("rect = x, y, w, h"); continue; }
                p.rect = {n[0], n[1], n[2], n[3]};
            } else problem("[" + section + "] " + k + ": not understood");
        } else {
            problem(k + ": outside a section");
        }
    }
    // what cannot play is left out (said in problems)
    auto drop = [&](auto& v, auto bad, const char* what) {
        for (auto it = v.begin(); it != v.end();)
            if (bad(*it)) { out.problems.push_back("line " + std::to_string(it->line) + ": " + what + " left out"); it = v.erase(it); }
            else ++it;
    };
    drop(out.pieces, [](const Piece& p) { return p.file.empty(); }, "[piece] without a file");
    drop(out.cameras, [](const CameraSeg& c) { return c.to < c.from || c.curves[kPosX].empty() || c.curves[kPosY].empty() ||
                                                      c.curves[kPosZ].empty() || c.curves[kTgtX].empty() || c.curves[kTgtY].empty() ||
                                                      c.curves[kTgtZ].empty(); }, "[camera] without from <= to and the six pos / target curves");
    drop(out.actors, [](const Actor& a) { return a.rig.empty() && a.standIn.empty(); }, "[actor] without a rig or a standin");
    drop(out.sounds, [](const Sound& s) { return s.file.empty(); }, "[sound] without a file");
    drop(out.pictures, [](const Picture& p) { return p.file.empty() && p.text.empty(); }, "[picture] / [caption] without a file or text");
    for (CameraSeg& c : out.cameras)
        for (auto& cv : c.curves) std::stable_sort(cv.begin(), cv.end(), [](const Key& a, const Key& b) { return a.time < b.time; });
    for (Actor& a : out.actors) std::stable_sort(a.moves.begin(), a.moves.end(), [](const Actor::Move& x, const Actor::Move& y) { return x.frame < y.frame; });
    auto byFrame = [](const auto& x, const auto& y) { return x.frame < y.frame; };
    std::stable_sort(out.fog.begin(), out.fog.end(), byFrame);
    std::stable_sort(out.light.begin(), out.light.end(), byFrame);
    std::stable_sort(out.lightDir.begin(), out.lightDir.end(), byFrame);
    std::stable_sort(out.actorLight.begin(), out.actorLight.end(), byFrame);
    std::stable_sort(out.actorLightDir.begin(), out.actorLightDir.end(), byFrame);
    return !out.cameras.empty();
}

bool load(const std::string& modDir, Script& out)
{
    std::ifstream f(std::filesystem::path(modDir) / "scene.ini", std::ios::binary);
    if (!f) { out = Script{}; out.problems.push_back("no scene.ini"); return false; }
    std::stringstream ss;
    ss << f.rdbuf();
    return parse(ss.str(), modDir, out);
}

void lookAt(const V3& pos, const V3& target, float rollDeg, View& v)
{
    V3 f{target[0] - pos[0], target[1] - pos[1], target[2] - pos[2]};
    float l = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    if (l < 1e-6f) f = {0, 0, 1}, l = 1;
    for (float& c : f) c /= l;
    // right = up x fwd (left-handed: y x z = x); straight up / down: the world's x
    V3 r{f[2], 0, -f[0]};
    float rl = std::sqrt(r[0] * r[0] + r[2] * r[2]);
    if (rl < 1e-6f) r = {1, 0, 0}, rl = 1;
    for (float& c : r) c /= rl;
    V3 u{f[1] * r[2] - f[2] * r[1], f[2] * r[0] - f[0] * r[2], f[0] * r[1] - f[1] * r[0]};   // fwd x right
    const float a = rollDeg * kPi / 180.0f, ca = std::cos(a), sa = std::sin(a);
    V3 r2, u2;
    for (int c = 0; c < 3; ++c) r2[size_t(c)] = r[size_t(c)] * ca + u[size_t(c)] * sa, u2[size_t(c)] = u[size_t(c)] * ca - r[size_t(c)] * sa;
    v.pos = pos, v.fwd = f, v.right = r2, v.up = u2;
}

namespace {
// the last segment that covers the frame (a later one wins an overlap)
const CameraSeg* segmentAt(const Script& s, float frame)
{
    const CameraSeg* seg = nullptr;
    for (const CameraSeg& c : s.cameras)
        if (frame >= float(c.from) && frame <= float(c.to) + 0.999f) seg = &c;
    return seg;
}
} // namespace

View cameraAt(const Script& s, float frame)
{
    View v;
    v.fovDeg = s.fov;
    const CameraSeg* seg = segmentAt(s, frame);
    if (!seg) return v;
    const float t = seg->start + frame - float(seg->from);
    const auto& cv = seg->curves;
    const V3 p{evalCurve(cv[kPosX], t), evalCurve(cv[kPosY], t), evalCurve(cv[kPosZ], t)};
    const V3 g{evalCurve(cv[kTgtX], t), evalCurve(cv[kTgtY], t), evalCurve(cv[kTgtZ], t)};
    lookAt(p, g, evalCurve(cv[kRoll], t), v);
    v.fovDeg = evalCurve(cv[kFov], t, s.fov);
    v.valid = true;
    return v;
}

Environment environmentAt(const Script& s, int frame)
{
    Environment e;
    const FogKey* fk = nullptr;
    for (const FogKey& k : s.fog)
        if (k.frame <= frame) fk = &k;
    if (fk) e.fog = true, e.fogColor = fk->color, e.fogNear = fk->nearZ, e.fogFar = fk->farZ;
    auto light = [&](const std::vector<LightKey>& keys, V3& amb, V3& dif) {
        const LightKey* lk = nullptr;
        for (const LightKey& k : keys)
            if (k.frame <= frame) lk = &k;
        if (lk)
            for (int c = 0; c < 3; ++c) {
                const float v = lk->color[size_t(c)] * lk->intensity;
                amb[size_t(c)] = v * s.ambient, dif[size_t(c)] = v * s.diffuse;
            }
    };
    auto dir = [&](const std::vector<LightDirKey>& keys, V3& d) {
        const LightDirKey* dk = nullptr;
        for (const LightDirKey& k : keys)
            if (k.frame <= frame) dk = &k;
        if (dk) {   // pitch: down from level (degrees), yaw: round from +z toward +x
            const float p = dk->pitch * kPi / 180.0f, y = dk->yaw * kPi / 180.0f;
            d = {std::cos(p) * std::sin(y), -std::sin(p), std::cos(p) * std::cos(y)};
        }
    };
    light(s.light, e.ambient, e.diffuse);
    dir(s.lightDir, e.lightDir);
    e.actorAmbient = e.ambient, e.actorDiffuse = e.diffuse, e.actorLightDir = e.lightDir;
    light(s.actorLight, e.actorAmbient, e.actorDiffuse);
    dir(s.actorLightDir, e.actorLightDir);
    for (const Black& b : s.black)
        if (frame >= b.from && frame <= b.to) e.black = true;
    return e;
}

int shotAt(const Script& s, int frame)
{
    const CameraSeg* seg = segmentAt(s, float(frame));
    return seg ? int(seg - s.cameras.data()) : -1;
}

bool shownAt(const Script& s, int frame)
{
    if (shotAt(s, frame) < 0) return false;
    for (const Black& b : s.black)
        if (frame >= b.from && frame <= b.to) return false;
    return true;
}

void plainLook(Environment& e)
{
    e.fog = false;
    for (V3* c : {&e.ambient, &e.diffuse, &e.actorAmbient, &e.actorDiffuse}) {
        const float m = std::max({(*c)[0], (*c)[1], (*c)[2]});
        *c = {m, m, m};
    }
    // (a lamp set strong to push through the filter would burn out white coats: ambient + diffuse at most 1)
    for (auto [a, d] : {std::pair<V3*, V3*>{&e.ambient, &e.diffuse}, {&e.actorAmbient, &e.actorDiffuse}}) {
        const float am = std::min((*a)[0], 1.0f), di = std::min((*d)[0], 1.0f - am);
        *a = {am, am, am}, *d = {di, di, di};
    }
}

int length(const Script& s)
{
    if (s.length > 0) return s.length;
    int end = 0;
    for (const CameraSeg& c : s.cameras) end = std::max(end, c.to + 1);
    return end;
}

} // namespace hotd::scene
