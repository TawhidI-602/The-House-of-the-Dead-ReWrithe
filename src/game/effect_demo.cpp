#include "game/effect_demo.h"

#include "assets/mods.h"
#include "game/bossmode.h"
#include "game/host.h"
#include "game/hotd2fx.h"
#include "game/runtime.h"
#include "game/survival.h"
#include "game/view.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <optional>

namespace hotd::game {

namespace {
constexpr int kAhead[2] = {900, 700};    // frames run before the first one shown, at most: the way in (nobody there yet)
constexpr int kLength[2] = {1500, 2400}; // a run's frames shown (25 s, 40 s), then the next one from the start
constexpr double kRate = 57.52;          // the game's frames a second
constexpr float kNear = 78.0f;           // how far off a creature is shot (world units; it stands about 16 high)
constexpr float kZoom = 2.4f;            // the window shows this much less than the game's screen
constexpr int kStay = 170;               // frames on a body that fell (HOTD2's corpse time, 120, and a little)
}

static float nearest(const Runtime& r);

struct EffectDemo::Load {
    std::unique_ptr<Host> host;
    std::unique_ptr<GameView::Prepared> view;
    std::string err;
};

EffectDemo::EffectDemo() = default;
EffectDemo::~EffectDemo() { if (job_.valid()) job_.wait(); }

void EffectDemo::load(Scene scene, const Files& f, bool withView)
{
    job_ = std::async(std::launch::async, [scene, f, withView, play = play] {
        std::optional<BaseGameScope> base;
        if (f.base) base.emplace();
        auto l = std::make_unique<Load>();
        l->host = std::make_unique<Host>();
        if (!l->host->load(f.regions, std::string(), std::string(), l->err)) {
            l->host.reset();
            return l;
        }
        Runtime& r = l->host->runtime();
        r.audio = nullptr;   // (muted: the menu's music plays)
        r.log = nullptr;
        r.livesKept = true;
        r.fbiScreen = false;
        r.settings.bloodColor = (f.blood & 0x7F000000) ? 0 : f.blood;
        r.pcModels = !f.pc.empty();
        r.apply_settings();
        if (scene == kMagician) {
            r.boss.begin(5);   // (kBossNames[3])
            r.boss.players = 1;
            r.bossNoContinue = true;
            r.boss.startGame(r, 1);
        } else {
            r.survival.arena = std::max(0, survivalArenaParse("courtyard"));
            r.survival.seed = 7;
            r.survival.maxAlive = 2;   // (few at a time: each one's end is seen)
            r.survival.startGame(r, 1);
        }
        for (int i = 0; i < kAhead[scene]; ++i) {   // (nothing drawn: the way to the place)
            for (auto& g : r.gun) g = {};
            if (play && scene != kWalkers) play(r, i);
            r.frame();
            r.chapterChanged = -1;
            if (scene == kWalkers && r.survival.frozen && nearest(r) < kNear * 1.25f) break;   // (the first one is nearly there)
        }
        if (withView) l->view = GameView::prepare(f.regions, f.dumps, f.texsets, scene == kMagician ? 3 : 0, f.pc, f.blood, true);
        return l;
    });
}

void EffectDemo::look(const Runtime& r)
{
    float best = 1e30f, x = 0, y = 0;
    for (uint32_t obj : r.shootable) {
        const float cx = r.mem.f32(obj + 0x38), cy = r.mem.f32(obj + 0x3C), z = r.mem.f32(obj + 0x40);
        if (z > 5.0f && z < best && std::abs(cx * 496.0f / z) <= 248.0f) best = z, x = cx * 496.0f / z, y = (cy - 3.0f) * 496.0f / z;
    }
    if (near_ && best >= kNear) near_ = false, stay_ = kStay;   // (it fell: on it a while longer)
    if (best < kNear) near_ = true, stay_ = 0;
    if (best < 1e30f && (near_ || stay_ == 0)) at_[0] = x, at_[1] = y;
    if (stay_ > 0 && !near_) --stay_;
    for (int k = 0; k < 2; ++k) eye_[k] += (at_[k] - eye_[k]) * 0.06f;
}

// how far off the nearest creature is (1e30: none)
static float nearest(const Runtime& r)
{
    float best = 1e30f;
    for (uint32_t obj : r.shootable)
        if (const float z = r.mem.f32(obj + 0x40); z > 5.0f) best = std::min(best, z);
    return best;
}

bool EffectDemo::target(int w, int h)
{
    if (!fbo_) {
        gl::GenFramebuffers(1, &fbo_);
        gl::GenTextures(1, &tex_);
        gl::GenRenderbuffers(1, &depth_);
        w_ = h_ = 0;
    }
    gl::BindFramebuffer(gl::FRAMEBUFFER, fbo_);
    if (w != w_ || h != h_) {
        gl::BindTexture(gl::TEXTURE_2D, tex_);
        gl::TexImage2D(gl::TEXTURE_2D, 0, gl::RGBA8, w, h, 0, gl::RGBA, gl::UNSIGNED_BYTE, nullptr);
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MIN_FILTER, gl::LINEAR);
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MAG_FILTER, gl::LINEAR);
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_S, gl::CLAMP_TO_EDGE);
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_T, gl::CLAMP_TO_EDGE);
        gl::BindRenderbuffer(gl::RENDERBUFFER, depth_);
        gl::RenderbufferStorage(gl::RENDERBUFFER, gl::DEPTH_COMPONENT24, w, h);
        gl::FramebufferTexture2D(gl::FRAMEBUFFER, gl::COLOR_ATTACHMENT0, gl::TEXTURE_2D, tex_, 0);
        gl::FramebufferRenderbuffer(gl::FRAMEBUFFER, gl::DEPTH_ATTACHMENT, gl::RENDERBUFFER, depth_);
        w_ = w, h_ = h;
        drawn_ = false;
    }
    return gl::CheckFramebufferStatus(gl::FRAMEBUFFER) == gl::FRAMEBUFFER_COMPLETE;
}

