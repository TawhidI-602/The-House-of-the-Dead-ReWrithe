// Rig swaps in the game's view (rigswap, 2026-12-19; docs/rigged_characters.md). HIGHLY EXPERIMENTAL. The active mods'
// rigs (assets/mods.h ModPack::rigs) replace the human-bodied characters they name: each frame the bodies of those
// types are found in the draw list, their parts' drawn matrices pose the rig (assets/rig.h), the parts are hidden and
// the skinned rig is drawn in their place. DRAW ONLY, after the game frame (as the Ragdoll mod): the hit areas, damage,
// scores and online play are the game's. A body falls back to its own parts (said once) when a part is not drawn (a
// severed limb), the Ragdoll mod holds it or the Big Head mod scales it.
#pragma once

#include "assets/arcade_anim.h"
#include "assets/assets.h"
#include "assets/rig.h"
#include "assets/rig_mix.h"
#include "game/runtime.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace hotd {
class Renderer;
}

namespace hotd::game {

// the names `replaces =` takes (lower case) -> creature types; empty: not a name (also "type<N>")
std::vector<int> rigTypesOf(const std::string& name);
// every name rigTypesOf knows, in the docs' order (the template and the docs list them)
const std::vector<std::string>& rigNames();
// menulag (2026-12-22): the creature types the On rigs replace (main, when the mods are applied; Rogan's and G's too, the
// characters' seats); warmRigTypes builds their game skeletons (rig::buildGameRig's cache) on a view's prepare worker
void setRigWarmTypes(std::vector<int> types);
void warmRigTypes(const CreatureAnimations& anim);

class RigSwap {
public:
    // the active mods' rigs, each for the human-bodied types its replaces = names (the game's skeletons from anim). Logs
    // the matches; a rig that cannot load is left out (the characters keep their own parts)
    void load(const CreatureAnimations& anim);
    bool any() const { return !rigs_.empty(); }
    // the stage's models the rigs draw through (empty placeholders: the mods' build fills them at upload)
    void addSlots(StageData& sd) const { addSlots(sd, stageSlots()); }
    // what addSlots needs to know of the rigs, apart from them: a worker can add the slots to a stage it loads
    struct StageSlots {
        struct One {
            int rig = 0, slots = 0;
            bool always = false;             // a mod character a seat picked; else only when the stage has one of `models`
            std::vector<uint32_t> models;    // the part models of the bodies it replaces
            bool operator==(const One&) const = default;
        };
        std::vector<One> rigs;
        bool operator==(const StageSlots&) const = default;
    };
    StageSlots stageSlots() const;
    static void addSlots(StageData& sd, const StageSlots& s);
    // the slots load() of these packs will give (picked: a character's place in modchars::list and its mesh copies), when
    // every file loads: any thread
    static StageSlots slotsOfPacks(const std::vector<ModPack>& on, const std::vector<std::pair<int, int>>& picked, const CreatureAnimations& anim);
    // this frame's bodies that take a rig (after the game frame)
    void plan(const Runtime& rt);
    bool planned(uint32_t body) const { return bodies_.count(body) != 0; }
    // a drawn model of a planned body: its part's world matrix (row-major rotation r, place t) noted; true: not drawn
    // (the rig draws it, and casts the shadow in the place of the body's own). A model outside the body's parts: false (drawn as it is)
    // kept: the model of a part the rig keeps (mod.ini keep =), else untouched
    bool take(const Runtime& rt, const DrawModel& dm, const float r[9], const float t[3], uint32_t* kept = nullptr);
    // the posed rigs: each planned body's slot model re-sent to `stage`'s renderer copy, then `add(key, body, first
    // model drawn)`. stageOf(first model) picks the stage its parts would have come from
    void emit(Renderer& renderer, const std::function<const StageData*(const DrawModel&)>& stageOf,
              const std::function<void(const StageData*, uint32_t key, const DrawModel&)>& add);
    // timing (HOTD_RIG_TIMING): nanoseconds spent posing and skinning, frames
    uint64_t ns = 0, frames = 0;
    uint64_t frameCounter_ = 0;                  // fxanim: Runtime::frameCount at plan (the loop attachments' frame)
    std::vector<uint32_t> frameNs;               // (HOTD_RIG_TIMING only: each frame's, for the p99)

private:
    struct Rig {
        std::string mod, file;
        rig::RigModel model;
        std::array<bool, rig::kRoles> keep{};    // the parts whose own models the game draws too (mod.ini keep =)
        std::map<int, rig::Fit> fits;            // per type
        std::map<int, int> clipOfMotion;         // step 2: game motion -> the rig's own clip (mod.ini anim.<motion> = <clip>)
    };
    std::vector<std::unique_ptr<Rig>> rigs_;     // by the active mods' order (rigKey's index; null: not loaded)
    std::map<int, int> rigOfType_;               // type -> rig index
    // creator: the Character Creator characters of a pack's parts (game/packparts.h), rig index kMixRig + n: each draws through the
    // meshes of the characters its parts come from
    struct Mix {
        charmaker::Preset preset;
        std::shared_ptr<const rig::MixedRig> mixed;
        int mesh[rig::kMixSlots] = {-1, -1, -1};   // rig index per mesh
    };
    static constexpr int kMixRig = 1000;
    std::vector<Mix> mixes_;
    const charmaker::Preset* seats_[4] = {};   // (this frame's: their colors)
    std::vector<std::unique_ptr<Rig>> mixRigs_;
    Rig& rigAt(int ri) { return ri >= kMixRig ? *mixRigs_[size_t(ri - kMixRig)] : *rigs_[size_t(ri)]; }
    std::map<int, int> charRig_;                 // rigchars: mod character (game/modchars.h index) -> rig index
    bool fitFor(int ri, int type);               // rigchars: that rig's fit for the type, made when first needed
    // rigfix: the bodies a rig can draw at once (its mesh copies in every stage): a character's 2 (players 1 / 2), else kRigSlots
    int slotsOf(int ri) const { return std::any_of(charRig_.begin(), charRig_.end(), [ri](const auto& c) { return c.second == ri; }) ? std::min(kRigSlots, 2 + charUses(ri)) : kRigSlots; }
    int charUses(int ri) const;                  // creator: the mixed characters that take its mesh
    std::map<int, rig::GameRig> games_;          // type -> its skeleton by role
    const CreatureAnimations* anim_ = nullptr;
    struct Body {
        int type = -1, rig = -1, slot = 0, seat = -1;   // (seat: a mixed character's)
        int meshSlot[rig::kMixSlots] = {0, 0, 0};   // creator: a mixed character's slot per mesh
        int motion = -1, frame = 0;              // the motion playing (+0xD0) and its frame (+0xF4, 0-based)
        bool nodeMode = false;                   // rigfix (item 6): its fit is node by node (take keeps every node)
        rig::GamePose pose;
        const DrawModel* first = nullptr;
        DrawModel firstCopy;
        int parts = 0, flats = 0;                // rigfix: the parts taken, those drawn flat (a flash)
        uint32_t heldDrawn = 0, heldOwn = 0;     // h2car (HOTD_RIG_GUN_TRACE): the held gun's part, its drawn / own model
        std::array<uint32_t, rig::kRoles> woundModel{}, ownModel{};   // per wounded role: the model drawn and the part's own
        uint16_t flatAs = 0xFFFF;
        DrawModel shadow;                        // the first of its shadow's draws (shadow.shadow false: it casts none)
    };
    std::map<uint32_t, Body> bodies_;
    std::set<std::string> said_;                 // the fallbacks said once (rig + reason)
    std::vector<float> mats_, pos_, nrm_;   // (smooth: nrm_ the posed corners' normals)
    std::vector<char> shown_;                    // rigfix: the triangles shown this body (wounds)
    std::set<uint32_t> noRoom_;                  // the kept dead (DrawModel::stays) no slot was left for: not drawn
    std::map<uint32_t, uint32_t> pieces_;        // rigfix: this frame's falling pieces (severed_part_fall task -> owner body)
    std::vector<Xform> xf_;                      // (step 2: the motion's pose, for the body's turn)
    void sayOnce(const std::string& key, const std::string& line);
    void noteOnce(const std::string& key, const std::string& line);   // (expected behavior: an INFO line in mods.log, not a problem)
};

} // namespace hotd::game
