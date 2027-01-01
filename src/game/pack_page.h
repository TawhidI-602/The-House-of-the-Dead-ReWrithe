// A mod pack's own options page (user 12-22 "the mod pack and options need rework", Layout A, 12-23): the pack's parts
// at the left, the chosen part's options and a live preview at the right. This file is what the page shows and changes
// (game/frontend_pack.cpp draws it); any pack: pack.ini [part.<name>] sections group its members, else one line each.
#pragma once

#include "assets/mods.h"
#include "game/cosmods.h"
#include "game/launcher.h"

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace hotd::game {

struct PackView {
    std::string key;                     // another key: the lists start at their top
    std::string title, heading, about;
    bool packOn = true;
    std::function<void()> toggle, reset, back;
    std::function<void()> allOn, allOff;   // every part of this pack on / off at once (the pack's own switch is toggle)
    struct Part {
        std::string name, state;         // state: "On" / "Off" / "Custom"
        bool raw = false;                // (a mod's own words: not translated)
    };
    std::vector<Part> parts;
    int part = 0;
    std::function<void(int)> select;
    struct Row {
        std::string label, help;
        bool rawLabel = false;
        std::vector<std::string> options;
        std::vector<int> colors;      // the options as color squares (CreatorView's colors); empty: words
        int now = 0;
        std::function<void(int)> pick;
        std::string preview, image;   // this row's own example picture (the focused / last picked row shows)
        bool blank = false;           // its own picture is off: none, not another row's
    };
    std::vector<Row> rows;
    // Blood with a Custom pick: the color editor of one of the two (which: the row whose Custom was picked last)
    bool color = false;
    std::string colorLabel;
    uint32_t rgb = 0;
    bool rainbow = false;
    bool barsOnly = false;               // (the row above has the squares)
    std::function<void(uint32_t)> setRgb;
    std::function<void(bool)> setRainbow;
    // the live preview: a Gallery entry's key ("": none); the Blood part's picks, for the preview's blood
    int demo = -1;                       // the example is the game itself (game/effect_demo.h's scene); -1: a model or a picture
    // the page's corner: Pack Off | On (toggle), or a choice of the page's own (the Effects page: the example's look)
    struct Corner { std::string label; std::vector<std::string> options; int now = 0; std::function<void(int)> pick; } corner;
    bool demoHotd2Fx = true;             // (with demoBase: the player's own HOTD2 Effects switch, not what an add-on turns on)
    bool demoBase = true;                // (demo: HOTD1 as it is; false: with the add-ons that are on)
    std::string resetLabel;              // ("": Reset Pack)
    std::string preview;                 // (game/pack_preview.h's names)
    std::string image;                   // a picture file instead (a member without a model)
    std::function<void(int)> focusRow;   // the row under the pointer or the focus: its picture
    bool showBlood = false;
    uint32_t creatureRgb = 0, playerRgb = 0;
    int playerChoice = 0;
    bool playerRainbow = false;
    RainbowBloodSettings rainbowBlood;   // the pack's Rainbow (its blood on: the example's blood cycles as in play)
};

// HOTD1's own picture in place of a mod's `file`, for a part that is Off: "hotd1:<sprite>" (the game's sprite the file replaces,
// <label>_s<hex>.png), "hotd1:card" (a chapter card), "hotd1:sight" (a crosshair); "": none. Drawn by Frontend::hotd1Picture
std::string hotd1Picture(const std::string& file);

struct PackPageState {
    std::string pack;                    // the open pack's id ("": closed)
    int part = 0;
    int row = -1;                        // the row whose picture shows (-1: the part's)
    int colorBlood = 0;                  // the blood whose color editor shows
    int look = 0;                        // the Effects page's example: 0 HOTD1, 1 HOTD2 (the add-on)
    std::map<std::string, uint32_t> custom;   // the Effects page's own colors, a setting each: kept while another square is picked
};

PackView packPageView(LaunchConfig& c, const std::vector<ModPack>& mods, PackPageState& s, std::function<void()> changed);

// a pack's member switched on / off (modsoff= / mods=, as the Mods page saves it)
bool packMemberOn(const LaunchConfig& c, const std::vector<ModPack>& mods, const std::string& id);
void packMemberSet(LaunchConfig& c, const std::string& id, bool on);

} // namespace hotd::game
