// setsplit (user 2026-12-20: "I like what you did with the mod UI; can you clean up the general menu settings UI like that"):
// the Options tabs (Game in the Remake style, Video, Audio, Controls, Gameplay, System) and their sub-pages (Keys & Buttons,
// a Controller page, Light Guns, Mixed Models, Advanced, Language, Typing of the Dead 0 ...) as a list and a panel, in both
// menu styles, like the Mods page (frontend_mods.cpp). The list (left): one line per setting, its name and its value (a
// switch's check / handprint), under a small header where its group (Extra::section) starts. The panel (right): the selected
// setting (the list's row under the focus or the pointer; a new page: its first row): its name, its value's controls (each
// choice, a bar, On / Off, the action of a row that opens a page), the reason it is grey, its comparison pictures (the same
// "<kind>_<choice>" pictures as before) and its description, wrapped and readable. Every row's keys and clicks are the ones
// it had: Remake: Up / Down, Left / Right its value, Enter / A / a click its dropdown or its step; Classic: a click steps, a
// right-click its list, the wheel scrolls. The panel's controls are the mouse's / a light gun's (the keys use the row).
// docs/menu_remake.md "Settings pages"
#include "game/frontend.h"

#include "util/png_read.h"
#include "util/utf8.h"

#include <algorithm>
#include <cmath>

