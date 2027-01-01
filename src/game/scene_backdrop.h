// Scripted scenes in the front end (recap, 2026-12-20; docs/modding/scenes.md): the On scene mods that say intro = on
// are offered as the game's intro (Options > ReWrithe > Intro, launcher.ini introscene=) and as the Remake menu's
// background (Menu Background, menuscene=). The intro plays full screen once after the start-up splash (any key, click
// or button skips it); the background loops behind the menus in place of the live attract, silent.
#pragma once

#include "assets/mods.h"
#include "game/scene_player.h"

#include <SDL3/SDL.h>

#include <memory>
#include <string>
#include <vector>

namespace hotd::game {

class Audio;

struct SceneChoice { std::string id, name, dir; bool standIns = false; };   // standIns: its rigs_with mod is not On
// the On mods' scenes that are offered (type = scene, a scene.ini with intro = on), by the mods' order
void setSceneChoices(const std::vector<ModPack>& active);
const std::vector<SceneChoice>& sceneChoices();
const SceneChoice* sceneChoice(const std::string& id);   // null: "" or not On
// the settings' value after `id` in the list "" (Original / the attract), then the choices (dir +1 / -1, wraps)
std::string sceneChoiceStep(const std::string& id, int dir);
std::string sceneChoiceLabel(const std::string& id, const char* none);   // the choice's name, or `none` for ""

// the menu's background: the scene looping into a texture (w x h), by the live attract's rules (user 2026-12-23): no
// captions or pictures, its black-outs passed over, each cut cross-faded (0.5 s) from the picture before.
// False: it cannot play (the caller's own background)
class SceneBackdrop {
public:
    struct Picture { unsigned tex = 0, oldTex = 0; float mix = 1.0f; };   // oldTex: faded from (0 none), mix: how far
    bool frame(const SceneChoice& c, const ScenePlayer::Options& o, int w, int h, Picture& out);
    void hold();   // another screen shows: held where it is
    void stop();
    ~SceneBackdrop() { stop(); }

private:
    std::unique_ptr<ScenePlayer> player_;
    std::string dir_, failed_;
    unsigned fbo_ = 0, tex_[2] = {}, depth_ = 0;
    int cur_ = 0, shot_ = -1, lastFrame_ = -1;   // tex_[cur_]: the picture shown; its camera segment and frame (-1 none yet)
    bool fading_ = false;
    uint64_t fadeNs_ = 0;
    int w_ = 0, h_ = 0;
    uint64_t lastNs_ = 0;
    double carry_ = 0;
};

// the intro: the scene full screen on the window, at its rate, its sounds through `audio` (may be null), until it ends or
// a key / click / button / touch. False: the window was closed (an SDL quit event is put back for the caller)
bool playSceneIntro(SDL_Window* window, const SceneChoice& c, const ScenePlayer::Options& o, Audio* audio);

} // namespace hotd::game
