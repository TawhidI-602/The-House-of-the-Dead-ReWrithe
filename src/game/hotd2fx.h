// The HOTD2 Effects mod (docs/modding/hotd2-effects.md; user 2026-12-19, "HOTD1.5": HOTD2's visual behaviours in HOTD1
// as if they came from HOTD2). A built-in code mod (mods\gameplay\hotd2-effects, type = hotd2effects), off by default.
//
//  1. Death sink / dissolve: HOTD2's corpse behaviour (HOTD2RE by GitFist, MIT: notes/agents/enemy.md
//     Enemy_BehCorpse) holds the body 120 frames, sinking 0.04 units a frame into the ground, some kinds fading. Here a
//     dead creature's body (after its death motion, when HOTD1 starts its 40 frames of blinking) is drawn every frame
//     (no blinking), sinks 0.04 a frame and dissolves (a screen-door fade) over the last third of the time; past HOTD1's
//     own removal the last drawn models stay (Corpse Time: HOTD2 120 frames, or Arcade 40).
//  2. Blood pool: HOTD2 starts a pool under the corpse (its corpse state 0, task 0x00407DA0; a 58-frame spread). Here a
//     flat pool (kBloodPoolModel: the game's own blood polygons, palette entry 1023 and the spray's texture, so Blood
//     Color, Custom and Rainbow Blood colour it) grows under the body over 58 frames and goes with the body.
//
//  3. Bleeding (#4): a corpse bleeds 5 bursts of the game's own blood spray (models 7..0x23), 20 frames apart.
//  4. Fade in (#9, off by default): a creature dissolves in over its first 20 frames drawn.
//
// DRAW ONLY: hotd2fxFrame runs after the frame's logic (Runtime::frame, like the Ragdoll / Big Head mods) and changes
// only the frame's draw list and skins. Nothing writes the address space: scores, hit tests, game timing, the random
// numbers and netplay are those of the game without the mod.
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>

namespace hotd {
struct StageData;
}