namespace hotd::game {

namespace {
// the Remake style's colours (frontend_remake.cpp)
constexpr uint32_t kRowText = 0xC4BDB5, kRowLit = 0xFFF2E6, kRowOff = 0x6A625C, kNote = 0xB5ADA5, kTag = 0x8E867E;
constexpr float kPromptCapW = 30.0f, kPromptGap = 9.0f;
constexpr int kPromptMargin = 18;
// the Classic style's (the PC font's white, its hover yellow, a dark red)
constexpr uint32_t kCText = 0xD8D0C8, kCLit = 0xF0D048, kCOff = 0x707070, kCNote = 0x9A938C, kCWarn = 0xE04838, kCHead = 0xD04838;

void cFill(std::vector<uint8_t>& c, int cw, int x, int y, int w, int h, uint32_t rgb, float a)
{
    for (int py = std::max(0, y); py < std::min(480, y + h); ++py)
        for (int px = std::max(0, x); px < std::min(cw, x + w); ++px) {
            uint8_t* d = &c[(size_t(py) * size_t(cw) + size_t(px)) * 4];
            const int s[3] = {int((rgb >> 16) & 255), int((rgb >> 8) & 255), int(rgb & 255)};
            for (int q = 0; q < 3; ++q)
                d[q] = uint8_t(float(d[q]) + (float(s[q]) - float(d[q])) * a);
            d[3] = 255;
        }
}

bool onOffValue(const std::string& v) { return v == "On" || v == "Off"; }

// a row's lines on the list: its row index, or a header (-1, its group)
struct Line {
    int row;
    std::string head;
};
std::vector<Line> listLines(const std::vector<Frontend::Extra>& rows)
{
    std::vector<Line> l;
    std::string prev;
    for (int i = 0; i < int(rows.size()); ++i) {
        const std::string& s = rows[size_t(i)].section;
        if (!s.empty() && s != prev)
            l.push_back({-1, s});
        prev = s;
        l.push_back({i, std::string()});
    }
    return l;
}

// the value without a sub-page's " >" (the action's name)
std::string actionName(std::string v)
{
    if (v.size() > 1 && v.back() == '>') {
        v.pop_back();
        while (!v.empty() && v.back() == ' ') v.pop_back();
    }
    return v;
}
} // namespace

bool Frontend::setSplit(const std::string& title, int current) const
{
    if (title == kRangeTitle)   // (the Firing Range: its own page)
        return false;
    if (current == 0)   // the Remake Options' Game tab
        return true;
    if (current > 0)   // a category's page (Mods: its own split, modsSplit, first); not a page left with a category's tab
        return size_t(current - 1) < tabs.size() && tabs[size_t(current - 1)] == title;
    static const char* const kSub[] = {"Keys & Buttons", "CRT Filter", "Light Guns", "Wii Remotes", "Mixed Models", "Advanced",
                                       "Typing of the Dead 0", "Typing Statistics", "Mutators", "Word Packs", "Language",
                                       "Fullscreen Resolution", "Window Size", "Steam"};
    for (const char* s : kSub)
        if (title == s)
            return true;
    return title.rfind("Controller: Player ", 0) == 0 || title.rfind("Wii Remote: Player ", 0) == 0;
}

int Frontend::setFirstRow(const std::vector<Extra>& rows) const
{
    for (int i = 0; i < int(rows.size()); ++i)
        if (!rows[size_t(i)].note && !rows[size_t(i)].name.empty())
            return i;
    return -1;
}

void Frontend::setFollow()
{
    if (!root_ || !setRows_ || rSplitX_ <= 0 || ddOpen() || cdOpen())
        return;
    for (Widget* w = root_->child; w; w = w->next)
        if ((w->draw == &Frontend::drawRSetRow || w->draw == &Frontend::drawCSetRow) && px_ >= w->x && px_ < w->x + w->w && py_ >= w->y &&
            py_ < w->y + w->h) {
            if (w->id < 0 || w->id == setSel_)
                return;
            setSel_ = w->id;
            walking_ = false;
            if (sc_ > 1 && rebuild_) {
                const auto f = rebuild_;
                f();
            } else if (sc_ <= 1)
                screenExtras();
            return;
        }
}

// ---- Remake ----
void Frontend::remakeSetSplit(const std::string& title, std::vector<Extra>* rows, int current, std::function<void()> back)
{
    const int screen = current == 0 ? 2 : 100;
    remakeBegin(screen, "set|" + title);
    rPreviewRow_.clear();
    rPrvRows_.clear();
    rRowWidgets_.clear();
    if (remakeFirstFocus_)
        remakeScroll_ = 0;
    rebuild_ = [this, title, rows, current, back]() { remakeSettings(title, rows, current, back); };
    root_->user = 1;
    const int n = int(rows->size());
    if (setSelKey_ != remakeKey_ || setRows_ != rows || remakeFirstFocus_)
        setSel_ = -1, setSelKey_ = remakeKey_;
    setRows_ = rows;
    if (!setSelName.empty()) {   // (--frontend-shot: HOTD_FE_SEL, the row shown on the panel)
        for (int i = 0; i < n; ++i)
            if ((*rows)[size_t(i)].name == setSelName)
                setSel_ = i;
        setSelName.clear();
    }
    if (setSel_ < 0 || setSel_ >= n || (*rows)[size_t(setSel_)].note)
        setSel_ = setFirstRow(*rows);
    // the page as the Mods page's: the panel, the tabs, the list's column and the panel's
    int labelW = 0;
    for (const char* l : {"Right", "Left", "Back", "Accept"})
        labelW = std::max(labelW, int(std::ceil(rTextWidth(l, 12.0f))));
    const int colW = labelW + int(kPromptGap + kPromptCapW) + 2;
    const bool narrow = cw_ - kPromptMargin - colW - 8 - 16 < 600;   // (4:3, 3:2: the prompts along the bottom)
    const int pw = narrow ? cw_ - 24 : cw_ - kPromptMargin - colW - 8 - 16, px = (cw_ - pw) / 2;   // (user 2026-12-28: in the middle of the screen, the prompts under it)
    const int tabY = 38, py = 74, ph = 362;
    rPanel_[0] = px, rPanel_[1] = py, rPanel_[2] = pw, rPanel_[3] = ph;
    remakeTabStrip(title, current, px, pw, tabY);
    const int x0 = px + 14, x1 = px + pw - 14, top = py + 10, bottom = py + ph - 32;   // (the help line under the columns)
    const int lw = std::clamp(int(float(x1 - x0) * 0.46f), 236, 380), split = x0 + lw + 8, dx = split + 14, dw = x1 - dx;
    rSplitX_ = split;
    rWidget(split - 1, top, 2, bottom - top, &Frontend::drawRModRule, "");
    // the list: a line per row, a header where a group starts
    const std::vector<Line> lines = listLines(*rows);
    const int step = 26, rowH = 24, nl = int(lines.size()), vis = std::max(1, (bottom - top) / step);
    remakeScroll_ = std::clamp(remakeScroll_, 0, std::max(0, nl - vis));
    const int shown = std::min(vis, nl - remakeScroll_), sbw = nl > vis ? 12 : 0;
    if (ddRow_ >= 0) {   // (remakefix: its row scrolled away: closed)
        bool seen = false;
        for (int r = 0; r < shown; ++r)
            seen = seen || lines[size_t(remakeScroll_ + r)].row == ddRow_;
        if (!seen)
            ddRow_ = -1;
    }
    const bool dd = ddOpen();
    int ddY = -1, ddX = 0, ddW = 0;
    for (int r = 0; r < shown; ++r) {
        const Line& ln = lines[size_t(remakeScroll_ + r)];
        const int y = top + r * step;
        if (ln.row < 0) {
            Widget* h = rWidget(x0, y, lw - sbw, rowH, &Frontend::drawRSetHead, ln.head);
            h->user = r == 0 ? 1 : 0;
            continue;
        }
        const int i = ln.row;
        const Extra& e = (*rows)[size_t(i)];
        if (e.note) {   // (body text: a line of it, not a row)
            Widget* w = rWidget(x0 + 12, y, lw - 12 - sbw, rowH, &Frontend::drawRNote, e.name);
            w->raw = true;
            w->user = e.note;
            w->help = e.help;
            continue;
        }
        const std::string off = e.off ? e.off() : std::string();
        const bool on = e.click && off.empty();
        Widget* w = rWidget(x0 + 12, y, lw - 12 - sbw, rowH, &Frontend::drawRSetRow, e.name);
        w->raw = e.raw;
        w->keepName = e.keepName;
        w->value = e.value ? e.value() : std::string();
        w->user = on ? 0 : 1;
        w->seed = e.info ? 2 : 0;
        w->id = int16_t(i);
        w->tint = i == setSel_ ? 1 : 0;
        w->listMark = e.choices.size() >= 2 && e.value && !(e.barGet && e.barSet);   // (v150fix: the dropdown's chevron)
        if (i == ddRow_)
            ddX = w->x, ddY = w->y, ddW = w->w;
        if (on && !dd)
            remakeRowInput(w, rows, i, screen);
    }
    if (nl > vis && !dd)
        scrollBar(root_, x0 + lw - 8, top, 7, vis * step - 2, remakeScroll_, vis, nl, [this](int first) {
            remakeScroll_ = first;
            ddRow_ = -1;
            if (rebuild_) {
                const auto f = rebuild_;
                f();
            }
        });
    if (dd)
        rScroll_ = nullptr;   // (the dropdown's own Up / Down)
    else
        rScroll_ = [this, nl, vis](int dir) {   // (the list moves a line; a header under the focus: the focus code goes on)
            const int s = std::clamp(remakeScroll_ + dir, 0, std::max(0, nl - vis));
            if (s == remakeScroll_)
                return false;
            remakeScroll_ = s;
            const auto f = rebuild_;
            f();
            return true;
        };
    // the panel: the selected row's name, its controls, why it is grey, its pictures, its description
    if (setSel_ >= 0) {
        const int i = setSel_;
        const Extra& e = (*rows)[size_t(i)];
        const std::string off = e.off ? e.off() : std::string();
        const bool on = e.click && off.empty();
        const bool exp = e.experimental && e.experimental();
        const std::string value = e.value ? e.value() : std::string();
        int y = top;
        Widget* t = rWidget(dx, y, dw, 24, &Frontend::drawRSetText);
        t->value = e.name;
        t->raw = e.raw;
        t->seed = exp ? 1 : 0;
        y += 32;
        const std::string key = remakeKey_;
        auto after = [this, screen, key]() {   // (the new value: the page again; another page opened: left alone)
            walking_ = false;
            if (screen_ == screen && remakeKey_ == key && rebuild_) {
                const auto f = rebuild_;
                f();
            }
        };
        auto chip = [&](int x, int w, const std::string& label, int state, std::function<void()> act) {
            Widget* c = rWidget(x, y, w, 22, &Frontend::drawRSetChip);
            c->value = label;   // (not text: the tests find the list's rows and the dropdown's values by their text)
            c->user = state;
            c->help = e.help;
            if (act && !(state & 2) && !dd)
                setHandlers(c, [act, after](Widget&) {
                    act();
                    after();
                }, &Frontend::hitRect);
            return c;
        };
        auto chipW = [this](const std::string& s) { return int(std::ceil(rTextWidth(s, 12.0f))) + 22; };
        const int grey = on ? 0 : 2;
        bool control = true;
        if (e.barGet && e.barSet) {   // a bar and its value
            const int bw = std::min(240, dw - 90);
            if (on && !dd)
                sliderBar(root_, dx, y + 2, bw, 18, e.barGet(), e.barMax, e.barStep, [this, rows, i](int v) {
                    if ((*rows)[size_t(i)].barSet) {
                        const auto set = (*rows)[size_t(i)].barSet;
                        set(v);
                    }
                    walking_ = false;
                    if (rebuild_) {
                        const auto f = rebuild_;
                        f();
                    }
                });
            Widget* v = rWidget(dx + bw + 12, y, dw - bw - 12, 22, &Frontend::drawRSetText);
            v->value = value;
            v->user = 3;
        } else if (e.choices.size() >= 2 && e.value) {
            // (user 2026-12-24: one dropdown only, the list's row's: the panel says the value)
            Widget* v = rWidget(dx, y, dw - (e.swatch ? 36 : 0), 22, &Frontend::drawRSetText);
            v->value = value;
            v->user = 3;
        } else if (onOffValue(value)) {   // a switch: Off | On
            const auto click = e.click;
            chip(dx, chipW("Off"), "Off", (value == "Off" ? 1 : 0) | grey, value == "On" ? click : nullptr);
            chip(dx + chipW("Off") + 6, chipW("On"), "On", (value == "On" ? 1 : 0) | grey, value == "Off" ? click : nullptr);
        } else if (!value.empty() && e.click && !e.info) {   // an action / a value that steps: its button
            const std::string a = actionName(value);
            const int bw = std::min(dw, std::max(chipW(a) + (a.size() + 2 < value.size() + 1 ? 16 : 0), 120));
            Widget* c = chip(dx, bw, a, grey, e.click);
            c->seed = value.back() == '>' ? 1 : 0;   // (a page: its mark)
        } else if (value.empty() && e.click) {   // an action without a value: the row's name
            chip(dx, std::min(dw, std::max(chipW(e.name), 140)), e.name, grey, e.click)->raw = e.raw;
        } else if (!value.empty()) {   // a value only shown
            Widget* v = rWidget(dx, y, dw, 22, &Frontend::drawRSetText);
            v->value = value;
            v->user = 3;
        } else
            control = false;
        if (e.swatch && control) {   // (the custom blood colour's square, right of the controls)
            Widget* sw = rWidget(dx + dw - 30, y + 2, 30, 18, &Frontend::drawSwatch);
            sw->tint = e.swatch();
            sw->value = std::to_string(sw->tint);
        }
        if (control)
            y += 32;
        const float noteSize = 12.5f, lineH = 16.0f;
        auto wrapped = [&](const std::string& s, int maxLines) {
            std::string out;
            for (const std::string& l : modsWrap(s, float(dw - 14), [this, noteSize](const std::string& q) { return rNoteWidth(q, noteSize); }, maxLines))
                out += (out.empty() ? "" : "\n") + l;
            return out;
        };
        if (!off.empty()) {   // why it does nothing now (red)
            const std::string r = wrapped(T(off), 3);
            const int nlines = int(std::count(r.begin(), r.end(), '\n')) + 1;
            Widget* w = rWidget(dx, y, dw, int(float(nlines) * lineH), &Frontend::drawRSetText, r);
            w->raw = true;
            w->user = 2;
            y += int(float(nlines) * lineH) + 10;
        }
        if (e.preview && e.choices.size() >= 2) {   // its comparison pictures (fix28: as the strip had them)
            const int ph2 = std::clamp(std::min(int(float(dw) * 0.42f), bottom - y - 60), 0, 190);
            if (ph2 >= 80) {
                Widget* pv = rWidget(dx - 6, y, dw + 6, ph2, &Frontend::drawRPreview);
                pv->user = i;
                pv->over = true;
                rPreviewRow_[pv] = nullptr;   // (always shown: the panel is its row's)
                rPreviewRows_ = rows;
                y += ph2 + 10;
            }
        }
        std::string help = T(e.help);
        if (exp && e.help.rfind("Experimental", 0) != 0)
            help = T("Experimental") + ": " + help;
        const int maxLines = std::max(1, int(float(bottom - y) / lineH));
        if (!help.empty()) {
            const std::string d = wrapped(help, maxLines);
            const int nlines = int(std::count(d.begin(), d.end(), '\n')) + 1;
            Widget* w = rWidget(dx, y, dw, int(float(nlines) * lineH), &Frontend::drawRSetText, d);
            w->raw = true;
            w->user = 1;
        }
    }
    // the rows' sight pictures (the dropdowns' icons)
    artRows_ = rows;
    artSig_.clear();
    for (int i = 0; i < n; ++i)
        if ((*rows)[size_t(i)].art)
            artSig_ += (*rows)[size_t(i)].value ? (*rows)[size_t(i)].value() + "|" : std::string("|");
    rHelp_[0] = px + pw / 2, rHelp_[1] = py + ph - 24, rHelp_[2] = pw - 60;
    remakePrompts(root_, current >= 0, dd ? std::function<void()>([this]() { ddClose(); }) : back);
    if (dd && ddY >= 0) {
        remakeDropdown(rows, ddX, ddY, ddW, rowH, py + 3, bottom + 4, screen);
        return;
    }
    if (remakeFirstFocus_ && !handShown_)
        remakeFocus(0);
}

// a group's header on the list: its name small, a thin red line after it
void Frontend::drawRSetHead(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    const float S = ps_, size = 10.0f, ty = float(y + hh) - size - 4.0f;
    rText(w.text, float(x + 2), ty, size, tint(0xC8382A), 0, 0.0f, 11, kTxShadow);
    const float lx = float(x + 2) + rTextWidth(w.text, size) + 8.0f, ly = ty + size / 2.0f;
    for (int px = int(lx * S); px < int(float(x + ww - 4) * S); ++px) {
        const float t = (float(px) / S - lx) / std::max(1.0f, float(x + ww - 4) - lx);
        for (int py = int(ly * S); py < int((ly + 1.0f) * S) + 1; ++py)
            rBlend(px, py, tint(0x8A1A14), 0.7f * (1.0f - t));
    }
}

// a setting on the list: its name, its value at the right (a switch: the handprint; a page: its mark), smaller than the old
// rows; the selected one on a dark red band, the focus as the settings rows' (the bar, the mark at its left)
void Frontend::drawRSetRow(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    const bool lit = (w.flags & 0x40000) != 0, sel = w.tint == 1, grey = w.user == 1, rtl = lang::rtl();
    const float S = ps_;
    auto mx = [&](float a) { return rtl ? float(2 * x + ww) - a : a; };
    auto al = [&](int a) { return rtl && a != 1 ? 2 - a : a; };
    if (sel || lit)
        for (int py = int(float(y) * S); py < int(float(y + hh) * S); ++py)
            for (int px = int(float(x - 8) * S); px < int(float(x + ww) * S); ++px) {
                const float t = rtl ? (float(x + ww) - float(px) / S) / float(ww + 8) : (float(px) / S - float(x - 8)) / float(ww + 8);
                rBlend(px, py, tint(0x7A0A08), (lit ? 0.5f : 0.28f) * (1.0f - t * 0.75f));
            }
    if (lit)
        for (int py = int(float(y + 2) * S); py < int(float(y + hh - 2) * S); ++py)
            for (int px = int(mx(float(x - 8)) * S) - (rtl ? int(3 * S) : 0); px < int(mx(float(x - 8)) * S) + (rtl ? 0 : int(3 * S)); ++px)
                rBlend(px, py, tint(0xD0180E), 0.95f);
    const float th = 13.0f, ty = float(y) + (float(hh) - th) / 2;
    const uint32_t col = grey ? kRowOff : lit ? kRowLit : sel ? 0xEDE4DA : kRowText;
    const int fx = grey ? kTxShadow : kTxOutline | kTxShadow;
    std::string v = w.value;
    float right = float(x + ww - 4);
    if (onOffValue(v)) {
        rHand(mx(right - 8), float(y + hh / 2), 15.0f, v == "On");
        right -= 22;
        v.clear();
    } else if (v.size() > 1 && v.back() == '>') {
        rText(rtl ? "<" : ">", mx(right - 4), ty, th, grey ? kRowOff : kTag, 1, 0.0f, 0, fx);
        right -= 14;
        v = actionName(v);
    } else if (w.listMark && !grey) {   // v150fix (the dropdown back): a choice's chevron after its value, as v1.4.1
        const uint32_t cc = lit ? kRowLit : 0xB8A89C;
        rChevron(mx(right - 4.4f), float(y + hh / 2) + 1.0f, 5.0f, 0x000000, 0.6f);   // (its shadow)
        rChevron(mx(right - 5), float(y + hh / 2), 5.0f, cc);
        right -= 14;
    }
    // the name first (cut only when the value leaves it less than half), then the value in what is left (dimmer)
    // (translated before RawText: inside it langOn() is false and every row stayed English)
    const std::string name = w.raw || !langOn() ? w.text : lang::tr(w.text);
    if (langOn())
        v = lang::tr(v);
    const RawText raw(this);
    float vw = v.empty() ? 0.0f : std::min(rTextWidthRaw(v, 12.0f), (right - float(x + 6)) * 0.5f);
    if (w.keepName && !v.empty())
        vw = std::min(vw, std::max((right - float(x + 6)) * 0.3f, right - float(x + 6) - rTextWidthRaw(name, th) - 12.0f));
    const float nameMax = right - float(x + 6) - (v.empty() ? 0.0f : vw + 12.0f);
    const std::string nm = util::utf8Fit(name, "...", [&](const std::string& q) { return rTextWidthRaw(q, th) <= nameMax; });
    rText(nm, mx(float(x + 6)), ty, th, col, al(0), 0.05f, w.seed + 1, fx);
    if (!v.empty()) {
        const float avail = right - (float(x + 6) + rTextWidthRaw(nm, th) + 12.0f);
        const std::string vv = util::utf8Fit(v, "...", [&](const std::string& q) { return rTextWidthRaw(q, 12.0f) <= avail; });
        rText(vv, mx(right), ty + 1.0f, 12.0f, grey ? kRowOff : lit ? kRowLit : 0xB8A89C, al(2), 0.04f, w.seed + 2, fx);
    }
}

// the panel's texts (w.value / w.text): user 0 the setting's name (seed 1: the Experimental tag after it), 1 the description's
// lines, 2 why it is grey (red, a mark before it), 3 a value shown (beside a bar)
void Frontend::drawRSetText(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    const float S = ps_;
    const bool rtl = lang::rtl();
    if (w.user == 0 || w.user == 3) {
        const float size = w.user == 0 ? 19.0f : 14.0f;
        const std::string s = w.raw || !langOn() ? w.value : lang::tr(w.value);
        const RawText raw(this);
        const std::string t = util::utf8Fit(s, "...", [&](const std::string& q) { return rTextWidthRaw(q, size) <= float(ww - (w.seed ? 90 : 0)); });
        rText(t, rtl ? float(x + ww) : float(x), float(y) + (float(hh) - size) / 2, size, kRowLit, rtl ? 2 : 0, 0.08f, 71, kTxOutline | kTxShadow);
        if (w.seed == 1) {
            const float tw = rTextWidthRaw(t, size);
            rText(T("Experimental"), rtl ? float(x + ww) - tw - 10.0f : float(x) + tw + 10.0f, float(y) + (float(hh) - 9.0f) / 2 + 2.0f, 9.0f,
                  tint(0xD03022), rtl ? 2 : 0, 0.0f, 3, kTxOutline);
        }
        if (w.user == 0)   // (a thin rule under the name)
            for (int px = int(float(x) * S); px < int(float(x + ww) * S); ++px) {
                const float t2 = (float(px) / S - float(x)) / float(ww);
                for (int py = int(float(y + hh + 3) * S); py < int(float(y + hh + 4) * S) + 1; ++py)
                    rBlend(px, py, tint(0x8A1A14), 0.6f * (rtl ? t2 : 1.0f - t2));
            }
        return;
    }
    const float size = 12.5f, lineH = 16.0f;
    const uint32_t ink = w.user == 2 ? tint(0xF06A5E) : kNote;
    float ly = float(y);
    for (size_t i = 0; i <= w.text.size();) {
        const size_t j = std::min(w.text.find('\n', i), w.text.size());
        const std::string l = w.text.substr(i, j - i);
        if (w.user == 2)
            for (int py = int((ly + 3) * S); py < int((ly + 13) * S); ++py)
                for (int px = int(float(rtl ? x + ww - 4 : x + 1) * S); px < int(float(rtl ? x + ww - 1 : x + 4) * S); ++px)
                    rBlend(px, py, tint(0xE0463A), 0.9f);
        const float lx = w.user == 2 ? 10.0f : 0.0f;
        rNoteText(l, rtl ? float(x + ww) - lx - rNoteWidth(l, size) : float(x) + lx, ly, size, ink);
        ly += lineH;
        i = j + 1;
    }
}

// a choice / a button on the panel: a dark plate, a light edge (the current one: red and brighter), its text centred
void Frontend::drawRSetChip(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    const bool lit = (w.flags & 0x40000) != 0 && w.activate, cur = (w.user & 1) != 0, grey = (w.user & 2) != 0;
    const float S = ps_;
    const uint32_t edge = cur && !grey ? tint(0xC01810) : lit ? 0xD8CCC0 : 0x6A5E56;
    for (int py = int(float(y) * S); py < int(float(y + hh) * S); ++py)
        for (int px = int(float(x) * S); px < int(float(x + ww) * S); ++px) {
            const float ux = float(px) / S - float(x), uy = float(py) / S - float(y);
            const bool e = ux < 1.3f || uy < 1.3f || ux > float(ww) - 1.3f || uy > float(hh) - 1.3f;
            rBlend(px, py, e ? edge : cur ? tint(0x4A0806) : lit ? tint(0x5A0A08) : 0x140C0A, e ? 0.95f : cur || lit ? 0.85f : 0.72f);
        }
    const float size = 12.0f;
    std::string s = w.raw || !langOn() ? w.value : lang::tr(w.value);
    const float mark = w.seed == 1 ? 14.0f : 0.0f;   // (a page's button: its mark)
    const RawText raw(this);
    s = util::utf8Fit(s, "...", [&](const std::string& q) { return rTextWidthRaw(q, size) <= float(ww - 10) - mark; });
    const uint32_t col = grey ? kRowOff : cur || lit ? kRowLit : kRowText;
    const float tw = rTextWidthRaw(s, size);
    rText(s, float(x) + (float(ww) - tw - mark) / 2, float(y) + (float(hh) - size) / 2, size, col, 0, 0.0f, 13, kTxShadow);
    if (mark > 0)
        rText(lang::rtl() ? "<" : ">", float(x) + (float(ww) + tw - mark) / 2 + 6.0f, float(y) + (float(hh) - size) / 2, size, col, 0, 0.0f, 0, kTxShadow);
}

// ---- Classic (640 x 480, the PC's fonts, the hand) ----
// v150fix (B3, QA 2026-12-21: the rows ~9 px high at 720p, v1.4.1's ~26 px): the Classic pages' letters and rows at
// v1.4.1's size (its menu font's rows), the list + panel layout kept; every size of the Classic pages times kCK
constexpr float kCK = 1.5f;
constexpr int ck(int v) { return int(float(v) * kCK + 0.5f); }
// the list's rows and group headers: v1.4.1's rows (its menu font's capitals ~20 px at 1280 x 720, rows 26 apart, as here) at 2x
constexpr float kCR = 2.0f;
constexpr int cr(int v) { return int(float(v) * kCR + 0.5f); }
void Frontend::classicSetSplit(Widget* root)
{
    const int n = int(extras.size());
    const std::string key = "set|" + extrasTitle;
    if (setSelKey_ != key || setRows_ != &extras)
        setSel_ = -1, setSelKey_ = key, cSetScroll_ = 0;
    setRows_ = &extras;
    if (!setSelName.empty()) {
        for (int i = 0; i < n; ++i)
            if (extras[size_t(i)].name == setSelName)
                setSel_ = i;
        setSelName.clear();
    }
    if (setSel_ < 0 || setSel_ >= n || extras[size_t(setSel_)].note)
        setSel_ = setFirstRow(extras);
    const bool cd = cdRow_ >= 0;
    const int x0 = (cw_ - kWidth) / 2 + 20, lw = 330, split = x0 + lw + 8, dx = split + 12, dw = x0 + 600 - dx, top = 0x5C, bottom = 0x196;
    rSplitX_ = split;
    auto add = [&](int x, int y, int w, int h, void (Frontend::*draw)(Widget&)) {
        Widget* wd = widgetNew();
        addChild(root, wd);
        setRect(wd, x, y, w, h);
        wd->draw = draw;
        wd->flags |= 0x100;
        return wd;
    };
    auto redo = [this]() {
        walking_ = false;
        if (screen_ == 100)
            screenExtras();
    };
    const std::vector<Line> lines = listLines(extras);
    const int step = 26, rowH = 24, nl = int(lines.size()), vis = std::max(1, (bottom - top) / step);
    cSetScroll_ = std::clamp(cSetScroll_, 0, std::max(0, nl - vis));
    const int shown = std::min(vis, nl - cSetScroll_), sbw = nl > vis ? 10 : 0;
    if (cd) {   // (its row scrolled away: closed)
        bool seen = false;
        for (int r = 0; r < shown; ++r)
            seen = seen || lines[size_t(cSetScroll_ + r)].row == cdRow_;
        if (!seen)
            cdRow_ = -1;
    }
    for (int r = 0; r < shown; ++r) {
        const Line& ln = lines[size_t(cSetScroll_ + r)];
        const int y = top + r * step;
        if (ln.row < 0) {
            Widget* h = add(x0, y, lw - sbw, rowH, &Frontend::drawCSetHead);
            h->text = ln.head;
            continue;
        }
        const int i = ln.row;
        const Extra& e = extras[size_t(i)];
        Widget* w = add(x0 + 6, y, lw - 6 - sbw, rowH, &Frontend::drawCSetRow);
        w->id = int16_t(i);
        w->text = e.name;
        w->raw = e.raw;
        w->keepName = e.keepName;
        w->value = e.value ? e.value() : std::string();
        w->tint = i == setSel_ ? 1 : 0;
        w->listMark = e.choices.size() >= 2 && e.value && !(e.barGet && e.barSet);   // (v150fix: the dropdown's chevron)
        const std::string off = e.off ? e.off() : std::string();
        const bool on = e.click && off.empty();
        w->user = e.note ? 2 : on ? 0 : 1;
        if (e.note)
            w->id = -1;
        cRows_.push_back({w->x, w->y, w->w, w->h, i});   // (the right-click's list)
        if (on && !cd)
            setHandlers(w, [this, i, redo](Widget&) {   // (a click steps / opens, as the rows did)
                if (extras[size_t(i)].click) {   // a copy: the click may replace the rows
                    const auto click = extras[size_t(i)].click;
                    click();
                }
                redo();
            }, &Frontend::hitRect);
    }
    if (nl > vis && !cd)
        scrollBar(root, x0 + lw - 7, top, 6, vis * step - 2, cSetScroll_, vis, nl, [this](int first) {
            cSetScroll_ = first;
            screenExtras();
        });
    Widget* rule = add(split - 1, top, 2, bottom - top, &Frontend::drawCModBtn);   // (the line between the columns)
    rule->user = 1;
    // the panel
    if (setSel_ >= 0) {
        const int i = setSel_;
        const Extra& e = extras[size_t(i)];
        const std::string off = e.off ? e.off() : std::string();
        const bool on = e.click && off.empty() && !cd;
        const bool exp = e.experimental && e.experimental();
        const std::string value = e.value ? e.value() : std::string();
        int y = top;
        Widget* t = add(dx, y, dw, ck(20), &Frontend::drawCSetText);
        t->value = e.name;
        t->raw = e.raw;
        t->seed = exp ? 1 : 0;
        y += ck(28);
        auto chipW = [this](const std::string& s) { return cScaledWidth(T(s), 11.0f * kCK) + 16; };
        auto chip = [&](int x, int w, const std::string& label, int state, std::function<void()> act) {
            Widget* c = add(x, y, w, ck(18), &Frontend::drawCSetChip);
            c->value = label;
            c->user = state;
            c->help = e.help;
            if (act && !(state & 2))
                setHandlers(c, [act, redo](Widget&) {
                    act();
                    redo();
                }, &Frontend::hitRect);
            return c;
        };
        const int grey = on ? 0 : 2;
        bool control = true;
        if (e.barGet && e.barSet) {
            const int bw = std::min(170, dw - 70);
            if (on)
                sliderBar(root, dx, y + (ck(18) - 18) / 2, bw, 18, e.barGet(), e.barMax, e.barStep, [this, i](int v) {
                    if (extras[size_t(i)].barSet) {
                        const auto set = extras[size_t(i)].barSet;
                        set(v);
                    }
                    walking_ = false;
                    if (screen_ == 100)
                        screenExtras();
                });
            Widget* v = add(dx + bw + 10, y, dw - bw - 10, ck(18), &Frontend::drawCSetText);
            v->value = value;
            v->user = 3;
        } else if (e.choices.size() >= 2 && e.value) {
            // (user 2026-12-24: one dropdown only, the list's row's: the panel says the value)
            Widget* v = add(dx, y, dw - (e.swatch ? 36 : 0), ck(18), &Frontend::drawCSetText);
            v->value = value;
            v->user = 3;
        } else if (onOffValue(value)) {
            chip(dx, chipW("Off"), "Off", (value == "Off" ? 1 : 0) | grey, value == "On" ? e.click : nullptr);
            chip(dx + chipW("Off") + 5, chipW("On"), "On", (value == "On" ? 1 : 0) | grey, value == "Off" ? e.click : nullptr);
        } else if (!value.empty() && e.click && !e.info) {
            const std::string a = actionName(value);
            Widget* c = chip(dx, std::min(dw, std::max(chipW(a) + (value.back() == '>' ? 14 : 0), 110)), a, grey, e.click);
            c->seed = value.back() == '>' ? 1 : 0;
        } else if (value.empty() && e.click) {
            chip(dx, std::min(dw, std::max(chipW(e.name), 120)), e.name, grey, e.click)->raw = e.raw;
        } else if (!value.empty()) {
            Widget* v = add(dx, y, dw, ck(18), &Frontend::drawCSetText);
            v->value = value;
            v->user = 3;
        } else
            control = false;
        if (e.swatch && control) {
            Widget* sw = add(dx + dw - 26, y + (ck(18) - 16) / 2, 26, 16, &Frontend::drawSwatch);
            sw->tint = e.swatch();
        }
        if (control)
            y += ck(28);
        auto wrapped = [&](const std::string& s, int maxLines) {
            std::string out;
            for (const std::string& l : modsWrap(s, float(dw - 12), [this](const std::string& q) { return float(cScaledWidth(q, 11.0f * kCK)); }, maxLines))
                out += (out.empty() ? "" : "\n") + l;
            return out;
        };
        if (!off.empty()) {
            const std::string r = wrapped(T(off), 3);
            const int nlines = int(std::count(r.begin(), r.end(), '\n')) + 1;
            Widget* w = add(dx, y, dw, nlines * ck(14), &Frontend::drawCSetText);
            w->text = r;
            w->user = 2;
            y += nlines * ck(14) + 8;
        }
        if (e.preview && e.choices.size() >= 2) {   // the comparison pictures (side by side, the current one framed)
            const int ph2 = std::clamp(std::min(int(float(dw) * 0.42f), bottom - y - 50), 0, 140);
            if (ph2 >= 60) {
                Widget* pv = add(dx, y, dw, ph2, &Frontend::drawCSetPreview);
                pv->id = int16_t(i);
                y += ph2 + 8;
            }
        }
        std::string help = T(e.help);
        if (exp && e.help.rfind("Experimental", 0) != 0)
            help = T("Experimental") + ": " + help;
        if (!help.empty() && bottom - y >= ck(14)) {
            const std::string d = wrapped(help, std::max(1, (bottom - y) / ck(14)));
            const int nlines = int(std::count(d.begin(), d.end(), '\n')) + 1;
            Widget* w = add(dx, y, dw, nlines * ck(14), &Frontend::drawCSetText);
            w->text = d;
            w->user = 1;
        }
    }
    // Exit, as every Classic settings page (the help line: hover help, as before)
    Widget* ex = widgetNew();
    addChild(root, ex);
    setRect(ex, x0, 0x19A, 0, 24);
    setLabel(ex, 0x24, 0x20020);
    ex->help = extrasExit ? "Back to the previous page (Escape)" : "Back to Options (Escape)";
    if (!cd)
        setHandlers(ex, [this](Widget&) {
            walking_ = false;
            if (extrasExit) {
                const auto back = extrasExit;
                back();
            } else if (rowsFilter)
                screenMainMenu();
            else
                screenOptions();
        }, &Frontend::hitText);
    ex->tag = 1;
}

void Frontend::drawCSetHead(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    const std::string t = T(w.text);
    const int ty = y + hh - cr(13);
    cScaledText(t, x + 1, ty, 11.0f * kCR, kCHead);
    const int lx = x + 1 + cScaledWidth(t, 11.0f * kCR) + 6;
    if (lx < x + ww - 4)
        cFill(*canvas_, cw_, lx, ty + cr(7), x + ww - 4 - lx, 1, 0x6A1A14, 0.85f);
}

void Frontend::drawCSetRow(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    const bool lit = (w.flags & 0x40000) != 0, sel = w.tint == 1, grey = w.user == 1;
    if (w.user == 2) {   // (a body text's line)
        const std::string t = util::utf8Fit(w.raw ? w.text : T(w.text), "...", [&](const std::string& q) { return cScaledWidth(q, 10.0f * kCR) <= ww - 4; });
        cScaledText(t, x + 2, y + (hh - cr(10)) / 2, 10.0f * kCR, kCNote);
        return;
    }
    if (sel)
        cFill(*canvas_, cw_, x - 6, y, ww + 6, hh, 0x5A1210, 0.75f);
    const uint32_t col = grey ? kCOff : lit ? kCLit : kCText;
    std::string v = w.value;
    int right = x + ww - 2;
    if (onOffValue(v)) {
        cFill(*canvas_, cw_, right - cr(12), y + (hh - cr(12)) / 2, cr(12), cr(12), grey ? 0x707070 : 0xA09890, 1.0f);
        cFill(*canvas_, cw_, right - cr(12) + 1, y + (hh - cr(12)) / 2 + 1, cr(12) - 2, cr(12) - 2, 0x100C0C, 1.0f);
        if (v == "On")
            cFill(*canvas_, cw_, right - cr(12) + 3, y + (hh - cr(12)) / 2 + 3, cr(12) - 6, cr(12) - 6, grey ? 0x804040 : 0xD02018, 1.0f);
        right -= cr(12) + 6;
        v.clear();
    } else if (v.size() > 1 && v.back() == '>') {
        cScaledText(">", right - cr(7), y + (hh - cr(11)) / 2, 11.0f * kCR, grey ? kCOff : kCNote);
        right -= cr(14);
        v = actionName(v);
    } else if (w.listMark && !grey) {   // v150fix (the dropdown back): a choice's chevron after its value
        cChevron(right - cr(5), y + hh / 2, cr(4), lit ? kCLit : 0xB0A498);
        right -= cr(14);
    }
    const std::string name = w.raw ? w.text : T(w.text);
    v = T(v);
    // (classicfont: another script's words are longer: smaller sooner than cut)
    const bool wide = lang::fontFor(name) != nullptr;
    float vs = 11.0f * kCK;
    if (lang::fontFor(v))
        while (vs > 8.0f * kCK && cScaledWidth(v, vs) > (right - x - 2) / 2) vs -= 0.5f;
    int vw = v.empty() ? 0 : std::min(cScaledWidth(v, vs), (right - x - 2) / 2);
    if (w.keepName && !v.empty())
        vw = std::min(vw, std::max((right - x - 2) * 3 / 10, right - x - 2 - 10 - cScaledWidth(name, 12.0f * kCR)));
    // a name too long beside its value ("Teammate Crosshair Flashes"): smaller first (to 3/4), cut only past that
    const int room = right - (v.empty() ? 0 : vw + 10) - (x + 2);
    float ns = 12.0f * kCR;
    if (const int full = cScaledWidth(name, ns); full > room && full > 0) ns *= std::max(wide ? 0.55f : 0.75f, float(room) / float(full));
    while (ns > (wide ? 6.5f : 9.0f) * kCR && cScaledWidth(name, ns) > room) ns -= 0.25f;
    const std::string nm = util::utf8Fit(name, "...", [&](const std::string& q) { return cScaledWidth(q, ns) <= room; });
    cScaledText(nm, x + 2, y + (hh - cr(12)) / 2, ns, col);
    if (!v.empty()) {
        const int avail = right - (x + 2 + cScaledWidth(nm, ns) + 10);
        const std::string vv = util::utf8Fit(v, "...", [&](const std::string& q) { return cScaledWidth(q, vs) <= avail; });
        cScaledText(vv, right - cScaledWidth(vv, vs), y + (hh - int(vs + 0.5f)) / 2, vs, grey ? kCOff : lit ? kCLit : 0xB0A498);
    }
}

void Frontend::drawCSetText(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    if (w.user == 0 || w.user == 3) {
        const float size = (w.user == 0 ? 16.0f : 12.0f) * kCK;
        const std::string s = w.raw ? w.value : T(w.value);
        const std::string t = util::utf8Fit(s, "...", [&](const std::string& q) { return cScaledWidth(q, size) <= ww - (w.seed ? ck(80) : 0); });
        cScaledText(t, x, y + (hh - int(size)) / 2, size, w.user == 0 ? 0xF0E8E0 : kCText);
        if (w.seed == 1)
            cScaledText(T("Experimental"), x + cScaledWidth(t, size) + 8, y + (hh - ck(9)) / 2 + 2, 9.0f * kCK, kCWarn);
        if (w.user == 0)
            cFill(*canvas_, cw_, x, y + hh + 3, ww, 1, 0x6A1A14, 0.85f);
        return;
    }
    int ly = y;
    for (size_t i = 0; i <= w.text.size();) {
        const size_t j = std::min(w.text.find('\n', i), w.text.size());
        const std::string l = w.text.substr(i, j - i);
        if (w.user == 2)
            cFill(*canvas_, cw_, x + 1, ly + 2, 3, ck(9), kCWarn, 1.0f);
        cScaledText(l, x + (w.user == 2 ? 9 : 0), ly, 11.0f * kCK, w.user == 2 ? kCWarn : kCNote);
        ly += ck(14);
        i = j + 1;
    }
}

// v150fix (the dropdown back): a small V (pointing down) centred on cx, cy, half width r, on the Classic canvas
void Frontend::cChevron(int cx, int cy, int r, uint32_t rgb)
{
    const int t = std::max(1, r / 3);
    for (int i = 0; i <= r; ++i) {
        const int yy = cy - r / 2 + i;
        cFill(*canvas_, cw_, cx - r + i, yy, t, t, rgb, 1.0f);
        cFill(*canvas_, cw_, cx + r - i - t + 1, yy, t, t, rgb, 1.0f);
    }
}

void Frontend::drawCSetChip(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    const bool lit = (w.flags & 0x40000) != 0 && w.activate, cur = (w.user & 1) != 0, grey = (w.user & 2) != 0;
    cFill(*canvas_, cw_, x, y, ww, hh, cur && !grey ? 0xD02018 : lit ? kCLit : 0x908880, 1.0f);
    cFill(*canvas_, cw_, x + 1, y + 1, ww - 2, hh - 2, cur ? 0x3A0A08 : 0x100C0C, 1.0f);
    const std::string s0 = w.raw ? w.value : T(w.value);
    const int mark = w.seed == 1 ? ck(12) : 0;
    const std::string s = util::utf8Fit(s0, "...", [&](const std::string& q) { return cScaledWidth(q, 11.0f * kCK) <= ww - 8 - mark; });
    const int tw = cScaledWidth(s, 11.0f * kCK);
    const uint32_t col = grey ? kCOff : lit ? kCLit : cur ? 0xF0E8E0 : kCText;
    cScaledText(s, x + (ww - tw - mark) / 2, y + (hh - ck(11)) / 2, 11.0f * kCK, col);
    if (mark)
        cScaledText(">", x + (ww + tw - mark) / 2 + 5, y + (hh - ck(11)) / 2, 11.0f * kCK, col);
}

// the comparison pictures on the Classic panel: up to 3 side by side (more: the current one), the current one framed red, the
// choice's name under each
void Frontend::drawCSetPreview(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    if (w.id < 0 || size_t(w.id) >= extras.size())
        return;
    const Extra& e = extras[size_t(w.id)];
    if (!e.preview || e.choices.size() < 2)
        return;
    if (previewGen) {   // (a picture finished: read again)
        if (const int g = previewGen(); g != previewGenSeen_)
            previewGenSeen_ = g, previewPics_.clear();
    }
    const int nc = int(e.choices.size());
    const std::string cur = e.value ? e.value() : std::string();
    int curK = e.choiceNow ? e.choiceNow() : -1;
    for (int k = 0; k < nc && curK < 0; ++k)
        if (e.choices[size_t(k)] == cur)
            curK = k;
    std::vector<int> ks = e.previewList;
    if (!ks.empty()) {
        if (std::find(ks.begin(), ks.end(), curK) == ks.end())
            curK = ks[0];
    } else if (nc <= 3)
        for (int k = 0; k < nc; ++k) ks.push_back(k);
    else
        ks.push_back(std::max(0, curK));
    const int np = int(ks.size()), ph = hh - ck(16);
    const int tw = std::min((ww - 6 * (np - 1)) / std::max(1, np), ph * 16 / 9), x0 = x + (ww - (np * tw + 6 * (np - 1))) / 2;
    for (int j = 0; j < np; ++j) {
        const int k = ks[size_t(j)], tx = x0 + j * (tw + 6), th = tw * 9 / 16;
        cFill(*canvas_, cw_, tx - 1, y - 1, tw + 2, th + 2, k == curK ? 0xC01810 : 0x484040, 1.0f);
        const std::string file = e.preview(k);
        const PreviewPic* pic = nullptr;
        if (!file.empty()) {
            auto it = previewPics_.find(file);
            if (it == previewPics_.end()) {
                PreviewPic p;
                std::string err;
                if (file.rfind("mem:", 0) == 0) {
                    if (previewImage && previewImage(file.substr(4), p.rgba, p.w, p.h))
                        it = previewPics_.emplace(file, std::move(p)).first;
                } else {
                    if (!readPngRgba(file, p.w, p.h, p.rgba, err))
                        p = PreviewPic{};
                    it = previewPics_.emplace(file, std::move(p)).first;
                }
            }
            if (it != previewPics_.end() && it->second.w > 0)
                pic = &it->second;
        }
        if (pic) {
            for (int jj = 0; jj < th; ++jj)
                for (int ii = 0; ii < tw; ++ii) {
                    const int px = tx + ii, py = y + jj;
                    if (px < 0 || py < 0 || px >= cw_ || py >= int(kHeight))
                        continue;
                    const int sx = std::min(pic->w - 1, ii * pic->w / std::max(1, tw)), sy = std::min(pic->h - 1, jj * pic->h / std::max(1, th));
                    const uint8_t* s = &pic->rgba[(size_t(sy) * size_t(pic->w) + size_t(sx)) * 4];
                    uint8_t* d = &(*canvas_)[(size_t(py) * size_t(cw_) + size_t(px)) * 4];
                    d[0] = s[0], d[1] = s[1], d[2] = s[2], d[3] = 255;
                }
        } else {
            cFill(*canvas_, cw_, tx, y, tw, th, 0x181212, 1.0f);
            const std::string m = T(file.empty() && e.preview(-1).empty() ? "No picture" : "Making the picture...");
            cScaledText(m, tx + (tw - cScaledWidth(m, 9.0f * kCK)) / 2, y + th / 2 - ck(5), 9.0f * kCK, kCOff);
        }
        const std::string c = util::utf8Fit(T(e.choices[size_t(k)]), "...", [&](const std::string& q) { return cScaledWidth(q, 10.0f * kCK) <= tw; });
        cScaledText(c, tx + (tw - cScaledWidth(c, 10.0f * kCK)) / 2, y + th + 3, 10.0f * kCK, k == curK ? kCLit : kCText);
    }
}

} // namespace hotd::game
