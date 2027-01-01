// Scripted scenes (recap, 2026-12-20; docs/modding/scenes.md): a mod's own real-time cut-scene, played from a scene.ini
// in its folder. This file is the FORMAT only: the parser and the pure evaluation (curves, cameras, the environment,
// what is shown at a frame). Nothing here draws, plays sound or reads game state: game/scene_player.h does that.
//
// A scene is static glTF scenery pieces, camera segments (Hermite curves for the position, the target, the roll and
// the field of view), actors (a rigged glTF and one of its clips, or one of the game's own bodies and motions by
// name, placed with a transform over a frame range; each with an optional stand-in from the game's own bodies for
// when its rig is not wanted), environment keys (fog, the light's color, intensity and direction, black-outs), timed
// sounds and timed pictures / captions. Times are frames at the scene's rate (60 a second unless `rate =` says so);
// places are the game's space (x right, y up, z forward, left-handed).
#pragma once

#include "assets/mods.h"

#include <array>
#include <string>
#include <vector>

namespace hotd::scene {

// one key of a curve: at `time` (frames since the segment's own zero) the value, its slope leaving the key (`out`) and
// arriving at it (`in`), both in value per frame
struct Key { float time = 0, value = 0, out = 0, in = 0; };
// cubic Hermite between the keys (the slopes scaled by the keys' distance in time); before the first key its value,
// after the last the last value. An empty curve gives `fallback`
float evalCurve(const std::vector<Key>& keys, float time, float fallback = 0.0f);

using V3 = std::array<float, 3>;

struct Piece {                 // [piece]: static scenery
    std::string file;          // glTF / GLB inside the mod's folder (absolute after parsing)
    int from = 0, to = -1;     // shown on these frames (to -1: to the end)
    V3 offset{0, 0, 0}, rotation{0, 0, 0}, scale{1, 1, 1};   // as a model pack's [model] (scale, rotate x-y-z degrees, move)
    bool sky = false;          // sky = on: a backdrop, drawn first round the camera (its place follows the eye), behind everything
    bool follow = false;       // sky = follow: round the camera too, but drawn as scenery (its textures repeat; lit and fogged)
    int line = 0;
};

enum Channel { kPosX, kPosY, kPosZ, kTgtX, kTgtY, kTgtZ, kRoll, kFov, kChannels };
struct CameraSeg {             // [camera]: one segment, active on frames [from, to]
    int from = 0, to = 0;
    float start = 0;           // the curves' time at `from` (curve time = start + frame - from)
    std::array<std::vector<Key>, kChannels> curves;   // roll in degrees, fov in degrees (vertical); empty: 0 / the scene's
    int line = 0;
};

struct Actor {                 // [actor]
    std::string name;
    std::string rig;           // rigged glTF / GLB (absolute); "" none: the stand-in only
    std::string clip;          // the rig's clip by name, or "#<n>" its index; "" the first clip, none: the bind pose
    float clipStart = 0, clipSpeed = 1;   // seconds into the clip at `from`, its speed
    bool loop = true;
    int from = 0, to = -1;
    V3 pos{0, 0, 0}, rotation{0, 0, 0};   // degrees (x, then y, then z); the rig's glTF space turned into the game's
    float scale = 1;
    std::vector<ModAttach> attach;   // attach = <bone>, <file>: an unskinned model hung on that bone (as a rig mod's attach.<bone>)
    bool gameSpace = false;    // space = game: the file's points are the game's space (else glTF's, right-handed: x mirrored)
    // optional path: frame, x, y, z (linear between the keys; replaces pos while the keys run)
    struct Move { int frame; V3 pos; };
    std::vector<Move> moves;
    // the stand-in (the game's own body): the body's developers' name ("BO_...") or a type number, its motion ("MO_..."
    // or a number), speed (motion frames per scene frame), placement against the actor's
    std::string standIn, standInMotion;
    float standInSpeed = 1, standInScale = 1;
    V3 standInOffset{0, 0, 0}, standInRotation{0, 0, 0};
    bool standInLoop = true;
    int line = 0;
};

struct FogKey { int frame; V3 color; float nearZ, farZ; };          // color 0..1
struct LightKey { int frame; V3 color; float intensity; };          // color 0..1
struct LightDirKey { int frame; float pitch, yaw; };                // degrees
struct Black { int from, to; };

struct Sound {                 // [sound]
    std::string file;          // WAV / OGG / MP3 (absolute)
    int at = 0;
    float volume = 1;
    bool music = false;        // the music channel (one at a time, the Music volume) instead of a sound
    int line = 0;
};
struct Picture {               // [picture] / [caption]
    std::string file;          // PNG (absolute); "" a caption
    std::string text;          // a caption's text
    int from = 0, to = -1;
    std::array<float, 4> rect{0, 0, 640, 480};   // x, y, w, h on a 640 x 480 screen (a caption: its box)
    int fade = 0;              // frames of fade in and out
    int line = 0;
};

struct Script {
    std::string dir;           // the mod's folder
    std::string name;
    float rate = 60;           // frames a second
    int length = 0;            // frames (0: the last thing's end)
    float fov = 41.1f, nearZ = 0.8f, farZ = 8000.0f;   // degrees (vertical); the camera's planes
    float ambient = 0.3f, diffuse = 1.0f;              // light: ambient = color x intensity x ambient; diffuse the same
    V3 clear{0, 0, 0};
    bool clearFog = true;      // clear = fog (the default): the empty picture in the fog's colour; clear = r, g, b: that colour
    bool intro = false;        // offered as an intro / the menu's background (docs/modding/scenes.md)
    bool menuFilter = true;    // menu_filter = off: behind the menu its models in their own colors (no fog, white light)
    std::string captionFont;   // caption_font = <TTF / OTF / TTC>: the captions in it (then a subtitle font mod's, the game's)
    float captionSize = 20;    // caption_size = <em, in 480-line screen units>
    float captionSpacing = 0;  // caption_spacing = <extra space after each letter, a share of the em>
    bool captionBold = false;  // caption_bold = on: the letters thickened (a font drawn bold by its program)
    std::string rigsWith;      // rigs_with = <mod id>: the actors' rigs only while that mod is On (else their stand-ins)
    std::vector<Piece> pieces;
    std::vector<CameraSeg> cameras;
    std::vector<Actor> actors;
    std::vector<FogKey> fog;
    std::vector<LightKey> light;
    std::vector<LightDirKey> lightDir;
    std::vector<LightKey> actorLight;        // actor_light / actor_light_dir: the actors' own (none: the scene's)
    std::vector<LightDirKey> actorLightDir;
    std::vector<Black> black;
    std::vector<Sound> sounds;
    std::vector<Picture> pictures;
    std::vector<std::string> problems;   // "line N: ..." (each left out; parse still succeeds when anything is left)
};

// scene.ini text -> script (dir: the mod's folder, file names inside it). False: nothing playable (no camera)
bool parse(const std::string& text, const std::string& dir, Script& out);
bool load(const std::string& modDir, Script& out);   // <modDir>/scene.ini

// ---- evaluation at a frame (a float: between frames) ----
struct View {
    V3 pos{0, 0, 0}, right{1, 0, 0}, up{0, 1, 0}, fwd{0, 0, 1};   // the eye and its axes (game space)
    float fovDeg = 41.1f;
    bool valid = false;        // a segment covers the frame
};
View cameraAt(const Script& s, float frame);
// the eye's axes from a place, a target and a roll (degrees; positive turns the picture clockwise)
void lookAt(const V3& pos, const V3& target, float rollDeg, View& v);

struct Environment {
    bool fog = false;
    V3 fogColor{0, 0, 0};
    float fogNear = 0, fogFar = 1;
    V3 ambient{1, 1, 1}, diffuse{0, 0, 0};   // light colors (already x intensity x the scene's shares)
    V3 lightDir{0, -1, 0};                   // the direction the light travels (unit)
    V3 actorAmbient{1, 1, 1}, actorDiffuse{0, 0, 0}, actorLightDir{0, -1, 0};   // the actors' (the scene's when not keyed)
    bool black = false;
};
Environment environmentAt(const Script& s, int frame);
int length(const Script& s);   // frames
// ---- behind the menu (user 2026-12-23: as the HOTD1 intro there: no flashes, no texts, no color filter) ----
bool shownAt(const Script& s, int frame);   // the frame has a picture: a camera covers it and it is not blacked out
int shotAt(const Script& s, int frame);     // the camera segment of the frame (-1 none): another one is a cut
void plainLook(Environment& e);             // no fog, each light white at its strongest channel, ambient + diffuse at most 1

} // namespace hotd::scene
