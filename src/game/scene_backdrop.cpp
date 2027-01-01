// Scripted scenes in the front end: the intro and the menu's background (game/scene_backdrop.h)
#include "game/scene_backdrop.h"

#include "game/audio.h"
#include "render/gl.h"

#include <algorithm>

namespace hotd::game {

namespace {
std::vector<SceneChoice>& choices()
{
    static std::vector<SceneChoice> c;
    return c;
}
} // namespace

void setSceneChoices(const std::vector<ModPack>& active)
{
    std::vector<SceneChoice>& c = choices();
    c.clear();
    for (const ModPack& p : active) {
        if (p.type != "scene" || p.dir.empty()) continue;
        scene::Script s;
        if (!scene::load(p.dir, s) || !s.intro) continue;
        bool with = s.rigsWith.empty();
        for (const ModPack& q : active) {
            std::string id = q.id;
            for (char& ch : id) ch = char(std::tolower(static_cast<unsigned char>(ch)));
            with = with || id == s.rigsWith;
        }
        c.push_back({p.id, !s.name.empty() ? s.name : !p.name.empty() ? p.name : p.id, p.dir, !with});
    }
}

const std::vector<SceneChoice>& sceneChoices() { return choices(); }

const SceneChoice* sceneChoice(const std::string& id)
{
    if (id.empty()) return nullptr;
    for (const SceneChoice& c : choices())
        if (c.id == id) return &c;
    return nullptr;
}

std::string sceneChoiceStep(const std::string& id, int dir)
{
    const std::vector<SceneChoice>& c = choices();
    const int n = int(c.size()) + 1;
    int at = 0;
    for (size_t i = 0; i < c.size(); ++i)
        if (c[i].id == id) at = int(i) + 1;
    at = ((at + (dir < 0 ? -1 : 1)) % n + n) % n;
    return at == 0 ? std::string() : c[size_t(at - 1)].id;
}

std::string sceneChoiceLabel(const std::string& id, const char* none)
{
    const SceneChoice* c = sceneChoice(id);
    return c ? c->name : std::string(none);
}

bool SceneBackdrop::frame(const SceneChoice& c, const ScenePlayer::Options& opt, int w, int h, Picture& out)
{
    ScenePlayer::Options o = opt;
    o.background = true;
    if (w <= 0 || h <= 0 || failed_ == c.dir) return false;
    if (!player_ || dir_ != c.dir) {
        stop();
        player_ = std::make_unique<ScenePlayer>();
        std::string err;
        if (!player_->open(c.dir, o, err)) {
            SDL_Log("menu background: %s: %s (the attract instead)", c.name.c_str(), err.c_str());
            player_.reset();
            failed_ = c.dir;
            return false;
        }
        dir_ = c.dir;
        lastNs_ = SDL_GetTicksNS();
        carry_ = 0;
        shot_ = lastFrame_ = -1, fading_ = false;
    }
    if (w != w_ || h != h_ || !fbo_) {
        if (fbo_) gl::DeleteFramebuffers(1, &fbo_), gl::DeleteTextures(2, tex_), gl::DeleteRenderbuffers(1, &depth_);
        gl::GenFramebuffers(1, &fbo_);
        gl::BindFramebuffer(gl::FRAMEBUFFER, fbo_);
        gl::GenTextures(2, tex_);
        for (unsigned t : tex_) {
            gl::BindTexture(gl::TEXTURE_2D, t);
            gl::TexImage2D(gl::TEXTURE_2D, 0, gl::RGBA8, w, h, 0, gl::RGBA, gl::UNSIGNED_BYTE, nullptr);
            gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MIN_FILTER, gl::LINEAR);
            gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MAG_FILTER, gl::LINEAR);
            gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_S, gl::CLAMP_TO_EDGE);
            gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_T, gl::CLAMP_TO_EDGE);
        }
        cur_ = 0, shot_ = lastFrame_ = -1, fading_ = false;
        gl::GenRenderbuffers(1, &depth_);
        gl::BindRenderbuffer(gl::RENDERBUFFER, depth_);
        gl::RenderbufferStorage(gl::RENDERBUFFER, gl::DEPTH_COMPONENT24, w, h);
        gl::FramebufferRenderbuffer(gl::FRAMEBUFFER, gl::DEPTH_ATTACHMENT, gl::RENDERBUFFER, depth_);
        w_ = w, h_ = h;
    }
    // the scene's frames by the clock (its rate), looping
    const uint64_t now = SDL_GetTicksNS();
    carry_ += double(now - lastNs_) * 1e-9 * double(player_->script().rate);
    lastNs_ = now;
    for (int k = 0; carry_ >= 1.0 && k < 8; ++k, carry_ -= 1.0) {
        player_->step();
        if (player_->done()) player_->restart();
    }
    carry_ = std::min(carry_, 1.0);
    // the black-outs and the parts without a camera: passed over
    const scene::Script& s = player_->script();
    for (int k = 0; k < player_->length() && !scene::shownAt(s, player_->frame()); ++k) {
        player_->step();
        if (player_->done()) player_->restart();
    }
    if (!scene::shownAt(s, player_->frame())) {   // (nothing to show at all)
        SDL_Log("menu background: %s: every frame is black (the attract instead)", c.name.c_str());
        stop();
        failed_ = c.dir;
        return false;
    }
    // a cut (another camera segment, a gap, the loop): the last picture kept, the new one faded in over it
    const int shot = scene::shotAt(s, player_->frame()), at = player_->frame();
    if (lastFrame_ >= 0 && (shot != shot_ || at < lastFrame_ || at > lastFrame_ + 8))
        cur_ = 1 - cur_, fading_ = true, fadeNs_ = now;
    shot_ = shot, lastFrame_ = at;
    gl::BindFramebuffer(gl::FRAMEBUFFER, fbo_);
    gl::FramebufferTexture2D(gl::FRAMEBUFFER, gl::COLOR_ATTACHMENT0, gl::TEXTURE_2D, tex_[cur_], 0);
    player_->draw(w, h);
    gl::BindFramebuffer(gl::FRAMEBUFFER, 0);
    out = Picture{tex_[cur_], 0, 1.0f};
    if (fading_) {
        const float t = std::clamp(float(double(now - fadeNs_) / 5e8), 0.0f, 1.0f);
        out.oldTex = tex_[1 - cur_], out.mix = t * t * (3.0f - 2.0f * t);
        fading_ = t < 1.0f;
    }
    return true;
}

