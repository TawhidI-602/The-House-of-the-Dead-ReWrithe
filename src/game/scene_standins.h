// Scripted scenes (recap, 2026-12-20; docs/modding/scenes.md): an actor's stand-in, one of the game's own bodies posed by
// one of its own motions (the arcade skeletons and motions, assets/arcade_anim.h), from the player's files (the arcade
// ROMs or the 1998 PC release, by the Models setting). A scene uses them when its rigs are not wanted (the actor has no
// rig, or the player turned the pack's models off). Draw only.
#pragma once

#include "assets/arcade_anim.h"
#include "assets/arcade_loader.h"
#include "assets/pc_loader.h"
#include "game/scene_script.h"
#include "render/renderer.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace hotd::game {

class SceneStandIns {
public:
    struct Paths {
        std::string regions, dumps, texsets;   // the arcade's (empty regions: no arcade files)
        std::string pc;                        // the PC install ("" none)
        int blood = 0;                         // PcConfig::blood
        bool preferPc = false;                 // the Models setting: PC first (else the arcade's, then the PC's)
    };
    // the actors' bodies and motions resolved, their chapters' stages loaded and uploaded to `renderer` (a GL context
    // current). An actor whose stand-in cannot be found is said in `notes` and left out (drawn as nothing)
    bool open(const Paths& p, const std::vector<scene::Actor>& actors, Renderer& renderer, std::vector<std::string>& notes,
              std::string& err);
    void close(Renderer& renderer);
    bool has(int actor) const { return actors_.count(actor) != 0; }
    // the actor's body at `t` frames into its range: its parts placed by the actor's world turn / place (row-major,
    // r * v + p, the scale inside r). The placements live until the next call to begin()
    void begin();
    void add(int actor, float t, const float r[9], const float p[3], std::vector<DrawItem>& out);
    // a body's type / a motion by name ("BO_..."/"MO_...", the prefix optional, any case) or number; -1 none
    int typeOf(const std::string& name) const;
    int motionOf(const std::string& name) const;

private:
    struct Body { int type = -1, motion = -1, chapter = 0; const StageData* stage = nullptr; float speed = 1; bool loop = true; int hold = 1; int set = -1;   // (hold: the frame a held motion stands at)
                  float r[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; float p[3] = {0, 0, 0}; };
    std::map<int, Body> actors_;
    CreatureAnimations anim_;
    std::unique_ptr<ArcadeSource> arcade_;
    std::unique_ptr<PcSource> pc_;
    std::map<std::pair<int, int>, std::unique_ptr<StageData>> stages_;   // (source, chapter)
    std::vector<Placement> places_;
    std::vector<Xform> pose_;
};

} // namespace hotd::game
