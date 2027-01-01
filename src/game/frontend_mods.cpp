// modsui (user 2026-12-20: "the mod pages look horrible and confusing": too many rows, too much text, unstyled): Options > Mods
// as a list and a detail panel, in both menu styles, like a mod manager's. The list (the rows' col 0): Open Mods Folder | Open
// Mods Log at the top, then one line per mod: its On / Off check, its name, a small kind tag and a warning flag. The panel (col
// 1) of the selected mod: its card (preview.png, else the game's logo; name, author and version, what it changes, the
// description and its warnings) and its controls (menu_pages.h menuModSettingRows: compact selectors, the pack's parts,
// priority). The rows are the host's (menuModRows with modsSel); a new selection or any action: the rows again (onTab).
// Input as everywhere: the mouse / a light gun click (a row: select it; its check: On / Off), the keys and pads (Remake: Up /
// Down in a column, the focused mod is the selected one, Enter / A its On / Off, Right into its panel, Left / Back out of it;
// Classic: the PC's hand moved by the keys, as on every Classic page). docs/modding/mods-folder.md "The Mods page"
#include "game/frontend.h"

#include "util/png_read.h"
#include "util/utf8.h"

#include <algorithm>
#include <cmath>

namespace hotd::game {

namespace {
// the Remake style's colours (frontend_remake.cpp)
constexpr uint32_t kRowText = 0xC4BDB5, kRowLit = 0xFFF2E6, kRowOff = 0x6A625C, kNote = 0xB5ADA5, kWarn = 0xE0463A, kTag = 0x8E867E;
constexpr float kPromptCapW = 30.0f, kPromptGap = 9.0f;
constexpr int kPromptMargin = 18;
// the Classic style's (the PC font's white, its hover yellow, a dark red)
constexpr uint32_t kCText = 0xD8D0C8, kCLit = 0xF0D048, kCOff = 0x707070, kCNote = 0x9A938C, kCWarn = 0xE04838, kCTag = 0x8A847E;
} // namespace

bool Frontend::modsSplit() const
{
    return extrasTab >= 0 && std::any_of(extras.begin(), extras.end(), [](const Extra& e) { return e.col == 1; });
}

void Frontend::modsPage()
{
    for (const Extra& e : extras)   // (the host's panel is of this mod: the selection, also when none was made yet)
        if (e.card) modsSel = e.id;
    if (style == kStyleRemake)
        remakeMods();
    else
        classicMods();
}

void Frontend::modsRefresh()
{
    walking_ = false;
    if (onTab && extrasTab >= 0) {   // (the host's rows again: the new values, the selection's panel; then screenExtras)
        const auto f = onTab;
        f(extrasTab);
    } else
        modsPage();
}

void Frontend::modsSelect(const std::string& id)
{
    if (id == modsSel)
        return;
    modsSel = id;
    modsPaneScroll_ = 0;
    modsRefresh();
}

void Frontend::modsFollowFocus()
{
    if (handShown_ || rSplitX_ <= 0 || !root_)
        return;
    for (Widget* w = root_->child; w; w = w->next)
        if (w->draw == &Frontend::drawRModItem && px_ >= w->x && px_ < w->x + w->w && py_ >= w->y && py_ < w->y + w->h) {
            if (w->id >= 0 && size_t(w->id) < extras.size() && extras[size_t(w->id)].id != modsSel)
                modsSelect(extras[size_t(w->id)].id);
            return;
        }
}

void Frontend::modsFocusSide(int side)
{
    Widget* best = nullptr;
    for (Widget* w = root_ ? root_->child : nullptr; w; w = w->next) {
        if (!w->nav || !w->activate || (w->x + w->w / 2 >= rSplitX_) != (side == 1))
            continue;
        if (side == 0 && w->draw == &Frontend::drawRModItem && w->id >= 0 && size_t(w->id) < extras.size() && extras[size_t(w->id)].id == modsSel) {
            best = w;
            break;
        }
        if (!best || w->y < best->y || (w->y == best->y && w->x < best->x))
            best = w;
    }
    if (best)   // (the move's sound: Left / Right / Back play it already)
        px_ = best->x + best->w / 2, py_ = best->y + best->h / 2;
}

const Frontend::PreviewPic* Frontend::modsPicture(const std::string& file)
{
    if (file.empty())
        return nullptr;
    auto it = previewPics_.find("mod:" + file);
    if (it == previewPics_.end()) {
        PreviewPic p;
        std::string err;
        if (!readPngRgba(file, p.w, p.h, p.rgba, err) || p.w <= 0 || p.h <= 0 || p.w > 4096 || p.h > 4096)
            p = PreviewPic{};
        it = previewPics_.emplace("mod:" + file, std::move(p)).first;
    }
    return it->second.w > 0 ? &it->second : nullptr;
}

// words in lines of at most maxW (width()), at most maxLines (the last one cut with "..." when more is left)
std::vector<std::string> Frontend::modsWrap(const std::string& s, float maxW, const std::function<float(const std::string&)>& width, int maxLines)
{
    // (lang::wrapBy: also between two CJK characters; split at spaces only, ja / zh descriptions ended in "..." on line 1)
    std::vector<std::string> out = lang::wrapBy(s, maxW, width);
    if (out.size() == 1 && out[0].empty())
        out.clear();
    if (int(out.size()) > maxLines) {   // (the last line ends in "...")
        out.resize(size_t(std::max(maxLines, 0)));
        if (!out.empty())
            out.back() = util::utf8Fit(out.back() + " ...", "...", [&](const std::string& q) { return width(q) <= maxW; });
    }
    return out;
}

// ---- the card's layout, both styles (units: Remake units / Classic pixels) ----
namespace {
struct CardLines {
    float picW = 0, picH = 0, h = 0;
    std::vector<std::string> changes, about, warn;
};
} // namespace

static CardLines cardLayout(const Frontend::Extra::Card& k, float w, bool remake, const std::function<float(const std::string&, float)>& noteW,
                            const std::function<std::vector<std::string>(const std::string&, float, float, int)>& wrap)
{
    CardLines c;
    c.picW = std::floor(std::min(w * 0.42f, remake ? 176.0f : 128.0f));
    c.picH = std::floor(c.picW * 9.0f / 16.0f);
    const float tw = w - c.picW - 10.0f, small = remake ? 11.0f : 10.0f, body = remake ? 12.0f : 11.0f;
    c.changes = wrap(k.changes, tw, small, 3);
    const float rightH = (remake ? 40.0f : 34.0f) + float(c.changes.size()) * (small + 3.0f);
    c.about = wrap(k.about, w, body, 4);
    for (const std::string& s : k.warnings)
        for (const std::string& l : wrap(s, w - 12.0f, body, 2))
            if (c.warn.size() < 5) c.warn.push_back(l);
    const float lh = body + 3.0f;
    c.h = std::max(c.picH, rightH) + 6.0f + float(c.about.size()) * lh + (c.warn.empty() ? 0.0f : 4.0f + float(c.warn.size()) * lh);
    (void)noteW;
    return c;
}

// ---- Remake ----
void Frontend::remakeMods()
{
    const std::string title = extrasTitle;
    remakeBegin(100, "set|" + title);
    rPreviewRow_.clear();
    rPrvRows_.clear();
    rRowWidgets_.clear();
    if (remakeFirstFocus_)
        modsListScroll_ = modsPaneScroll_ = 0;
    rebuild_ = [this]() { remakeMods(); };   // (a resize, a scroll: the same rows)
    root_->user = 1;
    ddRow_ = -1;   // (no dropdowns here: the values step)
    int labelW = 0;
    for (const char* l : {"Right", "Left", "Back", "Accept"})
        labelW = std::max(labelW, int(std::ceil(rTextWidth(l, 12.0f))));
    const int colW = labelW + int(kPromptGap + kPromptCapW) + 2;
    const bool narrow = cw_ - kPromptMargin - colW - 8 - 16 < 600;   // (4:3, 3:2: the prompts along the bottom)
    const int pw = narrow ? cw_ - 24 : cw_ - kPromptMargin - colW - 8 - 16, px = (cw_ - pw) / 2;   // (user 2026-12-28: in the middle of the screen, the prompts under it)
    const int tabY = 38, py = 74, ph = 362;
    rPanel_[0] = px, rPanel_[1] = py, rPanel_[2] = pw, rPanel_[3] = ph;
    remakeTabStrip(title, extrasTab >= 0 ? extrasTab + 1 : -1, px, pw, tabY);
    const int x0 = px + 14, x1 = px + pw - 14, top = py + 10, bottom = py + ph - 32;   // (the help line under the columns)
    const int lw = std::clamp(int(float(x1 - x0) * 0.42f), 200, 330), split = x0 + lw + 8, dx = split + 12, dw = x1 - dx;
    rSplitX_ = split;
    rWidget(split - 1, top, 2, bottom - top, &Frontend::drawRModRule, "");
    // which rows go where
    std::vector<int> buttons, list, notes, pane;
    int card = -1;
    for (int i = 0; i < int(extras.size()); ++i) {
        const Extra& e = extras[size_t(i)];
        if (e.col == 1) {
            if (e.card) card = i;
            else pane.push_back(i);
        } else if (!e.id.empty())
            list.push_back(i);
        else if (e.note)
            notes.push_back(i);
        else
            buttons.push_back(i);
    }
    auto after = [this]() { modsRefresh(); };
    // the list's top: Open Mods Folder | Open Mods Log
    int ly = top;
    if (!buttons.empty()) {
        const int nb = int(buttons.size()), bw = (lw - 6 * (nb - 1)) / nb;
        for (int k = 0; k < nb; ++k) {
            const int i = buttons[size_t(k)];
            rStripButton(x0 + k * (bw + 6), ly, bw, 22, extras[size_t(i)].name, extras[size_t(i)].help, [this, i]() {
                if (extras[size_t(i)].click) {
                    const auto f = extras[size_t(i)].click;
                    f();
                }
            }, 610 + k);
        }
        ly += 30;
    }
    // the mods
    // the empty state's note: 2 lines, 3 for a translation that needs them (the list ends a line higher then)
    int noteLines = notes.empty() ? 0 : 2;
    for (int i : notes)
        if (modsWrap(extras[size_t(i)].raw ? extras[size_t(i)].name : T(extras[size_t(i)].name), float(lw - 24),
                     [this](const std::string& q) { return rNoteWidth(q, 12.0f); }, 3).size() > 2) noteLines = 3;
    const int step = 26, rowH = 24, listBottom = bottom - (notes.empty() ? 0 : 42 + 16 * (noteLines - 2));
    const int visList = std::max(1, (listBottom - ly) / step), nList = int(list.size());
    modsListScroll_ = std::clamp(modsListScroll_, 0, std::max(0, nList - visList));
    const int sbw = nList > visList ? 12 : 0;
    for (int r = 0; r < std::min(visList, nList - modsListScroll_); ++r) {
        const int i = list[size_t(modsListScroll_ + r)];
        const Extra& e = extras[size_t(i)];
        const int y = ly + r * step;
        Widget* w = rWidget(x0 + 26, y, lw - 26 - sbw, rowH, &Frontend::drawRModItem, e.name);
        w->raw = true;
        w->id = int16_t(i);
        w->user = e.id == modsSel ? 1 : 0;
        w->value = e.value ? e.value() : std::string();
        w->seed = 40 + r;
        w->help = e.help;
        auto toggle = [this, i, after]() {
            if (extras[size_t(i)].click) {
                const auto f = extras[size_t(i)].click;
                f();
            }
            after();
        };
        // the mouse / a gun: the row selects, its check switches; the keys / a pad: the focus selects, Enter / A switches
        setHandlers(w, [this, i, toggle](Widget&) {
            if (handShown_)
                modsSelect(extras[size_t(i)].id);
            else
                toggle();
        }, &Frontend::hitRect);
        w->nav = true;
        w->left = []() {};
        w->right = [this]() { modsFocusSide(1); };
        Widget* box = rWidget(x0, y, 24, rowH, nullptr, "");
        box->help = e.help;
        setHandlers(box, [toggle](Widget&) { toggle(); }, &Frontend::hitRect);
    }
    if (nList > visList)
        scrollBar(root_, x0 + lw - 8, ly, 7, visList * step - 2, modsListScroll_, visList, nList, [this](int first) {
            modsListScroll_ = first;
            remakeMods();
        });
    for (int i : notes) {   // (the empty state, under the list: noteLines)
        std::string t;
        for (const std::string& l : modsWrap(extras[size_t(i)].raw ? extras[size_t(i)].name : T(extras[size_t(i)].name), float(lw - 24),
                                             [this](const std::string& q) { return rNoteWidth(q, 12.0f); }, noteLines))
            t += (t.empty() ? "" : "\n") + l;
        Widget* w = rWidget(x0, listBottom + 4, lw, 34 + 16 * (noteLines - 2), &Frontend::drawRNote, t);
        w->raw = true;
        w->user = 1;
        w->help = extras[size_t(i)].help;
    }
    // the panel: the card, then the controls (a pair side by side)
    int cy = top;
    if (card >= 0) {
        const Extra::Card& k = *extras[size_t(card)].card;
        const CardLines cl = cardLayout(k, float(dw), true, [this](const std::string& s, float sz) { return rNoteWidth(s, sz); },
                                        [this](const std::string& s, float w, float sz, int n) {
                                            return modsWrap(s, w, [this, sz](const std::string& q) { return rNoteWidth(q, sz); }, n);
                                        });
        Widget* w = rWidget(dx, cy, dw, int(std::ceil(cl.h)), &Frontend::drawRModCard, k.title);
        w->raw = true;
        w->id = int16_t(card);
        w->help = extras[size_t(card)].help;
        cy += int(std::ceil(cl.h)) + 8;
    }
    std::vector<std::pair<int, int>> lines;   // (row, its pair's row or -1)
    std::vector<std::string> noteText;        // (a note's line: a note wraps over lines of its own)
    for (size_t k = 0; k < pane.size(); ++k) {
        const int i = pane[k];
        const Extra& e = extras[size_t(i)];
        if (e.note) {
            for (const std::string& l : modsWrap(e.raw ? e.name : T(e.name), float(dw - 12 - 24), [this](const std::string& q) { return rNoteWidth(q, 12.0f); }, 3))
                lines.push_back({i, -1}), noteText.push_back(l);
            continue;
        }
        if (e.pair == 1 && k + 1 < pane.size() && extras[size_t(pane[k + 1])].pair == 2)
            lines.push_back({i, pane[++k]});
        else
            lines.push_back({i, -1});
        noteText.emplace_back();
    }
    const int visPane = std::max(1, (bottom - cy) / step), nPane = int(lines.size());
    modsPaneScroll_ = std::clamp(modsPaneScroll_, 0, std::max(0, nPane - visPane));
    const int psb = nPane > visPane ? 12 : 0;
    auto rowWidget = [&](int i, int x, int y, int w, const std::string& text) {
        const Extra& e = extras[size_t(i)];
        if (e.note) {
            Widget* n = rWidget(x, y, w, rowH, &Frontend::drawRNote, text);
            n->raw = true;
            n->user = 1;
            n->help = e.help;
            return;
        }
        const std::string off = e.off ? e.off() : std::string();
        const bool on = e.click && off.empty();
        Widget* r = rWidget(x, y, w, rowH, &Frontend::drawRRow, e.name);
        r->raw = e.raw;
        r->value = e.value ? e.value() : std::string();
        r->user = on ? 0 : 1;
        r->seed = e.choices.empty() && r->value != "On" && r->value != "Off" ? 2 : 0;   // (a count, not a choice: no chevron)
        r->help = !off.empty() ? off : e.help;
        rRowWidgets_.insert(r);
        if (!on)
            return;
        auto step1 = [this, i, after]() {
            if (extras[size_t(i)].click) {
                const auto f = extras[size_t(i)].click;
                f();
            }
            after();
        };
        setHandlers(r, [step1](Widget&) { step1(); }, &Frontend::hitRect);
        if (!r->value.empty()) {   // a value: Left the one before, Right the next
            r->left = [this, i, after]() {
                const auto f = extras[size_t(i)].clickBack ? extras[size_t(i)].clickBack : extras[size_t(i)].click;
                if (f) f();
                after();
            };
            r->right = step1;
        } else   // an action: Left back to the list
            r->left = [this]() { modsFocusSide(0); };
        r->nav = true;
    };
    for (int r = 0; r < std::min(visPane, nPane - modsPaneScroll_); ++r) {
        const auto [a, b] = lines[size_t(modsPaneScroll_ + r)];
        const int y = cy + r * step, w = dw - psb;
        if (b < 0)
            rowWidget(a, dx, y, w, noteText[size_t(modsPaneScroll_ + r)]);
        else {
            rowWidget(a, dx, y, (w - 8) / 2, std::string());
            rowWidget(b, dx + (w - 8) / 2 + 8, y, (w - 8) / 2, std::string());
        }
    }
    if (nPane > visPane)
        scrollBar(root_, dx + dw - 8, cy, 7, visPane * step - 2, modsPaneScroll_, visPane, nPane, [this](int first) {
            modsPaneScroll_ = first;
            remakeMods();
        });
    rScroll_ = [this, visList, nList, visPane, nPane](int dir) {   // (the focus's column moves)
        const bool pane2 = px_ >= rSplitX_;
        int& s = pane2 ? modsPaneScroll_ : modsListScroll_;
        const int to = std::clamp(s + dir, 0, std::max(0, pane2 ? nPane - visPane : nList - visList));
        if (to == s)
            return false;
        s = to;
        remakeMods();
        return true;
    };
    rHelp_[0] = px + pw / 2, rHelp_[1] = py + ph - 24, rHelp_[2] = pw - 60;
    remakePrompts(root_, extrasTab >= 0, [this]() {
        if (!handShown_ && rSplitX_ > 0 && px_ >= rSplitX_) {   // (in the panel: Back to the list first)
            modsFocusSide(0);
            return;
        }
        if (extrasExit) {
            const auto back = extrasExit;
            back();
        } else if (rowsFilter)
            screenMainMenu();
        else
            screenOptions();
    });
    if (remakeFirstFocus_ && !handShown_)
        modsFocusSide(0);
}

// the line between the columns
void Frontend::drawRModRule(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    const float S = ps_;
    for (int py = int(float(y) * S); py < int(float(y + hh) * S); ++py) {
        const float t = float(py) / S - float(y), fade = std::min({1.0f, t / 30.0f, (float(hh) - t) / 30.0f});
        for (int px = int(float(x) * S); px < int(float(x + ww) * S); ++px)
            rBlend(px, py, tint(0x8A1A14), 0.55f * fade);
    }
}

// a mod on the list: its check (left of the widget), its name, its kind tag at the right, a warning flag before the tag; the
// selected one on a dark red band, the focus as the settings rows'
void Frontend::drawRModItem(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    if (w.id < 0 || size_t(w.id) >= extras.size())
        return;
    const Extra& e = extras[size_t(w.id)];
    const bool lit = (w.flags & 0x40000) != 0, sel = w.user == 1, on = w.value == "On";
    const float S = ps_;
    if (sel || lit)   // the selected one: a band; the focus: brighter, with the mark at its left
        for (int py = int(float(y) * S); py < int(float(y + hh) * S); ++py)
            for (int px = int(float(x - 26) * S); px < int(float(x + ww) * S); ++px) {
                const float t = (float(px) / S - float(x - 26)) / float(ww + 26);
                rBlend(px, py, tint(0x7A0A08), (lit ? 0.5f : 0.3f) * (1.0f - t * 0.7f));
            }
    if (lit)
        for (int py = int(float(y + 2) * S); py < int(float(y + hh - 2) * S); ++py)
            for (int px = int(float(x - 33) * S); px < int(float(x - 30) * S); ++px)
                rBlend(px, py, tint(0xD0180E), 0.95f);
    // the check: a small box, the handprint when On (the settings' switch)
    const float bx = float(x - 22), by = float(y + hh / 2) - 8.0f;
    for (int py = int(by * S); py < int((by + 16) * S); ++py)
        for (int px = int(bx * S); px < int((bx + 16) * S); ++px) {
            const float ux = float(px) / S - bx, uy = float(py) / S - by;
            const bool edge = ux < 1.2f || uy < 1.2f || ux > 14.8f || uy > 14.8f;
            rBlend(px, py, edge ? 0xB8B0A8 : 0x140C0A, edge ? 0.9f : 0.7f);
        }
    if (on)
        rHand(bx + 8.0f, by + 8.0f, 15.0f, true);
    // the tag and the flag at the right (small), the name in the rest
    const RawText raw(this);
    float right = float(x + ww - 4);
    if (!e.tag.empty()) {
        rText(e.tag, right, float(y) + (float(hh) - 9.0f) / 2, 9.0f, kTag, 2, 0.0f, w.seed, 0);
        right -= rTextWidthRaw(e.tag, 9.0f) + 8.0f;
    }
    if (!e.flag.empty()) {
        rText(e.flag, right, float(y) + (float(hh) - 9.0f) / 2, 9.0f, tint(kWarn), 2, 0.0f, w.seed, kTxShadow);
        right -= rTextWidthRaw(e.flag, 9.0f) + 8.0f;
    }
    const float th = 14.0f;
    std::string name = util::utf8Fit(w.text, "...", [&](const std::string& q) { return rTextWidthRaw(q, th) <= right - float(x + 4); });
    rText(name, float(x + 4), float(y) + (float(hh) - th) / 2, th, lit ? kRowLit : on ? kRowText : kRowOff, 0, 0.06f, w.seed + 1,
          kTxOutline | kTxShadow);
}

// the selected mod's card: its picture (the game's logo on a dark plate when it has none), then at its right the name, the
// author / version and what it changes; under them the description and the warnings
void Frontend::drawRModCard(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    if (w.id < 0 || size_t(w.id) >= extras.size() || !extras[size_t(w.id)].card)
        return;
    const Extra::Card& k = *extras[size_t(w.id)].card;
    const CardLines cl = cardLayout(k, float(ww), true, [this](const std::string& s, float sz) { return rNoteWidth(s, sz); },
                                    [this](const std::string& s, float wd, float sz, int n) {
                                        return modsWrap(s, wd, [this, sz](const std::string& q) { return rNoteWidth(q, sz); }, n);
                                    });
    const float S = ps_, fx = float(x), fy = float(y);
    for (int py = int((fy - 2) * S); py < int((fy + cl.picH + 2) * S); ++py)   // (its frame)
        for (int px = int((fx - 2) * S); px < int((fx + cl.picW + 2) * S); ++px)
            rBlend(px, py, 0x0C0808, 1.0f);
    if (const PreviewPic* p = modsPicture(k.picture)) {
        const float a = float(p->w) / float(p->h), fit = cl.picW / cl.picH;   // (its own shape, centred in the frame)
        const float iw = a > fit ? cl.picW : cl.picH * a, ih = a > fit ? cl.picW / a : cl.picH;
        rImage(p->rgba, p->w, p->h, fx + (cl.picW - iw) / 2, fy + (cl.picH - ih) / 2, iw, ih, 1.0f);
    } else {
        for (int py = int(fy * S); py < int((fy + cl.picH) * S); ++py)
            for (int px = int(fx * S); px < int((fx + cl.picW) * S); ++px)
                rBlend(px, py, 0x1C1414, 1.0f);
        if (logoW_ > 0) {
            const float lw = cl.picW * 0.8f, lh = std::min(cl.picH * 0.8f, lw * float(logoH_) / float(logoW_)), lw2 = lh * float(logoW_) / float(logoH_);
            rImage(logo_, logoW_, logoH_, fx + (cl.picW - lw2) / 2, fy + (cl.picH - lh) / 2, lw2, lh, 0.35f);
        }
    }
    const RawText raw(this);
    const float tx = fx + cl.picW + 10.0f, tw = float(ww) - cl.picW - 10.0f;
    float th = 17.0f;
    if (const float t = rTextWidthRaw(k.title, th); t > tw) th = std::max(10.0f, th * tw / t);
    rText(util::utf8Fit(k.title, "...", [&](const std::string& q) { return rTextWidthRaw(q, th) <= tw; }), tx, fy, th, kRowLit, 0, 0.08f, 71,
          kTxOutline | kTxShadow);
    rNoteText(util::utf8Fit(k.byline, "...", [&](const std::string& q) { return rNoteWidth(q, 11.0f) <= tw; }), tx, fy + 22.0f, 11.0f, kNote);
    float ly = fy + 40.0f;
    for (const std::string& l : cl.changes)
        rNoteText(l, tx, ly, 11.0f, kTag), ly += 14.0f;
    ly = fy + std::max(cl.picH, 40.0f + float(cl.changes.size()) * 14.0f) + 6.0f;
    for (const std::string& l : cl.about)
        rNoteText(l, fx, ly, 12.0f, kNote), ly += 15.0f;
    if (!cl.warn.empty())
        ly += 4.0f;
    for (const std::string& l : cl.warn) {
        for (int py = int((ly + 2) * S); py < int((ly + 12) * S); ++py)   // (a red mark before each line)
            for (int px = int((fx + 1) * S); px < int((fx + 4) * S); ++px)
                rBlend(px, py, tint(kWarn), 0.9f);
        rNoteText(l, fx + 10.0f, ly, 12.0f, tint(0xF06A5E)), ly += 15.0f;
    }
}

// ---- Classic (the 1998 PC menu: 640 x 480, the PC's fonts, the hand) ----
// classicfont: another script's letters as high as the row font's capitals drawn at capPx, on the same baseline (never
// smaller than the small font's). Before, they were the small font in one grey whatever the size and the colour: every
// row of the Classic pages looked switched off, and the lit, chosen and greyed rows alike
float Frontend::cScaledEm(float capPx, const render::TtfText* tf, float* baseline) const
{
    static float top = -1, bottom = 1;   // the 'A' in its box: its first / last drawn row, parts of the box's height
    if (top < 0) {
        const int g = glyph('A', 0x20000), w = spr_.width(g), h = std::max(1, spr_.height(g));
        const std::vector<uint8_t> img = spr_.image(g);
        int first = h, last = -1;
        for (int j = 0; j < h && img.size() >= size_t(w) * size_t(h) * 4; ++j)
            for (int i = 0; i < w; ++i) {
                const uint8_t* p = &img[(size_t(j) * size_t(w) + size_t(i)) * 4];
                if (p[3] && 0.3f * p[0] + 0.59f * p[1] + 0.11f * p[2] > 96.0f) first = std::min(first, j), last = std::max(last, j);
            }
        top = last < 0 ? 0.0f : float(first) / float(h), bottom = last < 0 ? 1.0f : float(last + 1) / float(h);
    }
    if (baseline)
        *baseline = capPx * bottom;
    return std::max(classicEm(0x800000, spr_.height(glyph('A', 0x800000)), tf), lang::pxForCap(capPx * (bottom - top), tf));
}

int Frontend::cScaledWidth(const std::string& s, float capPx)
{
    if (const render::TtfText* tf = lang::fontFor(s))
        return int(std::ceil(tf->width(s, cScaledEm(capPx, tf))));
    const float capH = float(std::max(1, spr_.height(glyph(uint8_t(0x41), 0x20000)))), k = capPx / capH;
    float sum = 0;
    for (const char ch : lang::plain(s) ? s : pcBytes(s)) {
        const int g = ch == ' ' ? 0 : glyph(uint8_t(ch), 0x20000);
        sum += (g ? float(spr_.width(g) + 1) : 8.0f) * k;
    }
    return int(std::ceil(sum));
}

// the row font's mixed-case serif scaled to capPx (the whole font box: the capitals' height), smooth, in rgb scaled by the font's
// own shading (modpage3's notes; modsui: the Mods page's texts); y: the box's top
void Frontend::cScaledText(const std::string& s, int x, int y, float capPx, uint32_t rgb)
{
    if (!canvas_)
        return;
    if (const render::TtfText* tf = lang::fontFor(s)) {   // another script: the language's font, a dark edge at its right and under it
        float base = 0;
        const float em = cScaledEm(capPx, tf, &base);
        std::vector<uint8_t>& c = *canvas_;
        for (int pass = 0; pass < 2; ++pass)
            tf->draw(s, em, float(x + (pass ? 0 : 1)), float(y) + base + (pass ? 0.0f : 1.0f), [&](int px, int py, float a) {
                if (px < 0 || py < 0 || px >= cw_ || py >= int(kHeight))
                    return;
                uint8_t* d = &c[(size_t(py) * size_t(cw_) + size_t(px)) * 4];
                const float t[3] = {pass ? float((rgb >> 16) & 255) : 0.0f, pass ? float((rgb >> 8) & 255) : 0.0f, pass ? float(rgb & 255) : 0.0f};
                for (int q = 0; q < 3; ++q)
                    d[q] = uint8_t(std::clamp(float(d[q]) + (t[q] - float(d[q])) * a * (pass ? 1.0f : 0.8f), 0.0f, 255.0f));
                d[3] = 255;
            });
        return;
    }
    const float capH = float(std::max(1, spr_.height(glyph(uint8_t(0x41), 0x20000)))), k = capPx / capH;
    const std::string b = lang::plain(s) ? s : pcBytes(s);
    float gx = float(x);
    const int top = y;
    for (const char ch : b) {
        const int g = ch == ' ' ? 0 : glyph(uint8_t(ch), 0x20000);
        if (!g) {
            gx += 8.0f * k;
            continue;
        }
        const std::vector<uint8_t> img = spr_.image(g);
        const int iw = spr_.width(g), ih = spr_.height(g);
        if (iw > 0 && ih > 0 && img.size() >= size_t(iw) * size_t(ih) * 4) {
            const int ow = int(std::ceil(float(iw) * k)), oh = int(std::ceil(float(ih) * k));
            for (int j = 0; j < oh; ++j)
                for (int i = 0; i < ow; ++i) {
                    const float sx = (float(i) + 0.5f) / k - 0.5f, sy = (float(j) + 0.5f) / k - 0.5f;
                    const int x0i = int(std::floor(sx)), y0i = int(std::floor(sy));
                    float a = 0, lum = 0;
                    for (int q = 0; q < 4; ++q) {
                        const int cx = x0i + (q & 1), cy = y0i + (q >> 1);
                        if (cx < 0 || cy < 0 || cx >= iw || cy >= ih)
                            continue;
                        const float fx = sx - float(x0i), fy = sy - float(y0i);
                        const float wt = ((q & 1) ? fx : 1 - fx) * ((q >> 1) ? fy : 1 - fy);
                        const uint8_t* p = &img[(size_t(cy) * size_t(iw) + size_t(cx)) * 4];
                        if (p[3]) {
                            a += wt;
                            lum += wt * (0.3f * p[0] + 0.59f * p[1] + 0.11f * p[2]) / 255.0f;
                        }
                    }
                    const int dx = int(gx) + i, dy = top + j;
                    if (a < 0.04f || dx < 0 || dx >= cw_ || dy < 0 || dy >= int(kHeight))
                        continue;
                    lum /= a;
                    const float c = 0.45f + 0.55f * lum;
                    uint8_t* d = &(*canvas_)[(size_t(dy) * cw_ + size_t(dx)) * 4];
                    const float al = std::min(1.0f, a);
                    const float t[3] = {float((rgb >> 16) & 255) * c, float((rgb >> 8) & 255) * c, float(rgb & 255) * c};
                    for (int q = 0; q < 3; ++q)
                        d[q] = uint8_t(std::clamp(float(d[q]) + (t[q] - float(d[q])) * al, 0.0f, 255.0f));
                    d[3] = 255;
                }
        }
        gx += float(iw + 1) * k;
    }
}

namespace {
// a rectangle on the Classic canvas (cw x 480), blended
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
} // namespace

void Frontend::classicMods()
{
    screen_ = 100;
    freeTree();
    cRows_.clear();   // (no dropdowns: the values step)
    cdRow_ = -1;
    Widget* root = widgetNew();
    root_ = root;
    setRect(root, 0, 0, 0, 0);
    setImage(root, 0xD1, -1, 0x20000A);   // the hall, as every Classic settings page
    Widget* title = widgetNew();
    addChild(root, title);
    setText(title, extrasTitle, 0x10020);
    setRect(title, 0, 0x14, 0, 0);
    if (extrasTab >= 0)
        tabStrip(root, 0x3A, extrasTab);
    const int x0 = (cw_ - kWidth) / 2 + 20, lw = 266, split = x0 + lw + 8, dx = split + 10, dw = x0 + 600 - dx, top = 0x5C, bottom = 0x196;
    auto add = [&](int x, int y, int w, int h, void (Frontend::*draw)(Widget&)) {
        Widget* wd = widgetNew();
        addChild(root, wd);
        setRect(wd, x, y, w, h);
        wd->draw = draw;
        wd->flags |= 0x100;
        return wd;
    };
    std::vector<int> buttons, list, notes, pane;
    int card = -1;
    for (int i = 0; i < int(extras.size()); ++i) {
        const Extra& e = extras[size_t(i)];
        if (e.col == 1) {
            if (e.card) card = i;
            else pane.push_back(i);
        } else if (!e.id.empty())
            list.push_back(i);
        else if (e.note)
            notes.push_back(i);
        else
            buttons.push_back(i);
    }
    auto after = [this]() { modsRefresh(); };
    // the list: the folder / log buttons, the mods
    int ly = top;
    if (!buttons.empty()) {
        const int nb = int(buttons.size());
        int bw = (lw - 6 * (nb - 1)) / nb;
        bool stacked = false;   // a translation wider than its button ("Открыть папку модов"): one under the other
        for (const int i : buttons) stacked = stacked || cScaledWidth(T(extras[size_t(i)].name), 11.0f) > bw - 4;
        if (stacked) bw = lw;
        for (int k = 0; k < nb; ++k) {
            const int i = buttons[size_t(k)];
            Widget* b = add(x0 + (stacked ? 0 : k * (bw + 6)), ly + (stacked ? k * 20 : 0), bw, 18, &Frontend::drawCModBtn);
            b->text = extras[size_t(i)].name;
            b->help = extras[size_t(i)].help;
            setHandlers(b, [this, i](Widget&) {
                walking_ = false;
                if (extras[size_t(i)].click) {
                    const auto f = extras[size_t(i)].click;
                    f();
                }
            }, &Frontend::hitRect);
        }
        ly += 24 + (stacked ? 20 * (nb - 1) : 0);
    }
    int noteLines = notes.empty() ? 0 : 2;
    for (int i : notes)
        if (modsWrap(extras[size_t(i)].raw ? extras[size_t(i)].name : T(extras[size_t(i)].name), float(lw - 4),
                     [this](const std::string& q) { return float(cScaledWidth(q, 10.0f)); }, 3).size() > 2) noteLines = 3;
    const int step = 20, rowH = 18, listBottom = bottom - (notes.empty() ? 0 : 32 + 14 * (noteLines - 2));
    const int visList = std::max(1, (listBottom - ly) / step), nList = int(list.size());
    modsListScroll_ = std::clamp(modsListScroll_, 0, std::max(0, nList - visList));
    const int sbw = nList > visList ? 10 : 0;
    for (int r = 0; r < std::min(visList, nList - modsListScroll_); ++r) {
        const int i = list[size_t(modsListScroll_ + r)];
        const Extra& e = extras[size_t(i)];
        const int y = ly + r * step;
        Widget* w = add(x0 + 20, y, lw - 20 - sbw, rowH, &Frontend::drawCModItem);
        w->id = int16_t(i);
        w->user = e.id == modsSel ? 1 : 0;
        w->value = e.value ? e.value() : std::string();
        w->help = e.help;
        setHandlers(w, [this, i](Widget&) { walking_ = false; modsSelect(extras[size_t(i)].id); }, &Frontend::hitRect);
        Widget* box = add(x0, y, 18, rowH, nullptr);
        box->help = e.help;
        setHandlers(box, [this, i, after](Widget&) {
            if (extras[size_t(i)].click) {
                const auto f = extras[size_t(i)].click;
                f();
            }
            after();
        }, &Frontend::hitRect);
    }
    if (nList > visList)
        scrollBar(root, x0 + lw - 7, ly, 6, visList * step - 2, modsListScroll_, visList, nList, [this](int first) {
            modsListScroll_ = first;
            classicMods();
        });
    for (int i : notes) {
        int k = 0;
        for (const std::string& l : modsWrap(extras[size_t(i)].raw ? extras[size_t(i)].name : T(extras[size_t(i)].name), float(lw - 4),
                                             [this](const std::string& q) { return float(cScaledWidth(q, 10.0f)); }, noteLines)) {
            Widget* w = add(x0, listBottom + 2 + 14 * k++, lw, 14, &Frontend::drawCModRow);
            w->id = int16_t(i);
            w->text = l;
            w->help = extras[size_t(i)].help;
        }
    }
    // the line between the columns
    Widget* rule = add(split - 1, top, 2, bottom - top, nullptr);
    rule->draw = &Frontend::drawCModBtn;
    rule->user = 1;
    // the panel
    int cy = top;
    if (card >= 0) {
        const Extra::Card& k = *extras[size_t(card)].card;
        const CardLines cl = cardLayout(k, float(dw), false, nullptr, [this](const std::string& s, float w, float sz, int n) {
            return modsWrap(s, w, [this, sz](const std::string& q) { return float(cScaledWidth(q, sz)); }, n);
        });
        Widget* w = add(dx, cy, dw, int(std::ceil(cl.h)), &Frontend::drawCModCard);
        w->id = int16_t(card);
        w->help = extras[size_t(card)].help;
        cy += int(std::ceil(cl.h)) + 6;
    }
    std::vector<std::pair<int, int>> lines;
    std::vector<std::string> noteText;   // (a note's line: a note wraps over lines of its own)
    for (size_t k = 0; k < pane.size(); ++k) {
        const int i = pane[k];
        const Extra& e = extras[size_t(i)];
        if (e.note) {
            for (const std::string& l : modsWrap(e.raw ? e.name : T(e.name), float(dw - 10 - 4), [this](const std::string& q) { return float(cScaledWidth(q, 10.0f)); }, 3))
                lines.push_back({i, -1}), noteText.push_back(l);
            continue;
        }
        if (e.pair == 1 && k + 1 < pane.size() && extras[size_t(pane[k + 1])].pair == 2)
            lines.push_back({i, pane[++k]});
        else
            lines.push_back({i, -1});
        noteText.emplace_back();
    }
    const int visPane = std::max(1, (bottom - cy) / step), nPane = int(lines.size());
    modsPaneScroll_ = std::clamp(modsPaneScroll_, 0, std::max(0, nPane - visPane));
    const int psb = nPane > visPane ? 10 : 0;
    auto rowWidget = [&](int i, int x, int y, int w, const std::string& text) {
        const Extra& e = extras[size_t(i)];
        Widget* r = add(x, y, w, rowH, &Frontend::drawCModRow);
        r->id = int16_t(i);
        r->text = text;   // (a note's line)
        r->id = int16_t(i);
        const std::string off = e.off ? e.off() : std::string();
        r->help = !off.empty() ? off : e.help;
        if (e.note || !e.click || !off.empty())
            return;
        setHandlers(r, [this, i, after](Widget&) {
            if (extras[size_t(i)].click) {
                const auto f = extras[size_t(i)].click;
                f();
            }
            after();
        }, &Frontend::hitRect);
    };
    for (int r = 0; r < std::min(visPane, nPane - modsPaneScroll_); ++r) {
        const auto [a, b] = lines[size_t(modsPaneScroll_ + r)];
        const int y = cy + r * step, w = dw - psb;
        if (b < 0)
            rowWidget(a, dx, y, w, noteText[size_t(modsPaneScroll_ + r)]);
        else {
            rowWidget(a, dx, y, (w - 8) / 2, std::string());
            rowWidget(b, dx + (w - 8) / 2 + 8, y, (w - 8) / 2, std::string());
        }
    }
    if (nPane > visPane)
        scrollBar(root, dx + dw - 7, cy, 6, visPane * step - 2, modsPaneScroll_, visPane, nPane, [this](int first) {
            modsPaneScroll_ = first;
            classicMods();
        });
    rSplitX_ = split;   // (the wheel: the column under the hand)
    // Exit, as every Classic settings page
    Widget* ex = widgetNew();
    addChild(root, ex);
    setRect(ex, x0, 0x19A, 0, 24);
    setLabel(ex, 0x24, 0x20020);
    ex->help = "Back to Options (Escape)";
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

// the folder / log buttons (a dark box, its edge yellow under the hand), and (user 1) the line between the columns
void Frontend::drawCModBtn(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    if (w.user == 1) {
        cFill(*canvas_, cw_, x, y, ww, hh, 0x6A1A14, 0.7f);
        return;
    }
    const bool lit = (w.flags & 0x40000) != 0;
    cFill(*canvas_, cw_, x, y, ww, hh, lit ? kCLit : 0x908880, 1.0f);
    cFill(*canvas_, cw_, x + 1, y + 1, ww - 2, hh - 2, 0x100C0C, 1.0f);
    const std::string t = T(w.text);
    const int tw = cScaledWidth(t, 11.0f);
    cScaledText(t, x + std::max(2, (ww - tw) / 2), y + (hh - 11) / 2, 11.0f, lit ? kCLit : kCText);
}

void Frontend::drawCModItem(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    if (w.id < 0 || size_t(w.id) >= extras.size())
        return;
    const Extra& e = extras[size_t(w.id)];
    const bool lit = (w.flags & 0x40000) != 0, sel = w.user == 1, on = w.value == "On";
    if (sel)
        cFill(*canvas_, cw_, x - 20, y, ww + 20, hh, 0x5A1210, 0.75f);
    // the check: a box, a red mark when On
    cFill(*canvas_, cw_, x - 17, y + 3, 12, 12, 0xA09890, 1.0f);
    cFill(*canvas_, cw_, x - 16, y + 4, 10, 10, 0x100C0C, 1.0f);
    if (on)
        cFill(*canvas_, cw_, x - 14, y + 6, 6, 6, 0xD02018, 1.0f);
    int right = x + ww - 2;
    if (!e.tag.empty()) {
        const int tw = cScaledWidth(e.tag, 9.0f);
        cScaledText(e.tag, right - tw, y + (hh - 9) / 2 + 1, 9.0f, kCTag);
        right -= tw + 6;
    }
    if (!e.flag.empty()) {
        const int tw = cScaledWidth(e.flag, 9.0f);
        cScaledText(e.flag, right - tw, y + (hh - 9) / 2 + 1, 9.0f, kCWarn);
        right -= tw + 6;
    }
    const std::string name = util::utf8Fit(e.name, "...", [&](const std::string& q) { return x + 2 + cScaledWidth(q, 13.0f) <= right; });
    cScaledText(name, x + 2, y + (hh - 13) / 2, 13.0f, lit ? kCLit : on || sel ? kCText : kCOff);
}

// a control on the panel: its label, its value at the right (On / Off: the check), grey when it does nothing now; a note: a
// line of small dim text
void Frontend::drawCModRow(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    if (w.id < 0 || size_t(w.id) >= extras.size())
        return;
    const Extra& e = extras[size_t(w.id)];
    if (e.note) {
        const std::string t = util::utf8Fit(!w.text.empty() ? w.text : e.raw ? e.name : T(e.name), "...", [&](const std::string& q) { return cScaledWidth(q, 10.0f) <= ww - 4; });
        cScaledText(t, x + 2, y + (hh - 10) / 2, 10.0f, kCNote);
        return;
    }
    const bool lit = (w.flags & 0x40000) != 0;
    const std::string off = e.off ? e.off() : std::string();
    const bool on = e.click && off.empty();
    const uint32_t col = !on ? kCOff : lit ? kCLit : kCText;
    std::string v = e.value ? e.value() : std::string();
    int right = x + ww - 2;
    if (v == "On" || v == "Off") {
        cFill(*canvas_, cw_, right - 12, y + 3, 12, 12, 0xA09890, 1.0f);
        cFill(*canvas_, cw_, right - 11, y + 4, 10, 10, 0x100C0C, 1.0f);
        if (v == "On")
            cFill(*canvas_, cw_, right - 9, y + 6, 6, 6, 0xD02018, 1.0f);
        right -= 18;
    } else if (!v.empty()) {
        v = e.choices.empty() ? T(v) : "< " + T(v) + " >";   // (a choice: its arrows; a count: as it is)
        const int vw = std::min(cScaledWidth(v, 12.0f), ww / 2);
        v = util::utf8Fit(v, "...", [&](const std::string& q) { return cScaledWidth(q, 12.0f) <= vw; });
        cScaledText(v, right - vw, y + (hh - 12) / 2, 12.0f, col);
        right -= vw + 8;
    } else if (on)   // an action: framed, as the buttons
        cFill(*canvas_, cw_, x, y + hh - 1, ww, 1, lit ? kCLit : 0x5A524C, 1.0f);
    const std::string label = util::utf8Fit(e.raw ? e.name : T(e.name), "...", [&](const std::string& q) { return x + 2 + cScaledWidth(q, 13.0f) <= right; });
    const int lx = v.empty() && !(e.value && (e.value() == "On" || e.value() == "Off")) && e.pair ? x + std::max(2, (ww - cScaledWidth(label, 13.0f)) / 2) : x + 2;
    cScaledText(label, lx, y + (hh - 13) / 2, 13.0f, col);
}

void Frontend::drawCModCard(Widget& w)
{
    int x, y, ww, hh;
    absRect(w, x, y, ww, hh);
    if (w.id < 0 || size_t(w.id) >= extras.size() || !extras[size_t(w.id)].card)
        return;
    const Extra::Card& k = *extras[size_t(w.id)].card;
    const CardLines cl = cardLayout(k, float(ww), false, nullptr, [this](const std::string& s, float wd, float sz, int n) {
        return modsWrap(s, wd, [this, sz](const std::string& q) { return float(cScaledWidth(q, sz)); }, n);
    });
    const int pw = int(cl.picW), ph = int(cl.picH);
    cFill(*canvas_, cw_, x - 1, y - 1, pw + 2, ph + 2, 0x908880, 1.0f);
    cFill(*canvas_, cw_, x, y, pw, ph, 0x181212, 1.0f);
    auto blit = [&](const std::vector<uint8_t>& rgba, int iw, int ih, int bx, int by, int bw, int bh, float alpha) {
        for (int j = 0; j < bh; ++j)
            for (int i = 0; i < bw; ++i) {
                const int sx = std::min(iw - 1, i * iw / std::max(1, bw)), sy = std::min(ih - 1, j * ih / std::max(1, bh));
                const uint8_t* s = &rgba[(size_t(sy) * size_t(iw) + size_t(sx)) * 4];
                const int px = bx + i, py = by + j;
                if (px < 0 || py < 0 || px >= cw_ || py >= int(kHeight))
                    continue;
                uint8_t* d = &(*canvas_)[(size_t(py) * size_t(cw_) + size_t(px)) * 4];
                const float a = float(s[3]) / 255.0f * alpha;
                for (int q = 0; q < 3; ++q)
                    d[q] = uint8_t(float(d[q]) + (float(s[q]) - float(d[q])) * a);
            }
    };
    if (const PreviewPic* p = modsPicture(k.picture)) {
        const float a = float(p->w) / float(p->h), fit = cl.picW / cl.picH;
        const int iw = int(a > fit ? cl.picW : cl.picH * a), ih = int(a > fit ? cl.picW / a : cl.picH);
        blit(p->rgba, p->w, p->h, x + (pw - iw) / 2, y + (ph - ih) / 2, iw, ih, 1.0f);
    } else {
        loadLogo();   // (the game's logo, dim: no picture)
        const std::vector<uint8_t>& logo = logo_;
        const int lw0 = logoW_, lh0 = logoH_;
        if (lw0 > 0 && lh0 > 0 && logo.size() >= size_t(lw0) * size_t(lh0) * 4) {
            const int lh = std::min(ph * 8 / 10, pw * 8 / 10 * lh0 / lw0), lw = lh * lw0 / lh0;
            blit(logo, lw0, lh0, x + (pw - lw) / 2, y + (ph - lh) / 2, lw, lh, 0.35f);
        }
    }
    const int tx = x + pw + 10, tw = ww - pw - 10;
    cScaledText(util::utf8Fit(k.title, "...", [&](const std::string& q) { return cScaledWidth(q, 15.0f) <= tw; }), tx, y, 15.0f, kCText);
    cScaledText(util::utf8Fit(k.byline, "...", [&](const std::string& q) { return cScaledWidth(q, 10.0f) <= tw; }), tx, y + 19, 10.0f, kCNote);
    int ly = y + 34;
    for (const std::string& l : cl.changes)
        cScaledText(l, tx, ly, 10.0f, kCTag), ly += 13;
    ly = y + int(std::max(cl.picH, 34.0f + float(cl.changes.size()) * 13.0f)) + 6;
    for (const std::string& l : cl.about)
        cScaledText(l, x, ly, 11.0f, kCNote), ly += 14;
    if (!cl.warn.empty())
        ly += 4;
    for (const std::string& l : cl.warn) {
        cFill(*canvas_, cw_, x + 1, ly + 2, 3, 9, kCWarn, 1.0f);
        cScaledText(l, x + 10, ly, 11.0f, kCWarn), ly += 14;
    }
}

} // namespace hotd::game
