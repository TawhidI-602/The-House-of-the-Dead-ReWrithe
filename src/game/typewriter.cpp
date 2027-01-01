// The Typing of the Dead 0's typewriter on the players' backs in the cut-scenes: see typewriter.h
#include "game/typewriter.h"

#include "game/lang.h"
#include "game/runtime.h"
#include "game/modchars.h"
#include "game/typewriter_look.h"
#include "game/zombieplay.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace hotd::game {

namespace {
constexpr uint32_t kPartRoles = 0x1184E0;   // 0xF8 per type, 8 per role (byte 3: the part's class; creature.cpp): 8 = the chest

// where the typewriter sits on the chest, in the chest part's own space (the joint at the origin; see typewriterFrame):
constexpr float kScale = 1.1f;                      // the model is 4.3 wide: about the width of the shoulders
constexpr float kAt[3] = {0.4f, 2.0f, 0.0f};         // its base on the back: up the spine from the chest joint (+x), out of the back (+y). user 2026-12-17: "the top is missing": at (1.6, 1.5) the case's head end sat inside the head / neck and its lower edge in the coat; 1.2 down the spine and 0.5 out shows the whole machine
constexpr int kLightParam = 12;                     // Model 2 lighting parameter index of its polygons: the stage table's entry 12 (diffuse 159, ambient 96: the dark faces stay readable; the harsh 13 left them black, the creatures' 11 is flat)
constexpr float kTilt = 18.0f;                    // degrees: its top leans toward the head, so the keyboard faces out and up

std::string findFile(const char* name)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    for (const std::string& d : lang::dataDirs()) {
        const fs::path p = fs::path(d) / "data" / "totd" / "typewriter" / name;
        if (fs::is_regular_file(p, ec))
            return p.string();
    }
    return {};
}

// the .mtl's colors: material name -> Kd
std::map<std::string, std::array<float, 3>> readMtl(const std::string& path)
{
    std::map<std::string, std::array<float, 3>> m;
    std::ifstream f(path);
    std::string line, cur;
    while (std::getline(f, line)) {
        std::istringstream s(line);
        std::string w;
        s >> w;
        if (w == "newmtl")
            s >> cur;
        else if (w == "Kd" && !cur.empty()) {
            std::array<float, 3> c{};
            s >> c[0] >> c[1] >> c[2];
            m[cur] = c;
        }
    }
    return m;
}

// a triangle list (positions + the face's color), the OBJ's v / f / usemtl lines
bool readObj(const std::string& path, std::vector<std::array<float, 3>>& pos, std::vector<std::array<float, 3>>& col)
{
    std::ifstream f(path);
    if (!f)
        return false;
    const auto mtl = readMtl(findFile("typewriter.mtl"));
    std::vector<std::array<float, 3>> v;
    std::array<float, 3> cur = {0.5f, 0.5f, 0.5f};
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream s(line);
        std::string w;
        s >> w;
        if (w == "v") {
            std::array<float, 3> p{};
            s >> p[0] >> p[1] >> p[2];
            v.push_back(p);
        } else if (w == "usemtl") {
            std::string n;
            s >> n;
            if (auto it = mtl.find(n); it != mtl.end())
                cur = it->second;
        } else if (w == "f") {
            std::vector<int> idx;
            std::string t;
            while (s >> t) {
                const int k = std::atoi(t.c_str());
                idx.push_back(k < 0 ? int(v.size()) + k : k - 1);
            }
            for (size_t i = 2; i < idx.size(); ++i)
                for (int k : {0, int(i - 1), int(i)}) {
                    if (idx[size_t(k)] < 0 || idx[size_t(k)] >= int(v.size()))
                        return false;
                    pos.push_back(v[size_t(idx[size_t(k)])]);
                    col.push_back(cur);
                }
        }
    }
    return !pos.empty();
}

// the copro layout (DrawModel::m: the axes' images, then the translation): a after b
void mul(const float* a, const float* b, float* o)
{
    float t[12];
    for (int j = 0; j < 4; ++j) {
        const float* v = b + 3 * j;
        for (int i = 0; i < 3; ++i)
            t[3 * j + i] = a[i] * v[0] + a[3 + i] * v[1] + a[6 + i] * v[2] + (j == 3 ? a[9 + i] : 0.0f);
    }
    std::memcpy(o, t, sizeof t);
}
} // namespace

TypewriterSettings& typewriterSettings()
{
    static TypewriterSettings s;
    return s;
}

