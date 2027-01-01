// The Character Creator's page (user 12-22, "Build it": one torn Remake panel, the parts at the left, the character in the
// middle, the choices at the right) as data: game/charmaker_page.cpp fills it, game/frontend_creator.cpp draws it in both
// menu styles, and its places (creatorLayout) are plain numbers for the tests. The character list is the same page: the
// characters at the left, their actions at the right
#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace hotd::game {

struct CreatorView {
    using Picture = std::function<const std::vector<uint8_t>*(int& w, int& h)>;   // RGBA; null: not made yet

    // a line of the left list: its name and value, and at its right a picture on the game world (kPicture), the color
    // swatches, a slider or the play arrow
    struct Part {
        enum Kind : int { kText, kPicture, kSwatches, kSlider, kPlay };
        std::string name, value;
        bool rawName = false, rawValue = false;   // (a player's name: never translated)
        Kind kind = kText;
        Picture picture;
        float zoom = 1;   // (the picture nearer, from its top: a whole figure's head and chest)
        int swatch[7] = {-1, -1, -1, -1, -1, -1, -1};   // 0xRRGGBB (-1: the model's own: a check; kRainbow)
        int swatches = 4;
        int bar = 0, barMax = 0, barStep = 1;
        std::function<void(int)> barSet;
        std::function<void()> select, play;
        std::string help;
    };
    std::string title, key;   // (key: another page: from its top)
    std::vector<Part> parts;
    int part = 0;   // the selected one

    // the middle: the character's name under it (a click: typing it), a note over it
    std::string caption, note;
    bool typing = false;
    bool ask = false;   // the bottom buttons are a question's answers
    std::function<void()> rename;

    // the right: tabs (a group, a color's part) or a heading, then photographs, color squares, a list, bars, texts, buttons
    struct Chip {
        std::string name, help;
        bool now = false, off = false;
        std::function<void()> pick;
    };
    std::vector<Chip> chips;
    std::vector<Chip> tabs;   // (a row over the chips: whose bodies)
    std::string heading;
    struct Choice {
        std::string name;
        int color = -1;           // (squares) 0xRRGGBB, kOwn, kCustom, kRainbow
        int own = -1;             // (kOwn: the color the model has by itself; -1 none)
        Picture picture;          // (photographs)
        std::function<void()> pick;
    };
    static constexpr int kOwn = -1, kCustom = -2, kRainbow = -3;
    enum Grid : int { kNone, kPhotos, kSquares, kList };
    Grid grid = kNone;
    std::vector<Choice> choices;
    int now = -1;                 // the current choice
    struct Bar {
        enum Look : int { kPlain, kHue, kSaturation, kBrightness };
        std::string name, value;
        int at = 0, max = 100, step = 5;
        Look look = kPlain;
        float hsv[3] = {0, 0, 0};   // (the color bars: the color now)
        std::function<void(int)> set;
    };
    std::vector<Bar> bars;
    std::vector<std::string> info;
    struct Button {
        std::string label, help, off;   // off: why it does nothing now ("": it does)
        std::function<void()> act;
        int width = 0;            // (the bottom row: units)
    };
    std::vector<Button> side, buttons;
    std::function<void()> back;   // Escape
};

// the page's places in menu units (480 high). classic: the PC style's 640 x 480
struct CreatorLayout {
    int px = 0, py = 0, pw = 0, ph = 0;            // the panel
    int tx = 0, ty = 0, tw = 0, th = 0;            // the title's paper
    int lx = 0, ly = 0, lw = 0, rowH = 46, rows = 7;   // the left list
    int cardX = 0, card = 36;                          // a line's picture
    int div1 = 0, div2 = 0, divY = 0, divH = 0;        // the dividers
    int sx = 0, sy = 0, sw = 0, sh = 0;                // the character
    int captionY = 0, noteY = 0;
    int gx = 0, gy = 0, gw = 0, cols = 3, photoRows = 4;   // the right column
    int nameY = 0, chipY = 0, barX = 0;
    int bx = 0, by = 0, bh = 27;                       // the bottom buttons
    bool promptRow = false;                             // the prompts in a row under the panel (no room for their column)
    static constexpr int kPhotoW = 62, kPhotoH = 72, kStepX = 68, kStepY = 76, kSquare = 28, kSquareStep = 34, kListStep = 34;
    int under() const { return captionY + 3 - (sy + sh); }   // how far under the middle the character is drawn: down to his name, not over it (Dr. Curien's cane)
    float floorY() const { return float(sy + sh) - 0.02f * float(sh) + 3.0f; }   // the middle of the character's shadow
    int squareCols() const { return (gw + kSquareStep - kSquare) / kSquareStep; }
};

inline CreatorLayout creatorLayout(int cw, bool classic)
{
    CreatorLayout l;
    const bool narrow = classic || cw < 740;
    l.promptRow = true;   // (user 2026-12-28: the page in the middle of the screen, the prompts under it)
    l.pw = narrow ? cw - 16 : std::min(cw - 120, 900);
    l.px = narrow ? 8 : (cw - l.pw) / 2;
    l.py = classic ? 50 : 44;
    l.ph = classic ? 386 : 398;
    const int dy = classic ? -4 : 0;
    l.tx = l.px + 28, l.ty = narrow ? 14 : 18, l.tw = 250, l.th = narrow ? 40 : 42;
    l.lx = l.px + 22, l.ly = 72 + dy, l.lw = 184;
    l.cardX = l.px + 164;
    l.div1 = l.px + 210;
    l.cols = l.pw >= 880 ? 4 : 3;
    l.gw = l.cols * CreatorLayout::kStepX - 6;
    l.gx = l.px + l.pw - l.gw - 30;
    l.div2 = l.gx - 10;
    l.divY = 76 + dy, l.divH = 318;
    l.sx = l.div1 + 2, l.sw = l.div2 - l.div1 - 4, l.sy = 74 + dy, l.sh = 316;
    l.captionY = 394 + dy, l.noteY = 62 + dy;
    l.chipY = 68 + dy, l.gy = 90 + dy;
    l.barX = l.gx + l.gw + 11;
    l.nameY = 395 + dy;
    l.bx = l.px + 44, l.by = classic ? 408 : 411;
    if (classic) l.bh = 22;
    return l;
}

// a picture's mark, for the widget that shows it: the menus keep drawn widgets by what they say, and a photograph has no
// words (user 2026-12-27: hovering one could show another part's photograph drawn there before)
inline std::string pictureMark(const std::vector<uint8_t>* p)
{
    if (!p || p->empty()) return "0";
    uint64_t h = 0xCBF29CE484222325ull;
    for (size_t i = 0; i < p->size(); i += 5)   // (5: every channel in turn)
        h = (h ^ (*p)[i]) * 0x100000001B3ull;
    return std::to_string(h | 1);
}

}   // namespace hotd::game