void SceneBackdrop::hold() { lastNs_ = SDL_GetTicksNS(); }

void SceneBackdrop::stop()
{
    if (player_) player_->close();
    player_.reset();
    dir_.clear();
    if (fbo_) gl::DeleteFramebuffers(1, &fbo_), gl::DeleteTextures(2, tex_), gl::DeleteRenderbuffers(1, &depth_);
    fbo_ = tex_[0] = tex_[1] = depth_ = 0;
    w_ = h_ = cur_ = 0;
    shot_ = lastFrame_ = -1, fading_ = false;
}

bool playSceneIntro(SDL_Window* window, const SceneChoice& c, const ScenePlayer::Options& o, Audio* audio)
{
    ScenePlayer player;
    std::string err;
    if (!player.open(c.dir, o, err)) {
        SDL_Log("intro: %s: %s (skipped)", c.name.c_str(), err.c_str());
        return true;
    }
    player.setAudio(audio);
    SDL_Log("intro: %s (%d frames; a key, click or button skips it)", c.name.c_str(), player.length());
    uint64_t last = SDL_GetTicksNS();
    double carry = 0;
    bool open = true, skip = false;
    while (!player.done() && !skip) {
        for (SDL_Event e; SDL_PollEvent(&e);) {
            if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                open = false, skip = true;
                SDL_Event q{};
                q.type = SDL_EVENT_QUIT;
                SDL_PushEvent(&q);
                break;
            }
            if ((e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) || e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
                e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || e.type == SDL_EVENT_FINGER_DOWN)
                skip = true;
        }
        const uint64_t now = SDL_GetTicksNS();
        carry += double(now - last) * 1e-9 * double(player.script().rate);
        last = now;
        for (int k = 0; carry >= 1.0 && k < 8 && !player.done(); ++k, carry -= 1.0) player.step();
        carry = std::min(carry, 1.0);
        int ww = 0, wh = 0;
        SDL_GetWindowSizeInPixels(window, &ww, &wh);
        gl::BindFramebuffer(gl::FRAMEBUFFER, 0);
        player.draw(ww, wh);
        SDL_GL_SwapWindow(window);
    }
    if (audio) audio->stopPcSound();
    player.close();
    return open;
}

} // namespace hotd::game
