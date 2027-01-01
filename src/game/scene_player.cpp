// Scripted scenes: the player (game/scene_player.h, docs/modding/scenes.md)
#include "game/scene_player.h"

#include "assets/clip_pose.h"
#include "assets/mods.h"
#include "assets/rig.h"
#include "game/audio.h"
#include "game/lang.h"
#include "game/subtitles.h"
#include "render/ttf.h"
#include "util/png_read.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>

namespace hotd::game {

namespace {

constexpr uint32_t kPieceKey = 0xF5000000u;    // the scene's scenery pieces (its own stage: no clash with a game model)
constexpr uint32_t kStillActorKey = 0xF5100000u;   // an actor whose file has no skin (drawn rigid)
constexpr float kPi = 3.14159265358979f;

using clip::M4;   // column-major (galanim: the clip sampling is assets/clip_pose, shared with the rigs and the Gallery)

const char* const kQuadVs = R"(#version 330 core
uniform vec4 uRect;   // x, y, w, h in normalized device coordinates (y up)
out vec2 vUV;
void main() {
    vec2 c = vec2(gl_VertexID & 1, gl_VertexID >> 1);
    vUV = vec2(c.x, 1.0 - c.y);
    gl_Position = vec4(uRect.xy + c * uRect.zw, 0.0, 1.0);
}
)";
const char* const kQuadFs = R"(#version 330 core
in vec2 vUV;
out vec4 oColor;
uniform sampler2D uTex;
uniform float uAlpha;
void main() { vec4 c = texture(uTex, vUV); oColor = vec4(c.rgb, c.a * uAlpha); }
)";

unsigned buildQuadProgram(std::string& err)
{
    auto sh = [&](gl::GLenum type, const char* src) -> gl::GLuint {
        gl::GLuint s = gl::CreateShader(type);
        gl::ShaderSource(s, 1, &src, nullptr);
        gl::CompileShader(s);
        gl::GLint ok = 0;
        gl::GetShaderiv(s, gl::COMPILE_STATUS, &ok);
        if (!ok) { err = "scene picture shader"; gl::DeleteShader(s); return 0; }
        return s;
    };
    const gl::GLuint vs = sh(gl::VERTEX_SHADER, kQuadVs), fs = vs ? sh(gl::FRAGMENT_SHADER, kQuadFs) : 0;
    if (!vs || !fs) return 0;
    const gl::GLuint p = gl::CreateProgram();
    gl::AttachShader(p, vs);
    gl::AttachShader(p, fs);
    gl::LinkProgram(p);
    gl::DeleteShader(vs);
    gl::DeleteShader(fs);
    gl::GLint ok = 0;
    gl::GetProgramiv(p, gl::LINK_STATUS, &ok);
    if (!ok) { err = "scene picture shader link failed"; gl::DeleteProgram(p); return 0; }
    return p;
}

} // namespace

void sceneActorPlace(const scene::Actor& a, float f, float r[9], float p[3])
{
    importRotation(a.rotation.data(), r);
    for (int k = 0; k < 9; ++k) r[k] *= a.scale;
    for (int k = 0; k < 3; ++k) p[k] = a.pos[size_t(k)];
    if (a.moves.empty()) return;
    const auto& m = a.moves;
    if (f <= float(m.front().frame)) { std::copy(m.front().pos.begin(), m.front().pos.end(), p); return; }
    if (f >= float(m.back().frame)) { std::copy(m.back().pos.begin(), m.back().pos.end(), p); return; }
    for (size_t i = 0; i + 1 < m.size(); ++i)
        if (f >= float(m[i].frame) && f <= float(m[i + 1].frame)) {
            const float span = float(m[i + 1].frame - m[i].frame);
            const float s = span > 0 ? (f - float(m[i].frame)) / span : 1;
            for (int k = 0; k < 3; ++k) p[k] = m[i].pos[size_t(k)] + (m[i + 1].pos[size_t(k)] - m[i].pos[size_t(k)]) * s;
            return;
        }
}