namespace hotd::game {

class Runtime;

struct Hotd2FxSettings {
    bool on = false;
    bool sink = true;          // "Death Sink": the corpse sinks 0.04 units a frame (HOTD2's Enemy_BehCorpse)
    bool fade = true;          // "Dissolve": the corpse dissolves over the last third of its time
    int corpseFrames = 120;    // "Corpse Time": HOTD2 120 (2 s), Arcade 40 (HOTD1's own blinking time)
    bool pool = true;          // "Blood Pool": a pool under each corpse
    float poolRadius = 6.0f;   // "Pool Size": Small 4, Normal 6, Large 8.5 (world units: a zombie is ~16 high)
    bool bleed = true;         // "Bleeding": a corpse bleeds 5 bursts 20 frames apart (HOTD2's leaping / knife enemies)
    bool fadeIn = false;       // "Fade In": a creature fades in over 20 frames when it first appears (HOTD2's kinds 9 / 0x12)
};
Hotd2FxSettings& hotd2fxSettings();
bool corpseType(int type);   // an enemy whose corpse is drawn on (not the players, the people, the bosses)
// the mod's settings from its values (mod.ini [settings] keys sink / dissolve / time / pool / poolsize, values as the
// Mods page shows them; anything unknown: the default)
void hotd2fxConfigure(bool on, const std::map<std::string, std::string>& values);

// HOTD2's timings, per frame since the corpse began (frame 0: the first frame of HOTD1's corpse blinking)
constexpr float kSinkPerFrame = 0.04f;   // HOTD2RE enemy.md: Enemy_BehCorpse y -= 0.04 each frame
constexpr int kPoolGrowFrames = 58;      // HOTD2RE naomi-graphics.md: the 58-frame pool / ripple sequence
constexpr uint8_t kPoolShade = 0x90;     // the pool drawn at this fade level (darker than the spray: a deep red)
// P39: HOTD2's own pool at HOTD2's brightness: green 53 of 255 (median over its area) at the footage's own camera, 54 over the whole
// NAOMI playthrough (42 .. 74 by the scene). On the arcade models, which light it too, and on the PC models
constexpr uint8_t kPoolShadePc = 0x63;
// the arcade models' level by the Blood Color (0 red, 1 green, 2 blue, 3 purple; -1 rainbow): the game's palette entry is dimmer
// for green and purple; HOTD2's red and green pools are equally bright (55 / 54)
uint8_t hotd2fxPoolShadeLit(int bloodColor);
struct CorpseLook {
    bool drawn = false;       // within the corpse's time (false: not drawn at all any more)
    float sink = 0;           // world units down
    uint8_t dissolve = 0;     // DrawModel::dissolve (0: whole .. 255: gone)
    float pool = 0;           // the pool's radius now (0: none)
};
CorpseLook hotd2fxCorpseLook(const Hotd2FxSettings& s, int64_t frame);
// h2body (user 2026-12-22: "the blood pool doesn look as bubbly as in hotd2"): HOTD2's own pool sequence, played when a pack gives
// the bubbles (id = hotd2-pool-foam). Read from the NAOMI program (spawner 0x0C02DD5A, tasks 0x0C02DB0C / 0x0C02D9F8 / 0x0C02D8A8; the
// same in Hod2.exe: 0x408110, 0x4081A0 / 0x408470 / 0x408590) and seen in the footage (BrotherBatch 25:16):
//   120 frames: the pool grows by a quarter cosine; four lumps of foam draw in from (+-2, +-4) to its middle, each 0.5 its
//   models' size and 0 / 8 / 24 / 16 frames ahead in their 30-frame loop
//   30 frames: whole, one lump of foam 0.3 the size
//   40 frames: it shrinks by the same curve while pool and foam fade out (1/40 a frame)
constexpr int kPoolSpread = 120, kPoolHold = 30, kPoolFade = 40;
constexpr float kOnPoolPull = 1.4f;      // PC models: what lies on the pool, this many units nearer in depth: past its last layer (3 x 0.05 x 8.5; view.cpp)
constexpr float kPoolOwnRadius = 8.5f;   // HOTD2's size: the "Large" pool (its 20-unit picture's blot, as wide as a body is long)
struct PoolFoam { float x = 0, z = 0, scale = 0; int ahead = 0; };   // (HOTD2's space and units about the pool's middle, before the body's turn)
struct PoolLook {
    bool drawn = false;
    float size = 0;    // of its full size
    float alpha = 1;
    int foams = 0;
    PoolFoam foam[4];
};
PoolLook hotd2fxPoolLook(int64_t frame);   // frame: since it began (0..)
// a pool that began well before its body's corpse time stays whole until the body is gone, then fades: the sequence's frame.
// sinceBody: frames since the body was last drawn (negative: it is still there)
int64_t hotd2fxPoolFrame(int64_t sinceStart, int64_t sinceBody);
// h2play (user 2026-12-22: "the blood pooling from hotd2 is missing and when the zombie phases through the floor you can still
// see them"): in HOTD2 (NAOMI footage, BrotherBatch 25:16) the pool comes out from under a body that has just come to rest, the
// body goes down INTO it and nothing of it is seen under the ground. So the pool starts when the body lies still
// (hotd2fxLies) instead of with HOTD1's blinking (~1 s later: the camera had often gone on), HOTD1's black shadow under the
// body goes as the pool comes, and nothing of the corpse is drawn under its floor (DrawModel::clipY)
constexpr float kLyingHigh = 6.0f;       // a body none of whose parts is higher than this over its floor lies
constexpr int kLyingFrames = 4;          // ... for so many frames
constexpr int kShadowFade = 16;          // the shadow gone in so many frames of the pool
bool hotd2fxLies(float lowest, float highest, float floorY);   // its parts' places (their joints) over the floor
// #4 bleeding (HOTD2RE naomi-graphics.md: 5 bursts, 20 frames apart): the frame (0..28: the game's blood burst models
// 7..0x23, one a frame) burst k (0..4) shows at corpse frame `frame`, -1 none
constexpr int kBleedBursts = 5, kBleedApart = 20, kBurstFrames = 29;
int hotd2fxBurstFrame(const Hotd2FxSettings& s, int64_t frame, int k);
// #9 fade-in: the dissolve (255 gone .. 0 whole) of a creature `frame` frames after it first appeared (0 with it off)
constexpr int kFadeInFrames = 20;
uint8_t hotd2fxFadeIn(const Hotd2FxSettings& s, int64_t frame);

// the synthetic blood pool model (as the typewriter's: added to the stage's models at its load). A model pack replaces
// it with id = hotd2-blood-pool
constexpr uint32_t kBloodPoolModel = 0xF2B100D0;
constexpr uint32_t kPoolFoamModel = 0xF2B100D2;   // h2body: the pool's bubbles: a model pack gives them (id = hotd2-pool-foam); nothing without one
// adds the pool to a stage's models (built from the stage's own blood spray model 6, akabushu00a: its texture and its
// palette entry; nothing when the stage lacks it); call before the stage's upload, with the mod on or off
void hotd2fxAddModels(StageData& stage);

class Hotd2Fx;   // the per-runtime state (the bodies seen dying, their corpse frames and last drawn models)
// the mod's frame pass: call once per game frame after the draw list is complete (Runtime::frame). Off: nothing (and
// its state dropped)
void hotd2fxFrame(Runtime& rt);

} // namespace hotd::game
