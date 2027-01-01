// charsel5 (user 2026-12-21: "two franchises and over 60 characters to painfully go through each"): Character Select
// (charSel on screen 16) as franchise tabs (game/charsel_tabs.h: HOTD1, HOTD2, Mods, Custom; the empty ones hidden)
// over a grid of portraits, the focused character's big portrait and notes beside it, and the seats' picks under them.
// A pick goes to the seat that picks now (its chip lit; a click on a chip: that seat), then the next seat picks. Both
// menu styles; PC Mode's own screen (charSel off) is unchanged (frontend_pcmode.cpp).
//   Classic: the PC's pointer (mouse, keys, pad, guns) on the PC art; Q / E (LB / RB) or a click on a tab: the tabs; the
//            wheel or the arrows under the grid: its rows
//   Remake:  the arrows move the focus cell by cell (the rows scroll with it), Q / E the tabs, the rest as its pages
// The focused character (the hand / pointer on a cell; else the seat's pick) is shown big; the screen is built again
// when it changes (csFollowHover). 3-4 players: each seat's own keys / pad step its pick (pcModeSeat, as before).
#include "game/frontend.h"

#include "game/charsel_tabs.h"
#include "game/lang.h"
#include "util/utf8.h"
#include "game/zombieplay.h"
#include "port/game.h"

#include <algorithm>
#include <string>

