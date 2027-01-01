// Scripted scenes (recap, 2026-12-20; docs/modding/scenes.md): hotd --scene <mod folder> --render: a scene played
// headless (a hidden window, an offscreen picture, no sound), the frames --shot-at names written as PNGs to --shot-dir
// (scene_f<N>.png). Checks a scene mod without the menu; the proof sheets are made with it.
#pragma once

#include "game/scene_player.h"

#include <cstdint>
#include <string>
#include <vector>

namespace hotd::game {

struct SceneCliArgs {
    std::string modDir;
    int width = 1280, height = 720;
    std::vector<uint64_t> shotAt;
    std::string shotDir = ".";
    int renderer = 0;                    // the launcher's graphics backend (gl_backend.h)
    ScenePlayer::Options options;
    std::string subtitleFont;            // --scene-font <ttf>: the captions in that font (as a mod's [font] subtitles)
};
int sceneCli(const SceneCliArgs& a);   // 0 played, 1 failed (the reason printed)

} // namespace hotd::game