gl::GLuint EffectDemo::frame(Scene scene, const Files& f, int w, int h, double seconds)
{
    std::optional<BaseGameScope> base;   // (HOTD1 as it is, whatever add-ons are on: only the effects differ)
    if (f.base) base.emplace();
    struct FxScope {   // (HOTD1 as it is: an add-on's HOTD2 Effects off too, unless the player's own switch is on)
        const bool was = hotd2fxSettings().on;
        ~FxScope() { hotd2fxSettings().on = was; }
    } fx;
    if (f.base && !f.hotd2Fx) hotd2fxSettings().on = false;
    const std::string key = std::to_string(int(scene)) + "|" + f.regions + "|" + f.pc + "|" + std::to_string(f.blood) + (f.base ? "" : "+");
    if (key != key_) {   // (another scene or other files: from the start)
        if (job_.valid()) {
            if (job_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return drawn_ ? tex_ : 0;
            job_.get();
        }
        if (view_) view_->shutdown();
        view_.reset(), host_.reset(), next_.reset();
        key_ = key, ran_ = 0, due_ = 0, drawn_ = false, failed_ = false;
        load(scene, f, true);
    }
    if (failed_) return 0;
    if (job_.valid() && job_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        std::unique_ptr<Load> l = job_.get();
        std::string err = l->err;
        if (l->host && l->view) {
            auto v = std::make_unique<GameView>();
            if (l->view->ok && v->finish(std::move(l->view), err)) view_ = std::move(v);
            else l->host.reset();
        }
        if (!l->host) {
            std::fprintf(stderr, "effects page: no example (%s)\n", err.c_str());
            failed_ = !host_;
        } else
            (host_ ? next_ : host_) = std::move(l->host);
    }
    if (!host_ || !view_) return 0;
    Runtime& r = host_->runtime();
    due_ = std::min(due_ + seconds * kRate, 4.0);   // (a stall drops the time)
    bool ticked = false, over = false;
    for (; due_ >= 1.0; due_ -= 1.0) {
        look(r);
        if (play && (near_ || scene != kWalkers)) play(r, kAhead[scene] + ran_);
        else for (auto& g : r.gun) g = {};
        r.frame();
        r.chapterChanged = -1;
        ++ran_, ticked = true;
        over = over || r.gameOverDone || r.chapterDone;
    }
    if (ran_ > kLength[scene] / 2 && !next_ && !job_.valid()) load(scene, f, false);
    if ((over || ran_ > kLength[scene]) && next_) host_ = std::move(next_), ran_ = 0, near_ = false, stay_ = 0;
    zoom_ = scene == kWalkers ? kZoom : 1.6f;   // (the Magician flies far and near)
    shown_[0] = w, shown_[1] = h;
    const int tw = int(float(w) * zoom_), th = int(float(h) * zoom_);
    if (((ticked && !over) || !drawn_) && target(tw, th)) {
        view_->opt.clearColor = true;
        view_->draw(host_->runtime(), tw, th);
        drawn_ = true;
    }
    gl::BindFramebuffer(gl::FRAMEBUFFER, 0);
    return drawn_ ? tex_ : 0;
}

void EffectDemo::show(int x, int y)
{
    if (!drawn_) return;
    if (!prog_) {
        const char* vs = "#version 330 core\nuniform vec4 r;\nout vec2 uv;\nvoid main(){ vec2 p = vec2(gl_VertexID & 1, gl_VertexID >> 1); uv = r.xy + p * r.zw; gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0); }\n";
        const char* fs = "#version 330 core\nin vec2 uv;\nout vec4 o;\nuniform sampler2D t;\nvoid main(){ o = vec4(texture(t, uv).rgb, 1.0); }\n";
        const gl::GLuint a = gl::CreateShader(gl::VERTEX_SHADER), b = gl::CreateShader(gl::FRAGMENT_SHADER);
        gl::ShaderSource(a, 1, &vs, nullptr), gl::CompileShader(a);
        gl::ShaderSource(b, 1, &fs, nullptr), gl::CompileShader(b);
        gl::shaderLog(a, "effect example"), gl::shaderLog(b, "effect example");
        prog_ = gl::CreateProgram();
        gl::AttachShader(prog_, a), gl::AttachShader(prog_, b), gl::LinkProgram(prog_);
        gl::programLog(prog_, "effect example");
        gl::DeleteShader(a), gl::DeleteShader(b);
        gl::GenVertexArrays(1, &vao_);
    }
    gl::Viewport(x, y, shown_[0], shown_[1]);
    gl::Disable(gl::DEPTH_TEST), gl::Disable(gl::CULL_FACE), gl::Disable(gl::BLEND);
    gl::UseProgram(prog_);
    gl::Uniform1i(gl::GetUniformLocation(prog_, "t"), 0);
    const float part = 1.0f / zoom_, aspect = float(w_) / float(h_);   // (the game's screen: 384 high)
    const float u = std::clamp(0.5f + eye_[0] / (384.0f * aspect) - part / 2, 0.0f, 1.0f - part), v = std::clamp(0.5f + eye_[1] / 384.0f - part / 2, 0.0f, 1.0f - part);
    gl::Uniform4f(gl::GetUniformLocation(prog_, "r"), u, v, part, part);
    gl::ActiveTexture(gl::TEXTURE0);
    gl::BindTexture(gl::TEXTURE_2D, tex_);
    gl::BindVertexArray(vao_);
    gl::DrawArrays(gl::TRIANGLE_STRIP, 0, 4);
    gl::BindVertexArray(0);
}

void EffectDemo::stop()
{
    if (prog_) gl::DeleteProgram(prog_), gl::DeleteVertexArrays(1, &vao_), prog_ = vao_ = 0;
    if (job_.valid()) job_.get();
    if (view_) view_->shutdown();
    view_.reset(), host_.reset(), next_.reset();
    if (fbo_) gl::DeleteFramebuffers(1, &fbo_);
    if (tex_) gl::DeleteTextures(1, &tex_);
    if (depth_) gl::DeleteRenderbuffers(1, &depth_);
    fbo_ = tex_ = depth_ = 0, w_ = h_ = 0;
    key_.clear(), drawn_ = failed_ = false;
}

} // namespace hotd::game
