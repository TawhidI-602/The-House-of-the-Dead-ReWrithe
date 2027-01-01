// HOTD1 prototype add-on: the pack "hotd1-prototype" built from the player's dump: an ordinary mod pack with one member
// (one switch) per item, in the engine's HUD and chapter card formats. Built beside the old pack and swapped in only
// when all of it is well. Our own code.
#pragma once

#include "addon/hotdp/source.h"
#include "addon/hotdp/sprites.h"

#include <functional>
#include <string>
#include <vector>

namespace hotd::hotdp {

inline constexpr const char* kPackFolder = "hotd1-prototype";
inline constexpr int kImporterVersion = 6;

// done of total members, the member being built; false cancels
using Progress = std::function<bool(int, int, const std::string&)>;

enum class Result { Ok, Cancelled, Failed };

// one picture of a member: a prototype sprite (or `under` with `sprite` laid on it, their top left corners together) put
// in the middle of a clear canvas, in the place of the final game's sprite of box boxW x boxH
struct Piece {
    const char* member;
    const char* file;      // under the member's folder
    uint32_t sprite;       // the prototype's
    uint32_t under;        // another of the prototype's laid under it (0: none)
    int boxW, boxH;        // the box it is drawn in (the game's sprite), 0: none (canvas = fixedW x fixedH)
    int fixedW, fixedH;    // a canvas of this size (menu pictures), 0: the box's shape
    int top;               // on a fixed canvas: the picture's top (-1: in the middle)
    int theAgain = 0;      // the title logo: its first word a second time, this far to the right (0: as the prototype has it)
};
const std::vector<Piece>& pieces();
// the canvas of a piece for a picture of w x h: at least the box, the box's shape (within a pixel), the picture unscaled.
// `scale`: what hud.ini has to say so that the picture's pixels are the screen's (the arcade's 496 x 384)
void canvasSize(const Piece& p, int w, int h, int& cw, int& ch, double& scale);
// the finished picture; false: a sprite cannot be read
bool render(const Regions& r, const Piece& p, Picture& out, uint32_t table = kSpriteTable, uint32_t count = kSpriteCount);

// `packsDir`: the player's mods\packs (UTF-8). A pack of this name that the importer did not make is left as it is.
Result buildPack(const Regions& r, const std::string& packsDir, const Progress& progress, std::string& err,
                 uint32_t table = kSpriteTable, uint32_t count = kSpriteCount);

enum class PackState { None, Current, Outdated, Foreign };
PackState packState(const std::string& packsDir);
bool removePack(const std::string& packsDir, std::string& err);

} // namespace hotd::hotdp
