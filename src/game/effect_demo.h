// The Effects page's example (game/effects_page.h): the game itself in a small window, a creature at a time walking in and
// being shot by the checks' automatic player, so an effect shows exactly as it does in play (they are draw-only mods of the
// running game). Its own runtime and view, muted, loaded on a worker; nothing of it reaches the player's game or scores.
#pragma once

#include "render/gl.h"

#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <string>

namespace hotd::game {

class GameView;
class Host;
class Runtime;

class EffectDemo {
public:
    EffectDemo();
    ~EffectDemo();
    enum Scene { kWalkers, kMagician };   // Survival's courtyard; the Magician's fight (his afterimages)
    struct Files { std::string regions, dumps, texsets, pc; int blood = 0; bool base = true, hotd2Fx = true; };   // base: HOTD1 as it is, no add-on's looks
    std::function<void(Runtime&, int)> play;   // the automatic player's input for a frame (main.cpp autofire)
    // one menu frame: loads / runs / draws `scene` w x h with these files. The picture's texture, 0: none yet
    gl::GLuint frame(Scene scene, const Files& f, int w, int h, double seconds);
    // that picture on the window (pixels from its lower left corner)
    void show(int x, int y);
    bool failed() const { return failed_; }
    void stop();   // the page is left: everything freed

private:
    struct Load;
    void load(Scene scene, const Files& f, bool withView);
    bool target(int w, int h);
    std::string key_;
    std::future<std::unique_ptr<Load>> job_;
    std::unique_ptr<Host> host_, next_;     // the run shown; the one after it, ready
    std::unique_ptr<GameView> view_;
    gl::GLuint fbo_ = 0, tex_ = 0, depth_ = 0, prog_ = 0, vao_ = 0;
    int w_ = 0, h_ = 0;
    // the window follows the nearest creature, near enough to see (the arcade's screen: 496 x 384, the middle 0, y up): where
    // it looks, and the frames it stays on one that fell
    void look(const Runtime& r);
    float at_[2] = {}, eye_[2] = {};
    int stay_ = 0;
    bool near_ = false;                     // it is close: the player may shoot
    float zoom_ = 1.0f;
    int shown_[2] = {};                     // the window's size (the picture is zoom_ times it)
    int ran_ = 0;                           // frames of the run shown
    double due_ = 0;                        // game frames owed
    bool drawn_ = false, failed_ = false;
};

} // namespace hotd::game
