// Custom HUDs (docs/modding.md "Custom HUDs"; user 2026-12-19: "custom huds possible via modding ... locally like most
// games"). A mod's hud\ folder replaces 2D pieces the game draws (the HUD's frames, bullets, torches, RELOAD, labels, the
// cards, the weapon icons of Horde / Survival) with its own PNGs, and hud\hud.ini moves, scales, hides and tints them.
// Visual only: nothing here reads or writes game state, so scores, rounds and online sync cannot change. This file is the
// content side (ids, files, hud.ini, the registry of the active mods); game/hud_mods_draw.cpp is the drawing side.
//
// Ids (the token a PNG's name ends with, after its last '_', lower case; anything before it is free text):
//   s<hex>   an arcade sprite (the game's sprite table 0xA6590: 0x10 is the bullets), drawn by both the arcade models
//            and the PC models (the PC's picture of the same sprite); s00e_player-frame.png
//   p<hex>   a PC sprite (SPR.RBH id), PC models only: the PC's own pieces that have no arcade sprite (its score digits)
//   w<n>     the weapon icon of weapon n in Horde / Survival (the 3D icon is drawn as this picture instead)
//   bar<0-3> the bosses' life bar as a whole instead of its sprites (s105, s0e4 .. s104): 0 the frame, 1 the life left,
//            2 the life lost, 3 the life just lost (1-3 stretched over their part of the inside; h2play)
// Folders: hud\<file>.png (both model sources), hud\arcade\ and hud\pc\ (only that source, before the plain ones).
// hud.ini: [<id>] x y (offset, arcade screen pixels of 496 x 384), scale, hide, tint (#RRGGBB), anchor (center | left |
// right: which window edge the piece sticks to in a wide window). Unknown sections / keys / bad values are recorded
// (Registry::problems) and skipped, never an error.
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace hotd::game::hudmods {

constexpr int kArcade = 0, kPc = 1;   // the model source a picture is for

std::string spriteId(uint32_t arcadeSprite);   // "s00e"
std::string pcSpriteId(int pcSprite);          // "p01a3"
std::string weaponId(int weapon);              // "w2"
std::string barId(int piece);                  // "bar0"
// the id a file stem (name without .png) carries: its token after the last '_' (or the whole stem), lower case;
// "" when that is not an id
std::string idOfStem(const std::string& stem);
// the arcade sprite / PC sprite / weapon an id names (false: not that kind of id)
bool parseSpriteId(const std::string& id, uint32_t& arcadeSprite);
bool parsePcSpriteId(const std::string& id, int& pcSprite);
bool parseWeaponId(const std::string& id, int& weapon);
bool parseBarId(const std::string& id, int& piece);

struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
};

// one element's look from hud.ini
struct Style {
    float dx = 0, dy = 0;       // offset, arcade screen pixels (496 x 384; y down)
    float scale = 1.0f;         // about the middle of the piece's box
    bool hide = false;
    bool tint = false;          // multiply the colors by rgb
    float rgb[3] = {1, 1, 1};
    int anchor = 0;             // 0 as the game places it, 1 the left window edge, 2 the right, 3 the middle
    int recolor = 0;            // 0 auto (player-colored if the original is), 1 player (the seat color: Rainbow Blood's HUD ramp), 2 none,
                                // 3 blood (h2hud: the red share in the Blood Color: the game's setting, the custom color, Rainbow Blood)
    // srclook (2026-12-20): a repeated piece's copies (the bullets, the torches) this many arcade pixels apart along their
    // row, per player side (1P left half: from the leftmost copy rightward; 2P: from the rightmost leftward); 0: as placed
    float spacing = 0;
    // launchqa (QA 12-22 #L3): a dark edge this many of the picture's own pixels wide round its ink (0: none), laid under
    // the picture when it loads: thin white letters (HOTD2's results words over HOTD1's white-coated researchers) stay readable
    int outline = 0;
    // h2play (bar0): the frame's size on the screen (arcade pixels, 0: the sprite's box) and its inside: left, top, right, bottom
    // in the frame picture's own pixels
    float size[2] = {0, 0}, inset[4] = {0, 0, 0, 0};
    bool any() const
    {
        return dx != 0 || dy != 0 || scale != 1.0f || hide || tint || anchor != 0 || recolor != 0 || spacing != 0 || outline != 0 || size[0] != 0 || inset[2] != 0;
    }
};

struct IniResult {
    std::map<std::string, Style> styles;   // by id
    std::vector<std::string> problems;     // one text per unknown section / key or bad value, with its line
};
IniResult parseIni(const std::string& text);

