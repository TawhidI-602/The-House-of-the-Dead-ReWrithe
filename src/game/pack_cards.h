// A mod's chapter cards: pictures and a motion list, played instead of the game's chapter title card (kind 177) while the
// card is up (docs/modding/packs.md "Chapter cards"). Visual only: nothing here reads or changes game state.
//
// <mod>\cards\cards.ini:
//   [cards]      screen = <w>, <h>            the screen the numbers are in (default 640, 480), fitted to the window
//   [chapter.N]  (N = 1..; [chapter.N.japan] for the Japan region, else [chapter.N] is used)
//                <layer> = <picture>.png, <dx>, <dy>    the chapter's picture of a layer, its place moved by dx, dy
//   [motion]     <layer> = <from>, <to>, x, y, sx, sy, a, x, y, sx, sy, a
//                from frame `from` to frame `to` of the card (inclusive): the picture's centre x, y, its size sx, sy (1: as
//                made) and its opacity a, moving evenly from the first five numbers to the last five. A layer may have any
//                number of lines; lines that hold the same frame are drawn each, in the file's order
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace hotd::game::packcards {

struct Move {
    std::string layer;
    int from = 0, to = 0;
    float a[5] = {}, b[5] = {};
};
struct Picture {
    std::string file;   // full path
    float dx = 0, dy = 0;
};
struct Deck {
    float w = 640, h = 480;
    std::map<std::string, std::map<std::string, Picture>> cards;   // "1", "1.japan" -> layer -> picture
    std::vector<Move> moves;
};
struct Quad {
    const Picture* pic = nullptr;
    float x = 0, y = 0, sx = 1, sy = 1, a = 1;   // centre (with the picture's own dx, dy), size, opacity
};

// text = cards.ini's; dir = its folder. Lines it cannot read are reported in errors (when given) and skipped
Deck parse(const std::string& text, const std::string& dir, std::vector<std::string>* errors = nullptr);
// the quads of chapter `chapter` (0-based) at frame `frame` of its card; empty when the deck has no card for it
std::vector<Quad> at(const Deck& deck, int chapter, bool japan, int frame);
bool has(const Deck& deck, int chapter);

// the On mods' deck: the folder of the highest mod with cards\cards.ini ("": none). Read on the first use after a change
void setDir(const std::string& modDir);
const Deck* deck();          // nullptr: none
unsigned generation();       // another number: the deck changed (drop what was loaded from the old one)

}   // namespace hotd::game::packcards