namespace hotd::game {

namespace {
using Chars = port::Game<port::A>;
constexpr int kSeatColour[4] = {0xD02020, 0x2858E0, 0x20B030, 0xE0C020};   // P1 red, P2 blue, P3 green, P4 yellow
constexpr uint32_t kRLit = 0xFFF2E6, kRText = 0xC4BDB5, kRGold = 0xE0C020, kRGrey = 0xB0A898, kRInkLit = 0xE0261C;
constexpr int kRows = 3;   // the grid's rows on the screen (more: they scroll)
constexpr const char* kPickBackHelp = "Back to PC Mode (Escape)";   // (v150fix B4: the picker's Exit; languages/*.txt)

// the grid's places (menu units): Classic on the PC's 640 x 480, Remake on its page (cw: the screen's width)
struct Grid {
    int x = 0, y = 0, cols = 6, cw = 58, ch = 74, pic = 54;
    int pvx = 0, pvy = 0, pvw = 0;   // the preview column
};
Grid classicGrid()
{
    Grid g;
    g.x = 16, g.y = 92, g.cols = 6, g.cw = 58, g.ch = 58, g.pic = 54;
    g.pvx = 380, g.pvy = 92, g.pvw = 244;
    return g;
}
Grid remakeGrid(int cw, int& px, int& pw)
{
    Grid g;
    pw = std::min(cw - 40, 820), px = (cw - pw) / 2;
    g.pvw = 210, g.pvx = px + pw - g.pvw - 10, g.pvy = 104;
    g.x = px + 16, g.y = 104, g.cw = 62, g.ch = 62, g.pic = 58;
    g.cols = std::max(3, (g.pvx - 10 - g.x) / g.cw);
    g.x += (g.pvx - 10 - g.x - g.cols * g.cw) / 2;   // (centred in its room)
    return g;
}
std::string rowsText(int first, int total)
{
    return lang::fmt("Rows {a}-{b} of {n}", {{"a", std::to_string(first + 1)}, {"b", std::to_string(std::min(total, first + kRows))},
                                             {"n", std::to_string(total)}});
}
} // namespace

std::vector<int> Frontend::csOrder() const
{
    std::vector<int> order = zp::pickOrder();
    for (int i = 0, n = customChars ? customChars() : 0; i < n; ++i)
        if (!customUsable || customUsable(i))   // (a locked Creature character: not offered, as before)
            order.push_back(Chars::kPmCustomFirst + i);
    return order;
}

std::vector<int> Frontend::csTabList(int tab) const
{
    std::vector<int> tabs[charsel::kTabCount];
    charsel::split(csOrder(), tabs);
    if (tab == charsel::kTabHotd2)   // fe2: by type, then chapter (charsel_tabs.h orderByKind); HOTD1 as it was
        charsel::orderByKind(tabs[tab]);
    return tab >= 0 && tab < charsel::kTabCount ? tabs[tab] : std::vector<int>();
}

std::vector<int> Frontend::csTabsShown() const
{
    std::vector<int> tabs[charsel::kTabCount], shown;
    charsel::split(csOrder(), tabs);
    for (int t = 0; t < charsel::kTabCount; ++t)
        if (!tabs[t].empty())
            shown.push_back(t);
    return shown;
}

// ch focused: its tab shown, its row in view
void Frontend::csShow(int ch)
{
    csFocus_ = ch;
    csTab_ = charsel::tabOf(ch);
    csReveal_ = true;   // (the builder scrolls to it: the columns are the style's)
}

// a builder's: the focused character's row in view after csShow (cols: this layout's columns)
void Frontend::csRevealFocus(const std::vector<int>& l, int cols)
{
    if (!csReveal_)
        return;
    csReveal_ = false;
    const auto it = std::find(l.begin(), l.end(), csFocus_);
    if (it == l.end())
        return;
    const int row = int(it - l.begin()) / std::max(1, cols);
    if (row < csScroll_)
        csScroll_ = row;
    else if (row >= csScroll_ + kRows)
        csScroll_ = row - kRows + 1;
}

void Frontend::csSetTab(int tab)
{
    walking_ = false;
    const std::vector<int> l = csTabList(tab);
    if (l.empty())
        return;
    csTab_ = tab;
    csScroll_ = 0;
    const auto it = std::find(l.begin(), l.end(), pcChars[std::clamp(csPickMode() ? pcPick_ : csSeat_, 0, 3)]);   // (the seat's pick when it is in this tab)
    csShow(it != l.end() ? *it : l[0]);
    screenPcMode();
    if (sc_ > 1 && !handShown_)   // (Remake, keys / pad: the focus on that cell)
        csFocusCell(csFocus_);
}

void Frontend::csTabStep(int dir)
{
    const std::vector<int> shown = csTabsShown();
    if (shown.size() < 2)
        return;
    const auto it = std::find(shown.begin(), shown.end(), csTab_);
    const int k = it == shown.end() ? 0 : int(it - shown.begin()), n = int(shown.size());
    if (onCue)
        onCue(28);
    csSetTab(shown[size_t(((k + dir) % n + n) % n)]);
}

void Frontend::csScrollBy(int rows)
{
    const int n = int(csTabList(csTab_).size()), cols = csCols_ > 0 ? csCols_ : 6;
    const int total = (n + cols - 1) / cols, top = std::max(0, total - kRows);
    const int s = std::clamp(csScroll_ + rows, 0, top);
    if (s == csScroll_)
        return;
    csScroll_ = s;
    walking_ = false;
    screenPcMode();
}

// fe2: the grid's scroll bar (rows: the tab's rows; kRows of them show): dragged / clicked to a row
void Frontend::csScrollBar(Widget* parent, int x, int y, int w, int h, int rows)
{
    scrollBar(parent, x, y, w, h, csScroll_, kRows, rows, [this](int first) {
        if (first == csScroll_)
            return;
        csScroll_ = first;
        walking_ = false;
        screenPcMode();
    });
}

// a cell clicked / Enter on it: the seat that picks now takes it; then the next seat picks (after the last: the first
// again; Remake with keys / a pad: the focus on Start)
void Frontend::csPick(int ch)
{
    walking_ = false;
    if (csPickMode()) {   // v150fix (B4): PC Mode's picker: the seat takes it, back to the tombstones
        const int p = std::clamp(pcPick_, 0, 3);
        pcChars[p] = ch;
        if (pcSeats == 4)   // (as pcModeStep: a computer seat is ready with any character)
            pcReady[p] = pcChars[p] != 0 && (pcCpu[p] || pcReady[p]);
        pcPick_ = -1;
        screenPcMode();
        return;
    }
    const int seat = std::clamp(csSeat_, 0, charSelPlayers - 1);
    pcChars[seat] = ch;
    csFocus_ = ch;
    const bool last = seat == charSelPlayers - 1;
    csSeat_ = last ? 0 : seat + 1;
    screenPcMode();
    if (last && sc_ > 1 && !handShown_ && csStart_)
        px_ = csStart_->x + csStart_->w / 2, py_ = csStart_->y + csStart_->h / 2;
}

int Frontend::charSelectSpot(int n, int& x, int& y) const
{
    if (n < 0 && sc_ == 1) {   // (Classic: the first of the three centred lines at the bottom)
        x = cw_ / 2, y = 376 + 9;
        return 0;
    }
    const Widget* at = n < 0 ? csStart_ : nullptr;
    for (const Widget* w = root_ && n >= 0 ? root_->child : nullptr; w && !at; w = w->next)
        if ((w->draw == &Frontend::drawCsCell || w->draw == &Frontend::drawRCsCell) && n-- == 0)
            at = w;
    if (!at)
        return -1;
    x = at->x + at->w / 2, y = at->y + at->h / 2;
    return at == csStart_ ? 0 : at->user;
}

void Frontend::csSeatPick(int seat)
{
    walking_ = false;
    csSeat_ = std::clamp(seat, 0, charSelPlayers - 1);
    csShow(pcChars[csSeat_]);
    screenPcMode();
}

// the end of update(): the hand / pointer on another cell: that character focused (the screen again, its marks again)
void Frontend::csFollowHover()
{
    if (screen_ != 16 || !(charSel || csPickMode()) || !root_)
        return;
    for (Widget* w = root_->child; w; w = w->next)
        if ((w->draw == &Frontend::drawCsCell || w->draw == &Frontend::drawRCsCell) && (w->flags & 0x40000)) {
            if (w->user == csFocus_)
                return;
            csFocus_ = w->user;
            screenPcMode();
            walking_ = true;
            stackReset();
            if (root_)
                hoverWalk(root_);
            walking_ = false;
            return;
        }
}

// Remake: the keyboard / pad's focus on ch's cell
void Frontend::csFocusCell(int ch)
{
    for (Widget* w = root_ ? root_->child : nullptr; w; w = w->next)
        if (w->draw == &Frontend::drawRCsCell && w->user == ch) {
            px_ = w->x + w->w / 2, py_ = w->y + w->h / 2;
            return;
        }
}

// Remake: an arrow on a cell: the cell that way (the rows scroll with the focus); false: not on a cell, or off the
// grid's sides / top / bottom (the page's own nearest-that-way: the preview's seats, Start)
bool Frontend::csNavKey(int dx, int dy)
{
    if (screen_ != 16 || !(charSel || csPickMode()))
        return false;
    Widget* cur = nullptr;
    for (Widget* w = root_ ? root_->child : nullptr; w && !cur; w = w->next)
        if (w->draw == &Frontend::drawRCsCell && px_ >= w->x && px_ < w->x + w->w && py_ >= w->y && py_ < w->y + w->h)
            cur = w;
    if (!cur)
        return false;
    const std::vector<int> l = csTabList(csTab_);
    const auto it = std::find(l.begin(), l.end(), cur->user);
    if (it == l.end())
        return false;
    const int cols = std::max(1, csCols_), n = int(l.size()), k = int(it - l.begin());
    const int col = k % cols, row = k / cols, rows = (n + cols - 1) / cols;
    int t = k;
    if (dx != 0) {
        if (col + dx < 0 || col + dx >= cols || k + dx >= n)
            return false;
        t = k + dx;
    } else {
        if (row + dy < 0 || row + dy >= rows)
            return false;
        t = std::min(n - 1, k + dy * cols);
    }
    remakeCue();
    csShow(l[size_t(t)]);
    screenPcMode();
    csFocusCell(csFocus_);
    return true;
}

// ---- Classic ----

void Frontend::classicCharSel()
{
    screen_ = 16;
    freeTree();
    Widget* root = widgetNew();
    root_ = root;
    setRect(root, 0, 0, 0, 0);
    setImage(root, 0xD2, -1, 0x20000A);   // (the High Scores' plain backdrop: the tombstones belong to PC Mode's cards)
    const Grid g = classicGrid();
    csCols_ = g.cols;
    csStart_ = nullptr;
    Widget* title = widgetNew();
    addChild(root, title);
    setRect(title, 0, 0x10, 0, 0);
    if (csPickMode())
        setLabel(title, 2, 0x10020);   // (v150fix B4: "PC Mode")
    else
        setText(title, "Character Select", 0x10020);
    title->fitW = kWidth - 40;
    // the tabs
    const std::vector<int> shown = csTabsShown();
    if (std::find(shown.begin(), shown.end(), csTab_) == shown.end())
        csTab_ = shown.empty() ? charsel::kTabHotd1 : shown[0];
    const int tw = 140, tx0 = (kWidth - int(shown.size()) * tw) / 2;
    for (size_t i = 0; i < shown.size(); ++i) {
        const int t = shown[i];
        Widget* w = widgetNew();
        addChild(root, w);
        setRect(w, tx0 + int(i) * tw, 0x38, tw, 26);
        setText(w, charsel::tabName(t), 0x20020);
        w->fitW = tw - 8;
        if (t == csTab_)
            w->draw = &Frontend::drawTextLit;   // (the current tab in yellow)
        else
            setHandlers(w, [this, t](Widget&) { csSetTab(t); }, &Frontend::hitRect);
        w->help = "Show this tab's characters (Q / E: the tabs)";
    }
    // the grid
    const std::vector<int> l = csTabList(csTab_);
    const int n = int(l.size()), total = (n + g.cols - 1) / g.cols;
    csRevealFocus(l, g.cols);
    csScroll_ = std::clamp(csScroll_, 0, std::max(0, total - kRows));
    const bool pick = csPickMode();   // v150fix (B4): PC Mode's picker for one seat
    const int seat = pick ? std::clamp(pcPick_, 0, 3) : std::clamp(csSeat_, 0, charSelPlayers - 1);
    const int seatsN = pick ? pcSeats : charSelPlayers;   // (the seats whose picks the cells mark)
    if (csFocus_ <= 0 || std::find(l.begin(), l.end(), csFocus_) == l.end())
        csFocus_ = std::find(l.begin(), l.end(), pcChars[seat]) != l.end() ? pcChars[seat] : (l.empty() ? pcChars[seat] : l[0]);
    for (int k = csScroll_ * g.cols; k < std::min(n, (csScroll_ + kRows) * g.cols); ++k) {
        const int ch = l[size_t(k)], r = k / g.cols - csScroll_, c = k % g.cols;
        Widget* cell = widgetNew();
        addChild(root, cell);
        setRect(cell, g.x + c * g.cw + (g.cw - g.pic) / 2, g.y + r * g.ch, g.pic, g.pic);
        cell->draw = &Frontend::drawCsCell;
        cell->flags |= 0x100;
        cell->user = ch;
        cell->id = int16_t(pcPortraitId(ch, false, seat));
        for (int p = 0; p < seatsN; ++p)
            if (pcChars[p] == ch)
                cell->seed |= 1 << p;   // (the seats that picked it: their colours' marks)
        if (ch == csFocus_)
            cell->seed |= 0x100;
        setHandlers(cell, [this, ch](Widget&) { csPick(ch); }, &Frontend::hitRect);
        cell->help = lang::fmt("Pick this character for player {n}", {{"n", std::to_string(seat + 1)}});
    }
    if (total > kRows) {   // the rows: the arrows (the wheel too) and where the view is
        const int y = g.y + kRows * g.ch + 2;
        Widget* rowsW = widgetNew();
        addChild(root, rowsW);
        setRect(rowsW, g.x, y + 4, g.cols * g.cw, 0);
        setText(rowsW, rowsText(csScroll_, total), 0x20020);   // (v150fix: the page's menu font)
        rowsW->fitW = g.cols * g.cw - 80;
        rowsW->fitFont = true;
        rowsW->raw = true;
        for (int d = 0; d < 2; ++d) {
            Widget* a = widgetNew();
            addChild(root, a);
            setRect(a, g.x, y, g.cols * g.cw, 0);
            setImage(a, d ? 0xD9 : 0xD8, d ? 0xDB : 0xDA, d ? 0x100004 : 0x100002);
            setHandlers(a, [this, d](Widget&) { csScrollBy(d ? kRows : -kRows); }, &Frontend::hitImage);
            a->help = d ? "The next rows" : "The rows before";
        }
        // fe2 (user 2026-12-22: "for the character select add a working scroll bar"): the grid's bar between the grid and
        // the preview (menufb's bar: a click on the track pages there, the thumb drags; the wheel and the arrows as before)
        csScrollBar(root, g.x + g.cols * g.cw + 4, g.y, 6, kRows * g.ch - 4, total);
    }
    // the preview: the focused character big, its name, its notes ("Mod Character", "Plays as G" ...)
    if (csFocus_ > 0) {
        // (v150fix B4, PC Mode's picker: a smaller picture, the group line, then PC Mode's five ratings of the character)
        const int ph = pick ? 96 : 160, ny = pick ? 100 : 166, ty = pick ? 126 : 194;
        Widget* pic = widgetNew();
        addChild(root, pic);
        setRect(pic, g.pvx, g.pvy, g.pvw, ph);
        pic->id = int16_t(pcPortraitId(csFocus_, false, seat));
        pic->draw = &Frontend::drawFitImage;
        pic->flags |= 0x100;
        Widget* nm = widgetNew();
        addChild(root, nm);
        setRect(nm, g.pvx, g.pvy + ny, g.pvw, 0);
        pcNameText(nm, csFocus_, g.pvw);
        const std::vector<std::string> notes = pcExtraNotes(csFocus_, seat);
        int row = 0;   // (h2front: a HOTD2 character has no group line: the next one moves up)
        for (size_t i = 0; i < notes.size() && i < (pick ? 1u : 3u); ++i) {
            if (notes[i].empty())
                continue;
            Widget* t = widgetNew();
            addChild(root, t);
            setRect(t, g.pvx, g.pvy + ty + row++ * 22, g.pvw, 0);
            setText(t, notes[i], i == 0 ? 0x20020 : 0xA0020);   // (the group in yellow, the rest grey)
            if (i == 0)
                t->draw = &Frontend::drawTextLit;
            t->fitW = g.pvw;
            t->fitFont = true;
        }
        if (pick) {
            Widget* panel = widgetNew();
            addChild(root, panel);
            setRect(panel, g.pvx, g.pvy + ty + (row == 0 ? 0 : 26), g.pvw, 0);
            pcRatingRows(panel, csFocus_, 22);
        }
    }
    // the seats (2-4 players): each one's pick; the one that picks now lit, a click: that seat picks
    if (!pick && charSelPlayers > 1) {   // (v150fix B4: the picker is for one seat)
        const int sw = charsel::seatBoxWidth(charSelPlayers), sx0 = (kWidth - charSelPlayers * sw) / 2;   // (launchqa #L2)
        for (int p = 0; p < charSelPlayers; ++p) {
            Widget* f = widgetNew();
            addChild(root, f);
            setRect(f, sx0 + p * sw + 2, 344, sw - 4, 28);
            f->draw = &Frontend::drawFrame;
            f->flags |= 0x100;
            f->user = p == seat ? kSeatColour[p] : (kSeatColour[p] >> 1) & 0x7F7F7F;
            Widget* t = widgetNew();
            addChild(root, t);
            setRect(t, sx0 + p * sw + 2, 344 + 2, sw - 4, 24);   // (v150fix: the menu font's row in the frame)
            const std::string nm = Chars::pm_table(pcChars[p]).name;
            setText(t, "P" + std::to_string(p + 1) + " " + (langOn() ? lang::tr(nm) : nm), 0x20020);   // (v150fix: the page's serif menu font, as the tabs and notes)
            t->raw = true;
            t->fitW = sw - 12;
            t->fitFont = true;
            t->fitLeast = 0.45f;   // (four boxes: "Researcher (woman, 3)" stays in this font, inside its box)
            if (p == seat)
                t->draw = &Frontend::drawTextLit;
            setHandlers(t, [this, p](Widget&) { csSeatPick(p); }, &Frontend::hitRect);
            t->help = p == seat ? lang::fmt("Player {n} picks now", {{"n", std::to_string(p + 1)}})
                                : lang::fmt("Let player {n} pick", {{"n", std::to_string(p + 1)}});
        }
    }
    if (pick) {   // v150fix (B4): PC Mode's picker: Exit back to the tombstones (Escape), the pick unchanged
        Widget* w = widgetNew();
        addChild(root, w);
        setRect(w, 0, 400, 0, 0);
        setLabel(w, 0x24, 0x20020);   // "Exit"
        setHandlers(w, [this](Widget&) { pcPickClose(); }, &Frontend::hitText);
        w->help = kPickBackHelp;
        w->tag = 1;   // (Escape)
        return;
    }
    // Start, Default Characters, Exit (as before)
    for (int i = 0; i < 3; ++i) {
        Widget* w = widgetNew();
        addChild(root, w);
        // (376 / 400 / 424: Exit ends above the help line at 450)
        setRect(w, 0, 376 + i * 24, 0, 0);
        if (i == 1)
            setText(w, "Default Characters", 0x20020);
        else
            setLabel(w, i == 0 ? 0x4F : 0x24, 0x20020);   // "Start" / "Exit"
        setHandlers(w, [this, i](Widget&) {
            walking_ = false;
            if (i == 2)
                screenMainMenu();
            else if (onCharSelectStart)
                onCharSelectStart(i == 1);
        }, &Frontend::hitText);
        if (i == 2)
            w->tag = 1;   // (Escape)
    }
}

// a portrait fitted into the widget (aspect kept, centred; box-averaged), on the Classic canvas
void Frontend::drawFitImage(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    const int iw = spr_.width(w.id), ih = spr_.height(w.id);
    if (iw <= 0 || ih <= 0 || ww <= 0 || hh <= 0)
        return;
    const std::vector<uint8_t>& img = glyphImage(w.id);
    if (img.size() < size_t(iw) * size_t(ih) * 4)
        return;
    const float s = std::min({1.0f, float(ww) / float(iw), float(hh) / float(ih)});
    const int ow = std::max(1, int(float(iw) * s)), oh = std::max(1, int(float(ih) * s));
    x += (ww - ow) / 2, y += (hh - oh) / 2;
    for (int j = 0; j < oh; ++j) {
        const int dy = y + j;
        if (dy < 0 || dy >= kHeight)
            continue;
        const int sy0 = j * ih / oh, sy1 = std::max(sy0 + 1, (j + 1) * ih / oh);
        for (int i = 0; i < ow; ++i) {
            const int dx = x + i;
            if (dx < 0 || dx >= cw_)
                continue;
            const int sx0 = i * iw / ow, sx1 = std::max(sx0 + 1, (i + 1) * iw / ow);
            int sum[3] = {}, a = 0, cnt = 0;
            for (int sy = sy0; sy < sy1; ++sy)
                for (int sx = sx0; sx < sx1; ++sx) {
                    const uint8_t* p = &img[(size_t(sy) * size_t(iw) + size_t(sx)) * 4];
                    for (int c = 0; c < 3; ++c)
                        sum[c] += p[c] * p[3];
                    a += p[3];
                    ++cnt;
                }
            if (a == 0)
                continue;
            uint8_t* d = &(*canvas_)[(size_t(dy) * size_t(cw_) + size_t(dx)) * 4];
            const int cover = a / cnt;
            for (int c = 0; c < 3; ++c)
                d[c] = uint8_t((d[c] * (255 - cover) + (sum[c] / a) * cover) / 255);
            d[3] = 255;
        }
    }
}

// v150fix (coordinator's audit 2026-12-21: empty cells in the grid): a character whose portrait is not made yet (the
// extras' pictures are rendered in the background, pm_portraits.h) shows its name in its cell, up to two lines (split
// before " (": "Researcher" / "(woman, 2)")
static std::vector<std::string> cellNameLines(const std::string& name)
{
    const size_t cut = name.find(" (");
    if (cut == std::string::npos)
        return {name};
    return {name.substr(0, cut), name.substr(cut + 1)};
}

// a grid cell (Classic): a dark square, the portrait fitted, a frame (hovered: yellow; focused: white), the marks of the
// seats that picked it (their colours along the top)
void Frontend::drawCsCell(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    auto put = [&](int i, int j, uint32_t rgb, int a) {
        if (i < 0 || j < 0 || i >= cw_ || j >= kHeight)
            return;
        uint8_t* d = &(*canvas_)[(size_t(j) * size_t(cw_) + size_t(i)) * 4];
        const uint8_t c[3] = {uint8_t(rgb >> 16), uint8_t(rgb >> 8), uint8_t(rgb)};
        for (int k = 0; k < 3; ++k)
            d[k] = uint8_t((d[k] * (255 - a) + c[k] * a) / 255);
        d[3] = 255;
    };
    for (int j = y; j < y + hh; ++j)
        for (int i = x; i < x + ww; ++i)
            put(i, j, 0x0A0808, 150);
    drawFitImage(w);
    if ((w.id <= 0 || spr_.width(w.id) <= 0) && w.user > 0) {   // (v150fix: no portrait yet: the name, cellNameLines)
        const std::vector<std::string> ls = cellNameLines(T(Chars::pm_table(w.user).name));
        const int lh = 12, y0 = y + (hh - int(ls.size()) * lh) / 2;
        for (size_t k = 0; k < ls.size(); ++k) {
            const std::string s = util::utf8Fit(ls[k], "...", [&](const std::string& q) { return cScaledWidth(q, 9.0f) <= ww - 4; });
            cScaledText(s, x + (ww - cScaledWidth(s, 9.0f)) / 2, y0 + int(k) * lh, 9.0f, 0xC8C0B8);
        }
    }
    const bool lit = (w.flags & 0x40000) != 0, focus = (w.seed & 0x100) != 0;
    const uint32_t fc = lit ? 0xF0D020 : focus ? 0xE8E0D8 : 0x605850;
    const int th = lit || focus ? 2 : 1;
    for (int j = y - th; j < y + hh + th; ++j)
        for (int i = x - th; i < x + ww + th; ++i)
            if (j < y || j >= y + hh || i < x || i >= x + ww)
                put(i, j, fc, 255);
    for (int p = 0, k = 0; p < 4; ++p)
        if (w.seed & (1 << p)) {
            for (int j = y + 2; j < y + 9; ++j)
                for (int i = x + 2 + k * 10; i < x + 10 + k * 10; ++i)
                    put(i, j, uint32_t(kSeatColour[p]), 255);
            ++k;
        }
}

// ---- Remake ----

void Frontend::remakeCharSel()
{
    remakePage(16, csPickMode() ? "pcpick" + std::to_string(pcPick_) : "charsel" + std::to_string(charSelPlayers), true);   // (v150fix B4)
    rebuild_ = [this]() { remakeCharSel(); };
    rGrid_ = true;
    int px = 0, pw = 0;
    const Grid g = remakeGrid(cw_, px, pw);
    csCols_ = g.cols;
    const bool pick = csPickMode();   // v150fix (B4): PC Mode's picker for one seat
    const int seat = pick ? std::clamp(pcPick_, 0, 3) : std::clamp(csSeat_, 0, charSelPlayers - 1);
    const int seatsN = pick ? pcSeats : charSelPlayers;   // (the seats whose picks the cells mark)
    Widget* title = rWidget(0, 4, cw_, 44, &Frontend::drawRLabel, pick ? label(2) : std::string("Character Select"));   // (v150fix B4: "PC Mode")
    title->user = int(kRLit), title->seed = 37;
    const int py = 94, ph = 290;
    rPage_[0] = px, rPage_[1] = py, rPage_[2] = pw, rPage_[3] = ph, rPage_[4] = 9;
    // the tabs (Q / E, LB / RB, a click)
    const std::vector<int> shown = csTabsShown();
    if (std::find(shown.begin(), shown.end(), csTab_) == shown.end())
        csTab_ = shown.empty() ? charsel::kTabHotd1 : shown[0];
    const int nt = std::max(1, int(shown.size())), tw = std::min(160, (pw - 40) / nt), tx0 = (cw_ - nt * tw) / 2;
    for (size_t i = 0; i < shown.size(); ++i) {
        const int t = shown[i];
        const bool cur = t == csTab_;
        Widget* w = rWidget(tx0 + int(i) * tw, cur ? 50 - 6 : 50, tw, cur ? 50 : 44, &Frontend::drawRTab, charsel::tabName(t));
        w->user = cur ? 1 : 0, w->seed = 500 + int(i) * 13;
        w->help = "Show this tab's characters (Q / E: the tabs)";
        if (!cur)
            setHandlers(w, [this, t](Widget&) { csSetTab(t); }, &Frontend::hitRect);
        else
            rTabCur_ = int(i);
    }
    remakeTabs_ = shown.size() > 1 ? int(shown.size()) : 0;
    rTabFn_ = [this, shown](int i) {
        if (i >= 0 && i < int(shown.size()))
            csSetTab(shown[size_t(i)]);
    };
    // the grid
    const std::vector<int> l = csTabList(csTab_);
    const int n = int(l.size()), total = (n + g.cols - 1) / g.cols;
    csRevealFocus(l, g.cols);
    csScroll_ = std::clamp(csScroll_, 0, std::max(0, total - kRows));
    if (csFocus_ <= 0 || std::find(l.begin(), l.end(), csFocus_) == l.end())
        csFocus_ = std::find(l.begin(), l.end(), pcChars[seat]) != l.end() ? pcChars[seat] : (l.empty() ? pcChars[seat] : l[0]);
    Widget* home = nullptr;
    for (int k = csScroll_ * g.cols; k < std::min(n, (csScroll_ + kRows) * g.cols); ++k) {
        const int ch = l[size_t(k)], r = k / g.cols - csScroll_, c = k % g.cols;
        Widget* cell = rWidget(g.x + c * g.cw + (g.cw - g.pic) / 2, g.y + r * g.ch, g.pic, g.pic, &Frontend::drawRCsCell);
        cell->user = ch;
        cell->id = int16_t(pcPortraitId(ch, false, seat));
        for (int p = 0; p < seatsN; ++p)
            if (pcChars[p] == ch)
                cell->seed |= 1 << p;
        if (ch == csFocus_)
            cell->seed |= 0x100, home = cell;
        setHandlers(cell, [this, ch](Widget&) { csPick(ch); }, &Frontend::hitRect);
        cell->nav = true;
        cell->help = lang::fmt("Pick this character for player {n}", {{"n", std::to_string(seat + 1)}});
    }
    if (total > kRows) {
        const int y = g.y + kRows * g.ch + 4, gw = g.cols * g.cw;
        Widget* rowsW = rWidget(g.x + 30, y, gw - 60, 26, &Frontend::drawRLabel, rowsText(csScroll_, total));
        rowsW->raw = true;
        rowsW->user = int(kRText), rowsW->seed = 47;
        for (int d = 0; d < 2; ++d) {
            Widget* a = rWidget(d ? g.x + gw - 30 : g.x, y, 30, 26, &Frontend::drawRSide);
            a->user = d;
            a->help = d ? "The next rows" : "The rows before";
            setHandlers(a, [this, d](Widget&) { csScrollBy(d ? kRows : -kRows); }, &Frontend::hitRect);
            a->nav = true;
        }
        csScrollBar(root_, g.x + g.cols * g.cw + 2, g.y, 7, kRows * g.ch - 4, total);   // fe2: the grid's scroll bar (as Classic)
    }
    // the preview (v150fix B4, PC Mode's picker: a smaller picture, the group line, then PC Mode's five ratings)
    if (csFocus_ > 0) {
        const int ph2 = pick ? 100 : 150, ny = pick ? 104 : 154, ty = pick ? 138 : 188;
        Widget* pic = rWidget(g.pvx, g.pvy, g.pvw, ph2, &Frontend::drawRSprite);
        pic->id = int16_t(pcPortraitId(csFocus_, false, seat));
        Widget* nm = rWidget(g.pvx, g.pvy + ny, g.pvw, 32, &Frontend::drawRLabel, Chars::pm_table(csFocus_).name);
        nm->user = int(kRLit), nm->seed = 44;
        nm->fitW = g.pvw - 10;
        const std::vector<std::string> notes = pcExtraNotes(csFocus_, seat);
        int row = 0;   // (h2front: as Classic)
        for (size_t i = 0; i < notes.size() && i < (pick ? 1u : 3u); ++i) {
            if (notes[i].empty())
                continue;
            Widget* t = rWidget(g.pvx, g.pvy + ty + row++ * 24, g.pvw, 24, &Frontend::drawRLabel, notes[i]);
            t->user = int(i == 0 ? kRGold : kRGrey), t->seed = 70 + int(i);
            t->fitW = g.pvw - 10;
        }
        if (pick)
            remakeRatingRows(g.pvx + 4, g.pvy + ty + (row == 0 ? 0 : 26), g.pvw - 8, csFocus_, 22);
    }
    // the seats
    if (!pick && charSelPlayers > 1) {   // (v150fix B4: the picker is for one seat)
        // (the chips left of the prompts column at the bottom right: 4:3's narrow screen kept them apart)
        const int room = cw_ - 170, sw = std::min(170, room / charSelPlayers), sx0 = 20 + (room - charSelPlayers * sw) / 2;
        for (int p = 0; p < charSelPlayers; ++p) {
            Widget* s = rWidget(sx0 + p * sw + 3, py + ph + 6, sw - 6, 28, &Frontend::drawRCsSeat, Chars::pm_table(pcChars[p]).name);
            s->user = kSeatColour[p] | (p == seat ? 0x1000000 : 0);
            s->seed = p;
            setHandlers(s, [this, p](Widget&) { csSeatPick(p); }, &Frontend::hitRect);
            s->nav = true;
            s->help = p == seat ? lang::fmt("Player {n} picks now", {{"n", std::to_string(p + 1)}})
                                : lang::fmt("Let player {n} pick", {{"n", std::to_string(p + 1)}});
        }
    }
    if (pick) {   // v150fix (B4): PC Mode's picker: Exit back to the tombstones (Escape), the pick unchanged
        csStart_ = rStripButton(cw_ / 2 - 60, 426, 120, 26, label(0x24), kPickBackHelp, [this]() { pcPickClose(); }, 300);
        rHome_ = home ? home : csStart_;
        rHelp_[1] = 466;
        remakePrompts(root_, remakeTabs_ > 0, [this]() { pcPickClose(); });
        if (remakeFirstFocus_ && !handShown_)
            px_ = rHome_->x + rHome_->w / 2, py_ = rHome_->y + rHome_->h / 2;
        return;
    }
    // Start, Default Characters, Exit: one row
    const int by = 426;
    csStart_ = rStripButton(cw_ / 2 - 225, by, 120, 26, label(0x4F), "Start the game with these characters", [this]() {
        if (onCharSelectStart)
            onCharSelectStart(false);
    }, 310);
    rStripButton(cw_ / 2 - 95, by, 190, 26, "Default Characters", "Start with the arcade's characters (Rogan / G)", [this]() {
        if (onCharSelectStart)
            onCharSelectStart(true);
    }, 311);
    rStripButton(cw_ / 2 + 105, by, 120, 26, label(0x24), "Back to the main menu (Escape)", [this]() { screenMainMenu(); }, 300);
    rHome_ = home ? home : csStart_;
    rHelp_[1] = 466;
    remakePrompts(root_, remakeTabs_ > 0, [this]() { screenMainMenu(); });
    if (remakeFirstFocus_ && !handShown_)
        px_ = rHome_->x + rHome_->w / 2, py_ = rHome_->y + rHome_->h / 2;
}

// a grid cell (Remake): a dark tile, the portrait fitted, a frame (focus / hand: red and thicker; the focused character
// when the hand is elsewhere: light), the marks of the seats that picked it
void Frontend::drawRCsCell(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    const float S = ps_;
    const bool lit = (w.flags & 0x40000) != 0, focus = (w.seed & 0x100) != 0;
    const uint32_t fc = lit ? tint(kRInkLit) : focus ? kRLit : 0x6A625C;
    const float th = lit ? 3.0f : focus ? 2.0f : 1.0f;
    for (int py = std::max(0, int(float(y) * S)); py < std::min(rph(), int(float(y + hh) * S)); ++py)
        for (int px = std::max(0, int(float(x) * S)); px < std::min(rpw(), int(float(x + ww) * S)); ++px)
            rBlend(px, py, 0x080506, 0.6f);
    const int iw = spr_.width(w.id), ih = spr_.height(w.id);
    if (iw > 0 && ih > 0) {
        const float s = std::min({1.0f, float(ww) / float(iw), float(hh) / float(ih)});
        rImage(glyphImage(w.id), iw, ih, float(x) + (float(ww) - float(iw) * s) / 2, float(y) + (float(hh) - float(ih) * s) / 2,
               float(iw) * s, float(ih) * s, 1.0f);
    }
    if ((w.id <= 0 || iw <= 0) && w.user > 0) {   // (v150fix: no portrait yet: the name, cellNameLines)
        const std::vector<std::string> ls = cellNameLines(T(Chars::pm_table(w.user).name));
        const float size = 10.0f, lh = 12.0f, y0 = float(y) + (float(hh) - float(ls.size()) * lh) / 2.0f;
        const RawText raw(this);
        for (size_t k = 0; k < ls.size(); ++k) {
            const std::string s = util::utf8Fit(ls[k], "...", [&](const std::string& q) { return rTextWidthRaw(q, size) <= float(ww - 6); });
            rText(s, float(x) + (float(ww) - rTextWidthRaw(s, size)) / 2.0f, y0 + float(k) * lh, size, kRText, 0, 0.0f, 13, kTxShadow);
        }
    }
    for (int py = std::max(0, int((float(y) - th) * S)); py < std::min(rph(), int((float(y + hh) + th) * S)); ++py)
        for (int px = std::max(0, int((float(x) - th) * S)); px < std::min(rpw(), int((float(x + ww) + th) * S)); ++px) {
            const float ux = float(px) / S - float(x), uy = float(py) / S - float(y);
            if (ux < 0 || uy < 0 || ux >= float(ww) || uy >= float(hh))
                rBlend(px, py, fc, 0.95f);
        }
    for (int p = 0, k = 0; p < 4; ++p)
        if (w.seed & (1 << p)) {
            const float mx = float(x + 3 + k * 11), my = float(y + 3);
            for (int py = int(my * S); py < int((my + 7) * S); ++py)
                for (int px = int(mx * S); px < int((mx + 9) * S); ++px)
                    rBlend(px, py, uint32_t(kSeatColour[p]), 1.0f);
            ++k;
        }
}

// a seat's chip (Remake): "P<n>" and its pick in a frame of the seat's colour (the seat that picks now: brighter, lit)
void Frontend::drawRCsSeat(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    const float S = ps_;
    const bool now = (w.user & 0x1000000) != 0, lit = (w.flags & 0x40000) != 0;
    const uint32_t c = uint32_t(w.user) & 0xFFFFFF;
    const float edge = now ? 3.0f : 1.5f;
    for (int py = std::max(0, int(float(y) * S)); py < std::min(rph(), int(float(y + hh) * S)); ++py)
        for (int px = std::max(0, int(float(x) * S)); px < std::min(rpw(), int(float(x + ww) * S)); ++px) {
            const float ux = float(px) / S - float(x), uy = float(py) / S - float(y);
            const float d = std::min({ux, uy, float(ww) - ux, float(hh) - uy});
            if (d < edge)
                rBlend(px, py, c, now || lit ? 0.95f : 0.55f);
            else
                rBlend(px, py, now ? c : 0x080506, now ? 0.25f : 0.55f);
        }
    const float t = float(hh) * 0.56f;
    rText("P" + std::to_string(w.seed + 1), float(x + 8), float(y) + (float(hh) - t) / 2, t, now ? kRLit : kRText, 0, 0.05f, w.seed + 5,
          kTxOutline | kTxShadow);
    float nh = t;
    const float room = float(ww - 44);
    if (const float tw = rTextWidth(w.text, nh); tw > room)
        nh *= room / tw;
    rText(w.text, float(x + 36), float(y) + (float(hh) - nh) / 2, nh, now || lit ? kRLit : kRText, 0, 0.05f, w.seed + 9, kTxOutline | kTxShadow);
}

} // namespace hotd::game