void typewriterAddModel(StageData& stage)
{
    const auto t0 = std::chrono::steady_clock::now();
    if (stage.models.count(kTypewriterModel))
        return;
    std::vector<std::array<float, 3>> pos, col;
    const std::string path = findFile("typewriter.obj");
    if (path.empty() || !readObj(path, pos, col))
        return;
    const bool pcSrc = stage.source == Source::PC;
    std::vector<TwTri> tris;
    for (size_t i = 0; i + 2 < pos.size(); i += 3) {
        TwTri t{};
        for (int k = 0; k < 3; ++k)
            for (int d = 0; d < 3; ++d)
                t.p[k][d] = pos[i + size_t(k)][size_t(d)];
        const float e1[3] = {t.p[1][0] - t.p[0][0], t.p[1][1] - t.p[0][1], t.p[1][2] - t.p[0][2]};
        const float e2[3] = {t.p[2][0] - t.p[0][0], t.p[2][1] - t.p[0][1], t.p[2][2] - t.p[0][2]};
        const float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
        const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        for (int d = 0; d < 3; ++d)
            t.n[d] = len > 0 ? n[d] / len : 0.0f;
        t.lum = col[i][0];
        tris.push_back(t);
    }
    const auto t1 = std::chrono::steady_clock::now();   // (the model read: what the flat look cost alone)
    // the look (user 2026-12-17: "black or dark grey like a normal typewriter ... slightly shine"; a 1940s-50s black portable's
    // satin enamel): dark / darker patches by the geometry's cavities and low-frequency noise (4 hard tone steps), plus a baked,
    // view-independent satin highlight band on the up-facing / rounded planes (2 bands), keys with dark rims and ivory tops,
    // the grey-material faces (basket, rail, knobs, straps) a lighter steel grey
    const std::vector<int> tone = typewriterMottle(tris), band = typewriterSheen(tris);
    // arcade: the game's own neutral grey polygon palette entries nearest to these levels (0..31), found at load
    int ironPal[4] = {}, steelPal[4] = {}, hiBlack[2] = {}, hiSteel[2] = {}, keyIvory = 0;
    uint8_t luma = 0;   // the luma curve of the game's dark iron texture (curve 0 gave the dark steps red specks)
    if (!pcSrc) {
        static const int ironLv[4] = {16, 11, 4, 2}, steelLv[4] = {12, 8, 6, 4}, hiLv[4] = {12, 13, 11, 12};   // user 2026-12-17 "very dark grey or black": the 2026-12-17 pass-3 levels (23 15 6 3 / 17 12 9 6 / 17 19 15 17) x 0.7, which puts the case's mean luminance at 20-35 of 255 (it was 41-53)
        for (int i = 0; i < 4; ++i) {
            ironPal[i] = typewriterGreyEntry(stage, 0, ironLv[i], 1);
            steelPal[i] = typewriterGreyEntry(stage, 0, steelLv[i], 1);
        }
        hiBlack[0] = typewriterGreyEntry(stage, 0, hiLv[0], 1), hiBlack[1] = typewriterGreyEntry(stage, 0, hiLv[1], 1);
        hiSteel[0] = typewriterGreyEntry(stage, 0, hiLv[2], 1), hiSteel[1] = typewriterGreyEntry(stage, 0, hiLv[3], 1);
        keyIvory = typewriterGreyEntry(stage, 0, 25, 7, true);   // warm but pale: PC's keys are about (182, 170, 140)
        luma = typewriterIronLuma(stage);
    }
    Mesh mesh;
    mesh.textureSet = pcSrc ? 0 : -1;
    mesh.variant = -1;
    for (size_t ti = 0; ti < tris.size(); ++ti) {
        TwTri tr = tris[ti];
        // the round keys' rims (the ivory faces standing on edge) are dark like the case, only their tops stay ivory
        if (tr.lum >= 0.3f && std::fabs(tr.n[1]) < 0.6f)
            tr.lum = 0.2f;
        const bool ivory = tr.lum >= 0.3f, steel = tr.lum >= 0.23f && tr.lum < 0.3f;   // (steel: basket, rail, knobs, straps)
        const int hi = band[ti], step = tone[ti];
        const float* n = tr.n;
        Vertex proto{};
        for (int d = 0; d < 3; ++d)
            proto.normal[d] = n[d];
        proto.rect[2] = proto.rect[3] = 1;
        // arcade: the game's own Model 2 lighting (|n . light| * diffuse + ambient of the stage's scene light, by the polygon's
        // parameter index); the normals are the faces' own
        proto.flags = uint16_t(kDoubleSided | (pcSrc ? 0 : (kLightParam << kLightParamShift)));
        proto.palette = 0xFFFF;
        if (pcSrc) {
            // THOTD.EXE draws untextured polygons with no lighting at all (its models are flat colors), so the PC's shading is
            // baked here: a fixed light from the world's up (the carrier stands: up = the model's front, -z, a little from the
            // side) on the face's normal, in 4 hard steps like the arcade's flat-shaded polygons (0.25 .. 1.15 of the color)
            const bool black = tr.lum < 0.23f;
            const float pc[3] = {ivory ? 215.0f : steel ? 98.0f : 56.0f, ivory ? 200.0f : steel ? 100.0f : 56.0f, ivory ? 165.0f : steel ? 108.0f : black ? 60.0f : 90.0f};
            const float nl = n[0] * -0.25f + n[1] * 0.25f + n[2] * -0.93f;
            const float lit = std::clamp(nl * 0.5f + 0.5f, 0.0f, 1.0f);
            const float shade = 0.25f + 0.90f * std::min(std::floor(lit * 4.0f) / 3.0f, 1.0f);
            static const float tones[4] = {1.0f, 0.80f, 0.62f, 0.46f};   // base, dark, darker, darkest
            constexpr float kDark = 0.65f;   // user 2026-12-17 "very dark grey or black": the case colors and the bands x 0.65 (case mean luminance 41 -> 26 of 255); the ivory keys unchanged
            const float add = (ivory ? 0.0f : hi == 2 ? 44.0f : hi == 1 ? 22.0f : 0.0f) * kDark;   // the satin bands, added after the shade
            Vertex v = proto;
            for (int d = 0; d < 3; ++d)
                v.color[d] = uint8_t(std::clamp(pc[d] * (ivory ? 1.0f : kDark) * tones[step] * shade + add, 0.0f, 255.0f));
            v.color[3] = 255;
            for (int k = 0; k < 3; ++k) {
                for (int d = 0; d < 3; ++d)
                    v.pos[d] = tr.p[k][d];
                mesh.vertices.push_back(v);
            }
            continue;
        }
        // arcade: untextured polygons in the game's own grey palette entries (the color table's rows are not monotonic)
        Vertex v = proto;
        v.palette = uint16_t(ivory ? keyIvory : steel ? (hi ? hiSteel[hi - 1] : steelPal[step]) : (hi ? hiBlack[hi - 1] : ironPal[step]));
        v.color[3] = luma;
        for (int k = 0; k < 3; ++k) {
            for (int d = 0; d < 3; ++d)
                v.pos[d] = tr.p[k][d];
            mesh.vertices.push_back(v);
        }
    }
    Model m;
    m.key = kTypewriterModel;
    m.name = "totd_typewriter";
    m.meshes.push_back(std::move(mesh));
    m.computeBounds();
    stage.models[kTypewriterModel] = std::move(m);
    if (std::getenv("HOTD_TRACE_TYPEWRITER")) {
        const auto t2 = std::chrono::steady_clock::now();
        std::fprintf(stderr, "typewriter: %s mesh built in %.2f ms (model read %.2f ms, look %.2f ms)\n", pcSrc ? "PC" : "arcade", std::chrono::duration<double, std::milli>(t2 - t0).count(), std::chrono::duration<double, std::milli>(t1 - t0).count(), std::chrono::duration<double, std::milli>(t2 - t1).count());
    }
}