// what the active mods say about one id: the first mod (highest priority) with a picture gives it, the first with a
// hud.ini section for it the style; image null: the original's art, drawn with the style
struct Element {
    std::shared_ptr<const Image> image;
    std::shared_ptr<const Image> mask;   // <label>_<id>.mask.png: white = the player-colored pixels (else the whole picture is)
    // hud\\blood-default\\ and hud\\blood-optional\\ (same file names): a recolor = blood piece's own picture for a pack's Player Blood choice
    // (game/pack_blood.h); without one the picture is painted (bloodPaint)
    std::shared_ptr<const Image> blood[2];
    Style style;
    std::string mod;   // the mod whose picture / style this is (messages)
};

class Registry {
public:
    struct Source { std::string name, dir; int targets = 3; };   // a mod: its name, folder, mod.ini models = (bit 0 PC, bit 1 arcade)
    // the mods, highest priority first: scans each dir\hud
    void load(const std::vector<Source>& mods);
    bool any() const { return !arcade_.empty() || !pc_.empty(); }
    // the element of `id` for a model source (kArcade / kPc), null when no mod has anything for it
    const Element* find(int model, const std::string& id) const;
    // grows each load (the drawing side drops what it built from the old pictures)
    uint64_t version() const { return version_; }
    // every element of a model source, by id (the drawing side walks the PC sprites' p<hex> ones)
    const std::map<std::string, Element>& all(int model) const { return model == kPc ? pc_ : arcade_; }
    const std::vector<std::string>& problems() const { return problems_; }
    size_t elementCount() const { return arcade_.size() + pc_.size(); }

private:
    std::map<std::string, Element> arcade_, pc_;
    std::vector<std::string> problems_;
    uint64_t version_ = 0;
};

// srclook: Style::spacing laid out. Per placed copy (its place, arcade pixels, and its style's spacing; 0 = not spaced)
// the x shift that puts it `spacing` from its neighbour: copies of one spacing on one row (the same y) and one player side
// (x < 248: 1P, counted from the leftmost copy rightward; else 2P, from the rightmost leftward) keep the first one's place
// (w, its box's width: a row's pieces of two sizes, the lamps and one going out, share the edge toward the middle)
struct SpacedCopy { float x = 0, y = 0, spacing = 0, w = 0; };
std::vector<float> spacingShifts(const std::vector<SpacedCopy>& copies);

// h2play: the life bar's "just lost" part (bar3), 0..1 of the whole: it follows the life left down at a thousandth of the bar
// a frame, as HOTD2's gold does (NAOMI footage 27:08: 650 pixels of bar, 0.65 a frame), and jumps up with it
float barRecent(float recent, float life, int frames);

// h2hud (recolor = blood): each pixel's red share (red over its larger other channel) laid on rgb (0..1; red 1,0,0 leaves
// the picture as it is), the rest of the pixel kept: Rainbow Blood's hit-mark recolor (Hud::rainbow2D) with one color.
// The HUD's shader does the same on the GPU (game/hud.cpp kFs, uTint.a 2); this is its CPU twin (the 4P seats, tests)
// a piece's scale: CONTINUE? with two to four players (0x113, 21 cells wide) never so large that it reaches its digit, 22
// cells from its start, or the neighbour's (HOTD2's own size did)
inline float scaleOf(const Style& st, uint32_t sprite) { return sprite == 0x113 && st.scale > 1.0f ? 1.0f : st.scale > 0.01f ? st.scale : 0.01f; }
void bloodRecolor(uint8_t* rgba, size_t pixels, const float rgb[3]);
// packblood (Player Blood): the picture's red parts painted in `rgb`: the color is their typical tone, each pixel keeps
// its ratio to it (the shading), past full color the lighter ones go toward white instead of clipping; grey and other colors stay.
// HOTD2's dark red marks (typical 102) painted #660000 come out as they are
void bloodPaint(uint8_t* rgba, size_t pixels, uint32_t rgb);

// a picture as w x h pixels (area averaged), empty for a bad input; and the colors multiplied by a style's tint
std::vector<uint8_t> resample(const Image& in, int w, int h);
void tintRgba(std::vector<uint8_t>& rgba, const Style& s);
// launchqa (#L3): Style::outline laid out: every pixel within `px` pixels of ink gets black under it, as opaque as the
// most opaque ink that near (so the edge fades as the picture's own edge does); the picture's size is kept
Image outlined(const Image& in, int px);

// the process's registry; sync() rebuilds it when the active mods changed (assets/mods.h texturePacks().generation())
Registry& registry();
void sync();

// one arcade 2D sprite of the game's table as its own picture (the export's pixels); false: none, or err
bool arcadeSpritePicture(const std::string& regions, uint32_t sprite, int& w, int& h, std::vector<uint8_t>& rgba, std::string& err);

// hotd --export-all: every 2D sprite of the player's own files as <folder>/<arcade|pc>/<label>_<id>.png (the id a mod needs); one
// tab-separated row each into `index`. models 0 arcade (regions: the extracted ROM folder), 1 PC. Returns the count, -1 + err
int exportHudSprites(const std::string& folder, int models, const std::string& regions, const std::string& pcDir,
                     std::vector<std::string>& index, std::string& err);

} // namespace hotd::game::hudmods