bool ScenePlayer::open(const std::string& modDir, const Options& o, std::string& err)
{
    close();
    opt_ = o;
    if (!scene::load(modDir, script_)) {
        err = script_.problems.empty() ? "no camera" : script_.problems.back();
        return false;
    }
    notes_ = script_.problems;
    if (!renderer_.init(err)) return false;
    length_ = scene::length(script_);
    std::stable_sort(script_.sounds.begin(), script_.sounds.end(), [](const scene::Sound& a, const scene::Sound& b) { return a.at < b.at; });

    // the scene's own stage: a PC-shaded set (the models' pictures come from their files), the pieces and the actors
    stage_ = StageData{};
    stage_.source = Source::PC;
    stage_.textureSets.resize(1);
    TextureSet& ts = stage_.textureSets[0];
    ts.shading = Shading::DirectRgba, ts.label = "scene", ts.width = ts.height = 1;
    ts.layers.push_back({255, 255, 255, 255});
    ts.pageIds.push_back(0);
    ModPack pack;
    pack.id = "scene:" + script_.name, pack.dir = modDir, pack.type = "textures", pack.targets = 3;
    pieceKey_.assign(script_.pieces.size(), 0);
    for (size_t i = 0; i < script_.pieces.size(); ++i) {
        const scene::Piece& p = script_.pieces[i];
        size_t same = i;
        for (size_t j = 0; j < i && same == i; ++j) {
            const scene::Piece& q = script_.pieces[j];
            if (q.file == p.file && q.scale == p.scale && q.rotation == p.rotation && q.offset == p.offset) same = j;
        }
        pieceKey_[i] = kPieceKey + uint32_t(same);
        if (same != i) continue;
        ModPack::ModelRepl m;
        m.id = kPieceKey + uint32_t(i), m.file = p.file;
        std::copy(p.scale.begin(), p.scale.end(), m.scale);
        std::copy(p.rotation.begin(), p.rotation.end(), m.rotation);
        std::copy(p.offset.begin(), p.offset.end(), m.offset);
        pack.modelRepls.push_back(m);
        stage_.models[m.id].key = m.id;
    }
    std::vector<scene::Actor> standInActors = script_.actors;   // (the ones drawn as stand-ins keep theirs)
    bool anyStandIn = false;
    for (size_t i = 0; i < script_.actors.size() && i < size_t(kMaxRigs); ++i) {
        const scene::Actor& a = script_.actors[i];
        const bool useStandIn = !a.standIn.empty() && (a.rig.empty() || opt_.standIns);
        if (useStandIn) { anyStandIn = true; continue; }
        standInActors[i].standIn.clear();
        if (a.rig.empty()) continue;
        RigActor r;
        r.actor = int(i);
        std::string e;
        if (!rig::readRigFile(a.rig, a.attach, r.model, e)) { notes_.push_back("actor " + a.name + ": " + e); continue; }
        ModPack::ModelRepl m;
        m.file = a.rig;
        m.attach = a.attach;
        if (r.model.skin && !r.model.skin->joints.empty() && r.model.skin->corners.size() == r.model.tris.size() * 3) {
            // a rig: its corners re-sent posed every frame (the glTF -> game conversion mirrors x: scale -1, as a rig mod's)
            m.id = rigKey(int(i), 0), m.scale[0] = a.gameSpace ? 1.0f : -1.0f;
            const ImportSkin& sk = *r.model.skin;
            if (!a.clip.empty()) {
                for (size_t c = 0; c < sk.clips.size(); ++c)
                    if (sk.clips[c].name == a.clip) r.clip = int(c);
                if (r.clip < 0 && a.clip[0] == '#') r.clip = std::atoi(a.clip.c_str() + 1);
                if (r.clip < 0 || r.clip >= int(sk.clips.size())) {
                    notes_.push_back("actor " + a.name + ": clip " + a.clip + " not in " + a.rig + " (its bind pose)");
                    r.clip = -1;
                }
            } else if (!sk.clips.empty()) {
                r.clip = 0;
            }
            // the joints parents first
            std::vector<char> done(sk.joints.size(), 0);
            std::function<void(int)> visit = [&](int j) {
                if (done[size_t(j)]) return;
                done[size_t(j)] = 1;
                if (sk.joints[size_t(j)].parent >= 0) visit(sk.joints[size_t(j)].parent);
                r.order.push_back(j);
            };
            for (size_t j = 0; j < sk.joints.size(); ++j) visit(int(j));
        } else {
            m.id = kStillActorKey + uint32_t(i), m.scale[0] = a.gameSpace ? 1.0f : -1.0f;   // (no skin: drawn rigid at the actor's place)
            r.model.skin.reset();
        }
        r.key = m.id;
        pack.modelRepls.push_back(m);
        stage_.models[m.id].key = m.id;
        rigs_.push_back(std::move(r));
    }
    {
        TexturePacks tp;
        tp.setActive({pack});
        const StageReplacements repl = tp.build(stage_);
        renderer_.upload(stage_, repl);
    }
    if (anyStandIn) {
        std::string e;
        standInsOpen_ = standIns_.open(opt_.paths, standInActors, renderer_, notes_, e);
        if (!standInsOpen_) notes_.push_back("stand-ins: " + e);
    }
    // pictures
    std::string e;
    quadProgram_ = buildQuadProgram(e);
    if (quadProgram_) {
        uQuadRect_ = gl::GetUniformLocation(quadProgram_, "uRect");
        uQuadAlpha_ = gl::GetUniformLocation(quadProgram_, "uAlpha");
        gl::UseProgram(quadProgram_);
        gl::Uniform1i(gl::GetUniformLocation(quadProgram_, "uTex"), 0);
        gl::GenVertexArrays(1, &quadVao_);
    } else {
        notes_.push_back(e);
    }
    pics_.assign(script_.pictures.size(), Pic{});
    for (size_t i = 0; i < script_.pictures.size(); ++i) {
        const scene::Picture& p = script_.pictures[i];
        if (p.file.empty()) continue;
        std::vector<uint8_t> rgba;
        if (!readPngRgba(p.file, pics_[i].w, pics_[i].h, rgba, e)) { notes_.push_back("picture " + p.file + ": " + e); continue; }
        gl::GenTextures(1, &pics_[i].tex);
        gl::BindTexture(gl::TEXTURE_2D, pics_[i].tex);
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MIN_FILTER, gl::LINEAR);
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MAG_FILTER, gl::LINEAR);
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_S, gl::CLAMP_TO_EDGE);
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_T, gl::CLAMP_TO_EDGE);
        gl::TexImage2D(gl::TEXTURE_2D, 0, gl::RGBA8, pics_[i].w, pics_[i].h, 0, gl::RGBA, gl::UNSIGNED_BYTE, rgba.data());
    }
    gl::BindTexture(gl::TEXTURE_2D, 0);
    if (!caption_.init(e)) notes_.push_back(e);
    if (!script_.captionFont.empty()) {   // caption_font: the captions in that font
        capFont_ = std::make_unique<render::TtfFont>();
        std::string fe;
        if (!capFont_->load(script_.captionFont, fe)) { notes_.push_back("caption_font " + script_.captionFont + ": " + fe); capFont_.reset(); }
    }
    caption_.setStyle(0, 235, 235, 220);
    for (const std::string& n : notes_) SDL_Log("scene %s: %s", script_.name.c_str(), n.c_str());
    open_ = true;
    restart();
    return true;
}

