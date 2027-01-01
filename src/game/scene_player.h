// Scripted scenes (recap, 2026-12-20; docs/modding/scenes.md): plays a scene mod (game/scene_script.h) in real time:
// its glTF scenery and rigged actors (skinned on the CPU by their own clips), or the actors' stand-ins from the game's
// own bodies (game/scene_standins.h), the camera segments, the light and fog (RenderOptions::sceneLook), black-outs,
// its sounds and music, its pictures and captions. It owns its renderer and draws a whole picture; nothing here reads
// or writes game state.
#pragma once

#include "assets/model_import.h"
#include "assets/rig.h"
#include "game/scene_script.h"
#include "game/scene_standins.h"
#include "render/overlay.h"
#include "render/renderer.h"
#include "render/ttf.h"

#include <memory>
#include <string>
#include <vector>

namespace hotd::game {

class Audio;

class ScenePlayer {
public:
    struct Options {
        bool standIns = false;           // every actor with a stand-in drawn as it (the pack's models off)
        SceneStandIns::Paths paths;      // the game's files (the stand-ins)
        bool background = false;         // behind the menu: no pictures, no captions, menu_filter = off's plain look
    };
    // the scene in modDir (its scene.ini), its models uploaded (a GL context current). Problems of the file are in
    // notes(); false with err: nothing playable
    bool open(const std::string& modDir, const Options& o, std::string& err);
    void close();
    bool isOpen() const { return open_; }
    const scene::Script& script() const { return script_; }
    const std::vector<std::string>& notes() const { return notes_; }

    void setAudio(Audio* a) { audio_ = a; }
    void restart() { frame_ = 0; next_ = 0; }
    // one frame on (60 a second by the scene's rate): its sounds start
    void step();
    int frame() const { return frame_; }
    int length() const { return length_; }
    bool done() const { return frame_ >= length_; }
    // the picture of the current frame into the bound framebuffer (w x h), then its pictures and captions
    void draw(int w, int h);

private:
    struct RigActor {
        int actor = -1;
        uint32_t key = 0;
        ImportModel model;               // the file's triangles (bind pose) and skin
        int clip = -1;
        std::vector<int> order;          // joints parents first
        std::vector<float> pos;          // posed corners (the uploaded order)
        std::vector<float> nrm;          // smooth: their normals (the same order; rest ones from the file, else made)
        std::vector<rig::V3> restN;      // smooth: per corner its rest normal (the file's space; made once)
    };
    bool open_ = false;
    scene::Script script_;
    std::vector<std::string> notes_;
    Options opt_;
    Renderer renderer_;
    StageData stage_;                    // the scenery and rigs (custom models of the scene's own)
    std::vector<Placement> places_;
    std::vector<RigActor> rigs_;
    std::vector<uint32_t> pieceKey_;    // per piece its model (pieces of the same file and transform share one)
    SceneStandIns standIns_;
    bool standInsOpen_ = false;
    Audio* audio_ = nullptr;
    int frame_ = 0, length_ = 0;
    size_t next_ = 0;                    // the next sound (script_.sounds sorted by `at`)
    // pictures / captions
    Overlay caption_;
    std::unique_ptr<render::TtfFont> capFont_;     // caption_font (null: none)
    std::unique_ptr<render::TtfText> capText_;     // it, then the subtitle / game fonts
    struct Pic { int w = 0, h = 0; unsigned tex = 0; float em = 0; };   // (a caption in a mod's font: em its size)
    std::vector<Pic> pics_;
    unsigned quadProgram_ = 0, quadVao_ = 0;
    int uQuadRect_ = -1, uQuadAlpha_ = -1;
    void pose(RigActor& r, float frame);
    void drawPictures(int w, int h);
};

// the actor's world turn (row-major, scale inside) and place at scene frame f (its pos, or its path's)
void sceneActorPlace(const scene::Actor& a, float f, float r[9], float p[3]);

} // namespace hotd::game
