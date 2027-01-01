// The pack page's example pictures of the parts without a model (game/pack_page.h): a corner of the HUD with the lamps and
// the bullets, the GAME OVER screen, the title logo, a whole chapter card, a subtitle, the crosshairs. Each is put together
// from a mod's own files as the game would draw them, or from HOTD1's own pictures while that mod is Off.
#pragma once

#include "assets/mods.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace hotd::game::packscene {

enum Kind { kNone, kHud, kGameOver, kTitle, kCard, kSubtitle, kSights };

struct Picture {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
};
// HOTD1's own art: an arcade sprite (0xA6590's number), a 1998 PC sprite (SPR.RBH's), its crosshair; false: not there
struct Hotd1Art {
    std::function<bool(uint32_t sprite, Picture&)> arcade;
    std::function<bool(int sprite, Picture&)> pc;
    std::function<bool(Picture&)> sight;
    std::function<bool(bool line, Picture&)> subtitled;   // a cut-scene's picture with the game's own line, or without (preview_art.h kPreviewSubs)
};

// what a member is shown as; kNone: something else (its own picture, a model)
Kind kindOf(const ModPack& m);
// the name a page row carries: "scene:<kind>:<the mod's folder>", an empty folder: HOTD1's
std::string name(Kind k, const std::string& modDir);
// puts it together; false: not a scene's name, or its pictures cannot be read
bool compose(const std::string& name, const Hotd1Art& art, Picture& out);

} // namespace hotd::game::packscene