void ScenePlayer::close()
{
    if (!open_) return;
    if (standInsOpen_) standIns_.close(renderer_);
    standInsOpen_ = false;
    renderer_.release(stage_);
    for (Pic& p : pics_)
        if (p.tex) gl::DeleteTextures(1, &p.tex);
    pics_.clear();
    if (quadVao_) gl::DeleteVertexArrays(1, &quadVao_);
    if (quadProgram_) gl::DeleteProgram(quadProgram_);
    quadVao_ = quadProgram_ = 0;
    caption_.shutdown();
    renderer_.shutdown();
    rigs_.clear();
    open_ = false;
}

void ScenePlayer::step()
{
    if (!open_) return;
    while (next_ < script_.sounds.size() && script_.sounds[next_].at <= frame_) {
        const scene::Sound& s = script_.sounds[next_++];
        if (!audio_) continue;
        const bool ok = s.music ? audio_->playMusicFile(s.file, false) : audio_->playSoundFile(s.file, s.volume);
        if (!ok) SDL_Log("scene %s: %s cannot be played", script_.name.c_str(), s.file.c_str());
    }
    ++frame_;
}

void ScenePlayer::pose(RigActor& r, float frame)
{
    const scene::Actor& a = script_.actors[size_t(r.actor)];
    float R[9], P[3];
    sceneActorPlace(a, frame, R, P);
    const ImportModel& im = r.model;
    const size_t nc = im.tris.size() * 3;
    r.pos.resize(nc * 3);
    // the joints' skinning matrices for this frame (the clip's time in seconds)
    std::vector<M4> S;
    if (im.skin) {
        const ImportSkin& sk = *im.skin;
        const ImportSkin::Clip* cl = r.clip >= 0 ? &sk.clips[size_t(r.clip)] : nullptr;
        const float t = cl ? clip::wrapTime(a.clipStart + (frame - float(a.from)) / script_.rate * a.clipSpeed, cl->length, a.loop) : 0.0f;
        static FILE* dump = [] { const char* e = std::getenv("HOTD_SCENE_JOINTS"); return e && *e ? std::fopen(e, "w") : nullptr; }();
        std::vector<M4> Wt;
        clip::skinMatrices(sk, cl, t, r.order, S, dump ? &Wt : nullptr);
        const size_t n = sk.joints.size();
        // rigeng2 (testing, the recap's checks): HOTD_SCENE_JOINTS=<file.tsv>: every posed joint's world matrix in the game's
        // space (the file's x mirrored unless space = game, then the actor's turn and place) a frame, appended
        if (dump) {
            const float x0 = a.gameSpace ? 1.0f : -1.0f;
            for (size_t j = 0; j < n; ++j) {
                const M4& w = Wt[j];
                std::fprintf(dump, "%.2f\t%d\t%s\t%zu\t%s", frame, r.actor, a.name.c_str(), j, sk.joints[j].name.c_str());
                for (int i = 0; i < 3; ++i)
                    for (int c = 0; c < 3; ++c)
                        std::fprintf(dump, "\t%.6f", R[i * 3] * x0 * w[size_t(c * 4)] + R[i * 3 + 1] * w[size_t(c * 4 + 1)] + R[i * 3 + 2] * w[size_t(c * 4 + 2)]);
                for (int i = 0; i < 3; ++i)
                    std::fprintf(dump, "\t%.5f", R[i * 3] * x0 * w[12] + R[i * 3 + 1] * w[13] + R[i * 3 + 2] * w[14] + P[i]);
                std::fprintf(dump, "\n");
            }
            std::fflush(dump);
        }
    }
    // smooth: the corners' rest normals (the file's, else made from the bind pose: rig::smoothNormals), once
    if (r.restN.size() != nc) {
        std::vector<rig::V3> bp(nc);
        for (size_t c = 0; c < nc; ++c) bp[c] = {im.tris[c / 3].p[c % 3][0], im.tris[c / 3].p[c % 3][1], im.tris[c / 3].p[c % 3][2]};
        const std::vector<rig::V3> made = rig::smoothNormals(bp);
        r.restN.resize(nc);
        for (size_t c = 0; c < nc; ++c) {
            const ImportModel::Tri& t = im.tris[c / 3];
            const float* q = t.n[c % 3];
            r.restN[c] = t.hasN && q[0] * q[0] + q[1] * q[1] + q[2] * q[2] > 1e-12f ? rig::V3{q[0], q[1], q[2]} : made[c];
        }
    }
    r.nrm.resize(nc * 3);
    // each joint's normal matrix: the cofactors of its 3 x 3 part (row-major; the inverse transpose times det), sign kept
    std::vector<std::array<float, 9>> N(S.size());
    for (size_t j = 0; j < S.size(); ++j) {
        const M4& m = S[j];
        const float a[9] = {m[0], m[4], m[8], m[1], m[5], m[9], m[2], m[6], m[10]};   // (row-major A[i][k] = m[k * 4 + i])
        std::array<float, 9>& c = N[j];
        c = {a[4] * a[8] - a[5] * a[7], a[5] * a[6] - a[3] * a[8], a[3] * a[7] - a[4] * a[6],
             a[2] * a[7] - a[1] * a[8], a[0] * a[8] - a[2] * a[6], a[1] * a[6] - a[0] * a[7],
             a[1] * a[5] - a[2] * a[4], a[2] * a[3] - a[0] * a[5], a[0] * a[4] - a[1] * a[3]};
        const float d = a[0] * c[0] + a[1] * c[1] + a[2] * c[2];
        const float k = std::fabs(d) > 1e-20f ? (d < 0 ? -1.0f : 1.0f) / std::cbrt(d * d) : 0.0f;
        for (float& v : c) v *= k;
    }
    for (size_t c = 0; c < nc; ++c) {
        const float* b = im.tris[c / 3].p[c % 3];
        float q[3] = {b[0], b[1], b[2]};
        if (!S.empty()) {
            const ImportSkin::Corner& w = im.skin->corners[c];
            float o[3] = {0, 0, 0};
            float sum = 0;
            for (int k = 0; k < 4; ++k) {
                if (w.w[k] <= 0 || w.j[k] >= S.size()) continue;
                const M4& m = S[w.j[k]];
                for (int i = 0; i < 3; ++i) o[i] += w.w[k] * (m[size_t(i)] * b[0] + m[size_t(4 + i)] * b[1] + m[size_t(8 + i)] * b[2] + m[size_t(12 + i)]);
                sum += w.w[k];
            }
            if (sum > 0) q[0] = o[0] / sum, q[1] = o[1] / sum, q[2] = o[2] / sum;
        }
        // glTF (right-handed) -> the game's left-handed space: x mirrored, and the uploaded triangles have corners 1 and 2
        // swapped (the mirror): the same here. space = game: as they are
        if (!a.gameSpace) q[0] = -q[0];
        const size_t slot = a.gameSpace || c % 3 == 0 ? c : (c % 3 == 1 ? c + 1 : c - 1);
        for (int i = 0; i < 3; ++i) r.pos[slot * 3 + size_t(i)] = R[i * 3] * q[0] + R[i * 3 + 1] * q[1] + R[i * 3 + 2] * q[2] + P[i];
        // smooth: the normal by the same weights, mirrored and turned the same way, unit length
        const rig::V3& bn = r.restN[c];
        float nv[3] = {bn[0], bn[1], bn[2]};
        if (!N.empty()) {
            const ImportSkin::Corner& w = im.skin->corners[c];
            float o[3] = {0, 0, 0};
            for (int k = 0; k < 4; ++k) {
                if (w.w[k] <= 0 || w.j[k] >= N.size()) continue;
                const std::array<float, 9>& m = N[w.j[k]];
                for (int i = 0; i < 3; ++i) o[i] += w.w[k] * (m[size_t(i * 3)] * bn[0] + m[size_t(i * 3 + 1)] * bn[1] + m[size_t(i * 3 + 2)] * bn[2]);
            }
            if (o[0] * o[0] + o[1] * o[1] + o[2] * o[2] > 1e-12f) nv[0] = o[0], nv[1] = o[1], nv[2] = o[2];
        }
        if (!a.gameSpace) nv[0] = -nv[0];
        float tn[3], tl = 0;
        for (int i = 0; i < 3; ++i) tn[i] = R[i * 3] * nv[0] + R[i * 3 + 1] * nv[1] + R[i * 3 + 2] * nv[2], tl += tn[i] * tn[i];
        tl = std::sqrt(tl);
        for (int i = 0; i < 3; ++i) r.nrm[slot * 3 + size_t(i)] = tl > 0 ? tn[i] / tl : 0.0f;
    }
}