void typewriterFrame(Runtime& rt)
{
    const TypewriterSettings& s = typewriterSettings();
    if (!s.on || !s.cutscenes || rt.drawList.empty() || rt.mem.at<int16_t>(A::G::game_mode) != 4)
        return;
    // a cut-scene: the bars are in, or a player scene routine runs
    if (rt.letterbox <= 0 && rt.player_scene_now() < 0)
        return;
    auto& mem = rt.mem;
    static const bool trace = std::getenv("HOTD_TRACE_TYPEWRITER") != nullptr;
    uint32_t body[2] = {mem.at<port::a::Player>(A::G::players, 0).body.a, mem.at<port::a::Player>(A::G::players, 1).body.a};
    static const std::array<float, 4> tune = [] {   // testing: HOTD_TYPEWRITER_TUNE="scale,x,y,z" (the chest's space)
        std::array<float, 4> t = {kScale, kAt[0], kAt[1], kAt[2]};
        if (const char* e = std::getenv("HOTD_TYPEWRITER_TUNE"))
            std::sscanf(e, "%f,%f,%f,%f", &t[0], &t[1], &t[2], &t[3]);
        return t;
    }();
    // the chest's own space (measured from the other parts and the body's axes): +x up the spine (the head is at +x),
    // +y out of the chest (the front is -y), z across (the shoulders at z = +-2.3). The typewriter's own space (the OBJ:
    // y up, its keys at the front, -z): its top (+y) out of the back (+y of the chest), its front down (-x), its width
    // across: the pack strapped on, its keys facing the legs
    const float sc = tune[0];
    // the keys face up the spine and out (its front -z at +x, tilted by kTilt): from behind the keyboard, the roller and the
    // type-bar basket read as on a typewriter carried open on the back
    static const float tilt = [] { const char* e = std::getenv("HOTD_TYPEWRITER_TILT"); return (e ? float(std::atof(e)) : kTilt) * 3.14159265f / 180.0f; }();
    // (zombieplay: each body its own place on the back, game/zombieplay.h typewriterPlace; Rogan's and G's are the defaults above.
    // HOTD_TYPEWRITER_TUNE / _TILT, testing, override every body's)
    const bool tuned = std::getenv("HOTD_TYPEWRITER_TUNE") != nullptr || std::getenv("HOTD_TYPEWRITER_TILT") != nullptr;
    auto placeFor = [&](int bodyType, float L[12]) {
        float sc2 = sc, at[3] = {tune[1], tune[2], tune[3]}, tl = tilt;
        if (!tuned) {
            const zp::TypewriterPlace p = zp::typewriterPlace(bodyType);
            sc2 = p.scale, at[0] = p.at[0], at[1] = p.at[1], at[2] = p.at[2], tl = p.tiltDeg * 3.14159265f / 180.0f;
        }
        const float sn = std::sin(tl), cs = std::cos(tl);
        const float v[12] = {0, 0, sc2,   sc2 * sn, sc2 * cs, 0,   -sc2 * cs, sc2 * sn, 0,   at[0], at[1], at[2]};
        std::memcpy(L, v, sizeof v);
    };
    const size_t n = rt.drawList.size();
    int added = 0, shadows = 0;
    for (size_t i = 0; i < n; ++i) {
        const DrawModel d = rt.drawList[i];
        // (a carrier's own shadow pass, if it ever has one, is copied the same way; the players have none in the cut-scenes, so the typewriter casts none: user 2026-12-17)
        if (d.background || d.body == 0 || d.part == 0 || (d.body != body[0] && d.body != body[1]))
            continue;
        if (!mem.mapped(d.body + 0xD0) || !mem.mapped(d.part + 0x3C))
            continue;
        const int type = mem.at<int16_t>(d.body + 0xCC);
        const uint32_t joint = mem.u32(d.part + 0x38);
        if (type < 0 || type >= 94 || joint >= 31 || mem.at<int8_t>(kPartRoles + uint32_t(type) * 0xF8 + joint * 8 + 3) != 8)
            continue;
        // charmaker: a body drawn as an actor (an Extra Character, a Character Maker character: actorSwap) has the actor's
        // chest model; only the coat (models 0xB5 .. 0x14A, a second draw) is skipped there
        const int as = rt.actorSwap[d.body == body[0] ? 0 : 1];   // (zombieplay: the actor's type: its own place on the back)
        const bool dressed = as >= 0;
        if (!d.shadow && d.model != mem.u32(d.part) && (!dressed || (d.model >= 0xB5 && d.model < 0x119 + 0x32)))   // the chest's own model (not Rogan's coat, a second draw); its shadow pass has the shadow model
            continue;
        float L[12];
        placeFor(as >= 0 ? as : type, L);
        // rigchars (game/modchars.h): a rig mod character's own place on its back ([character] typewriter =)
        if (const int rs = rt.rigSeat[d.body == body[0] ? 0 : 1]; rs >= 0 && size_t(rs) < modchars::list().size() && !tuned) {
            const float* w = modchars::list()[size_t(rs)].c.tw;
            const float tl = w[4] * 3.14159265f / 180.0f, sn = std::sin(tl), cs = std::cos(tl);
            const float v[12] = {0, 0, w[0], w[0] * sn, w[0] * cs, 0, -w[0] * cs, w[0] * sn, 0, w[1], w[2], w[3]};
            std::memcpy(L, v, sizeof v);
        }
        DrawModel t = d;
        t.model = kTypewriterModel;
        mul(d.m, L, t.m);
        t.fade = 0xFF;
        t.flat = 0xFFFF;
        rt.drawList.push_back(t);
        ++added;
        if (d.shadow)
            ++shadows;
    }
    if (trace && rt.log && rt.frameCount % 20 == 0) {
        char buf[120];
        std::snprintf(buf, sizeof buf, "typewriter: frame %llu: %d on backs (%d shadows)", (unsigned long long)rt.frameCount, added, shadows);
        rt.log(buf);
    }
}

} // namespace hotd::game