void ScenePlayer::draw(int w, int h)
{
    if (!open_ || w <= 0 || h <= 0) return;
    scene::Environment env = scene::environmentAt(script_, frame_);
    if (opt_.background && !script_.menuFilter) scene::plainLook(env);
    const scene::View view = scene::cameraAt(script_, float(frame_));
    if (env.black || !view.valid) {
        gl::Viewport(0, 0, w, h);
        gl::ClearColor(0, 0, 0, 1);
        gl::Clear(gl::COLOR_BUFFER_BIT | gl::DEPTH_BUFFER_BIT);
        drawPictures(w, h);
        return;
    }
    const float f = float(frame_);
    std::vector<DrawItem> items;
    places_.assign(script_.pieces.size() + rigs_.size(), Placement{});
    size_t pi = 0;
    for (size_t i = 0; i < script_.pieces.size(); ++i) {
        const scene::Piece& p = script_.pieces[i];
        if (frame_ < p.from || (p.to >= 0 && frame_ > p.to)) continue;
        auto m = stage_.models.find(pieceKey_[i]);
        if (m == stage_.models.end()) continue;
        Placement& pl = places_[pi++];
        pl.id = pl.modelKey = m->first;
        if (p.sky || p.follow) std::copy(view.pos.begin(), view.pos.end(), pl.pos);   // (a backdrop: round the eye)
        DrawItem d;
        d.stage = &stage_, d.model = &m->second, d.placement = &pl;
        d.background = p.sky;
        if (p.follow) d.sceneLight = 2;   // (a dome round the eye: lit, not fogged)
        items.push_back(d);
    }
    for (RigActor& r : rigs_) {
        const scene::Actor& a = script_.actors[size_t(r.actor)];
        if (frame_ < a.from || (a.to >= 0 && frame_ > a.to)) continue;
        auto m = stage_.models.find(r.key);
        if (m == stage_.models.end()) continue;
        Placement& pl = places_[pi++];
        pl.id = pl.modelKey = r.key;
        if (r.model.skin) {
            pose(r, f);
            if (!renderer_.updateRigModel(stage_, r.key, r.pos, &r.nrm)) continue;
        } else {
            sceneActorPlace(a, f, pl.rot, pl.pos);
        }
        DrawItem d;
        d.stage = &stage_, d.model = &m->second, d.placement = &pl;
        d.sceneLight = 1;   // (the actors' light)
        items.push_back(d);
    }
    if (standInsOpen_) {
        const size_t firstStandIn = items.size();
        standIns_.begin();
        for (size_t i = 0; i < script_.actors.size(); ++i) {
            const scene::Actor& a = script_.actors[i];
            if (!standIns_.has(int(i)) || frame_ < a.from || (a.to >= 0 && frame_ > a.to)) continue;
            float R[9], P[3];
            sceneActorPlace(a, f, R, P);
            standIns_.add(int(i), f - float(a.from), R, P, items);
        }
        for (size_t k = firstStandIn; k < items.size(); ++k) items[k].sceneLight = 1;
    }
    // the eye: rows right / up / forward (column-major), the frustum by the field of view and the picture's shape
    Renderer::EyeView ev;
    const scene::V3& R = view.right; const scene::V3& U = view.up; const scene::V3& F = view.fwd; const scene::V3& E = view.pos;
    const float vm[16] = {R[0], U[0], F[0], 0, R[1], U[1], F[1], 0, R[2], U[2], F[2], 0,
                          -(R[0] * E[0] + R[1] * E[1] + R[2] * E[2]), -(U[0] * E[0] + U[1] * E[1] + U[2] * E[2]),
                          -(F[0] * E[0] + F[1] * E[1] + F[2] * E[2]), 1};
    std::memcpy(ev.view, vm, sizeof vm);
    const float ty = std::tan(view.fovDeg * kPi / 360.0f), tx = ty * float(w) / float(h);
    ev.tanLeft = -tx, ev.tanRight = tx, ev.tanUp = ty, ev.tanDown = -ty;
    ev.nearZ = std::clamp(script_.nearZ, 0.01f, 1.0f);
    Camera cam;
    cam.pos[0] = E[0], cam.pos[1] = E[1], cam.pos[2] = E[2];
    cam.fovY = view.fovDeg * kPi / 180.0f;
    cam.nearZ = ev.nearZ;
    RenderOptions o;
    o.lighting = false;
    o.animFrame = uint64_t(std::max(frame_, 0));   // fxanim: the pack models' loops by the scene's frame
    std::copy(script_.clear.begin(), script_.clear.end(), o.clear);
    o.sceneLook = true;
    for (int k = 0; k < 3; ++k) {
        o.sceneAmbient[k] = env.ambient[size_t(k)], o.sceneDiffuse[k] = env.diffuse[size_t(k)], o.sceneLightDir[k] = env.lightDir[size_t(k)];
        o.sceneFogColor[k] = env.fogColor[size_t(k)];
        o.sceneActorAmbient[k] = env.actorAmbient[size_t(k)], o.sceneActorDiffuse[k] = env.actorDiffuse[size_t(k)];
        o.sceneActorLightDir[k] = env.actorLightDir[size_t(k)];
    }
    o.sceneFog = env.fog, o.sceneFogNear = env.fogNear, o.sceneFogFar = env.fogFar;
    if (env.fog && script_.clearFog) std::copy(env.fogColor.begin(), env.fogColor.end(), o.clear);   // (clear = fog: the empty parts in the fog's colour)
    renderer_.eye = &ev;
    renderer_.draw(items, cam, w, h, o);
    renderer_.eye = nullptr;
    drawPictures(w, h);
}

void ScenePlayer::drawPictures(int w, int h)
{
    if (opt_.background) return;   // (behind the menu: none, as the live attract's 3D)
    // 640 x 480 screen units, fitted 4:3 in the middle of the picture
    const float s = std::min(float(w) / 640.0f, float(h) / 480.0f);
    const float x0 = (float(w) - 640.0f * s) / 2, y0 = (float(h) - 480.0f * s) / 2;
    for (size_t i = 0; i < script_.pictures.size(); ++i) {
        const scene::Picture& p = script_.pictures[i];
        if (frame_ < p.from || (p.to >= 0 && frame_ > p.to)) continue;
        float alpha = 1;
        if (p.fade > 0) {
            alpha = std::min(alpha, float(frame_ - p.from + 1) / float(p.fade));
            if (p.to >= 0) alpha = std::min(alpha, float(p.to - frame_ + 1) / float(p.fade));
            alpha = std::clamp(alpha, 0.0f, 1.0f);
        }
        if (!p.text.empty() && (capFont_ || subs::modFontOn()) && quadProgram_) {   // subfont / caption_font: a TTF's letters
            const render::TtfText* tf = subs::fontChain(lang::anyFont());
            if (capFont_) {
                if (!capText_) {
                    std::vector<const render::TtfFont*> fl{capFont_.get()};
                    if (tf) for (const render::TtfFont* g : tf->fonts()) fl.push_back(g);
                    capText_ = std::make_unique<render::TtfText>(fl);
                }
                tf = capText_.get();
            }
            Pic& c = pics_[i];
            const float em = script_.captionSize * s;   // (caption_size, 480-line units; 20: the subtitles' size)
            if (tf && (!c.tex || c.em != em)) {
                const int pad = int(em * 0.25f) + 3;
                // caption_spacing: each letter drawn on its own, spaced; caption_bold: thickened by em / 14 to the right
                const float gap = script_.captionSpacing * em;
                std::vector<std::string> letters;
                for (size_t k = 0; k < p.text.size();) {
                    const size_t k0 = k;
                    render::utf8Next(p.text, k);
                    letters.push_back(p.text.substr(k0, k - k0));
                }
                float textW = 0;
                for (const std::string& l : letters) textW += tf->width(l, em) + gap;
                const int bold = script_.captionBold ? std::max(1, int(em / 14.0f + 0.5f)) : 0;
                const int tw = int(textW) + 2 * pad + bold, th = int(em * 1.5f) + 2 * pad;
                std::vector<float> cov(size_t(tw) * size_t(th), 0.0f);
                float penX = float(pad);
                for (const std::string& l : letters) {
                    tf->draw(l, em, penX, float(pad) + em * 1.05f, [&](int px, int py, float a) {
                        for (int b = 0; b <= bold; ++b)
                            if (px + b >= 0 && py >= 0 && px + b < tw && py < th) cov[size_t(py) * size_t(tw) + size_t(px + b)] = std::min(1.0f, cov[size_t(py) * size_t(tw) + size_t(px + b)] + a);
                    });
                    penX += tf->width(l, em) + gap;
                }
                const int r = std::max(1, int(em / 20.0f + 0.5f));   // (white letters with a dark edge, as the subtitles)
                std::vector<uint8_t> rgba(size_t(tw) * size_t(th) * 4, 0);
                for (int y = 0; y < th; ++y)
                    for (int x = 0; x < tw; ++x) {
                        float edge = 0;
                        for (int dy = -r; dy <= r; ++dy)
                            for (int dx = -r; dx <= r; ++dx)
                                if (x + dx >= 0 && y + dy >= 0 && x + dx < tw && y + dy < th) edge = std::max(edge, cov[size_t(y + dy) * size_t(tw) + size_t(x + dx)]);
                        if (edge <= 0.0f) continue;
                        const float a = cov[size_t(y) * size_t(tw) + size_t(x)];
                        uint8_t* d = &rgba[(size_t(y) * size_t(tw) + size_t(x)) * 4];   // (rows top first, as the pictures)
                        const uint8_t v = uint8_t(255.0f * a / std::max(a + (1.0f - a) * edge, 1e-3f));
                        d[0] = d[1] = d[2] = v;
                        d[3] = uint8_t(255.0f * std::max(a, edge * 0.9f));
                    }
                if (!c.tex) gl::GenTextures(1, &c.tex);
                gl::BindTexture(gl::TEXTURE_2D, c.tex);
                gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MIN_FILTER, gl::LINEAR);
                gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MAG_FILTER, gl::LINEAR);
                gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_S, gl::CLAMP_TO_EDGE);
                gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_T, gl::CLAMP_TO_EDGE);
                gl::PixelStorei(gl::UNPACK_ALIGNMENT, 1);
                gl::TexImage2D(gl::TEXTURE_2D, 0, gl::RGBA8, tw, th, 0, gl::RGBA, gl::UNSIGNED_BYTE, rgba.data());
                c.w = tw, c.h = th, c.em = em;
            }
            if (c.tex) {
                const float cx = x0 + (p.rect[0] + p.rect[2] / 2) * s, cy = y0 + (p.rect[1] + p.rect[3] / 2) * s;
                const float k = std::min(1.0f, 0.96f * float(w) / float(c.w));   // (wider than the picture: made to fit)
                const float cw = float(c.w) * k, ch = float(c.h) * k, px = cx - cw / 2, py = cy - ch / 2;
                gl::Viewport(0, 0, w, h);
                gl::Disable(gl::DEPTH_TEST);
                gl::Enable(gl::BLEND);
                gl::BlendFunc(gl::SRC_ALPHA, gl::ONE_MINUS_SRC_ALPHA);
                gl::UseProgram(quadProgram_);
                gl::Uniform4f(uQuadRect_, px / float(w) * 2 - 1, 1 - (py + ch) / float(h) * 2, cw / float(w) * 2, ch / float(h) * 2);
                gl::Uniform1f(uQuadAlpha_, alpha);
                gl::ActiveTexture(gl::TEXTURE0);
                gl::BindTexture(gl::TEXTURE_2D, c.tex);
                gl::BindVertexArray(quadVao_);
                gl::DrawArrays(gl::TRIANGLE_STRIP, 0, 4);
                gl::BindVertexArray(0);
                gl::Disable(gl::BLEND);
                continue;
            }
        }
        if (!p.text.empty()) {   // a caption: centred in its box
            caption_.setText({p.text}, std::max(1, int(s * 2 + 0.5f)));
            caption_.drawAnchored(w, h, x0 + (p.rect[0] + p.rect[2] / 2) * s, y0 + (p.rect[1] + p.rect[3] / 2) * s, 0.5f, 0.5f);
            continue;
        }
        if (!pics_[i].tex || !quadProgram_) continue;
        const float px = x0 + p.rect[0] * s, py = y0 + p.rect[1] * s, pw = p.rect[2] * s, ph = p.rect[3] * s;
        gl::Viewport(0, 0, w, h);
        gl::Disable(gl::DEPTH_TEST);
        gl::Enable(gl::BLEND);
        gl::BlendFunc(gl::SRC_ALPHA, gl::ONE_MINUS_SRC_ALPHA);
        gl::UseProgram(quadProgram_);
        gl::Uniform4f(uQuadRect_, px / float(w) * 2 - 1, 1 - (py + ph) / float(h) * 2, pw / float(w) * 2, ph / float(h) * 2);
        gl::Uniform1f(uQuadAlpha_, alpha);
        gl::ActiveTexture(gl::TEXTURE0);
        gl::BindTexture(gl::TEXTURE_2D, pics_[i].tex);
        gl::BindVertexArray(quadVao_);
        gl::DrawArrays(gl::TRIANGLE_STRIP, 0, 4);
        gl::BindVertexArray(0);
        gl::Disable(gl::BLEND);
    }
}

} // namespace hotd::game
