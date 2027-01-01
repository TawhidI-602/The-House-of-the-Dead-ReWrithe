// The Character Creator's page (game/creator_view.h; user 12-22, "Build it"), both menu styles: the parts at the left, the
// character standing in the middle (the host draws it in creatorStage: Gallery::overlay), the choices at the right.
// Remake: one torn panel with a paper title and buttons, thin red dividers, tilted photographs, the menu's scroll bar.
// Classic: the same places on the PC's 640 x 480 page, with its font, boxes and yellow. The mouse, the keys (the focus: the
// lines of the list pick as it moves, Right to the choices, Left back), a pad and touch
#include "game/frontend.h"
#include "game/grid_pick.h"
#include "game/hsv.h"
#include "game/lang.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace hotd::game {

namespace {
using V = CreatorView;
constexpr size_t kChipRow = 5;   // (more: two rows)
constexpr int kTabId = 50;   // (a tab's widget id: over the chips' own)
constexpr uint32_t kCream = 0xE0D8CC, kDim = 0xB4A99C, kWhite = 0xFFFFFF, kInk = 0xC41E16, kTitleInk = 0xD0241A, kOffInk = 0x5E5650;
constexpr uint32_t kCText = 0xD8D0C8, kCLit = 0xF0D048, kCOff = 0x707070, kCNote = 0x9A938C;   // (Classic: the Mods page's)
constexpr float kTilt[12] = {0, 1.5f, -1.4f, -1.1f, 1.2f, -1.6f, 1.0f, 1.6f, -0.9f, -1.3f, 1.4f, -1.2f};   // (degrees)

float cl01(float v) { return std::clamp(v, 0.0f, 1.0f); }

// a picture's color at (u, v) of its pixels, bilinear, premultiplied (a 0..1; rgb 0..255)
void sample(const std::vector<uint8_t>& px, int w, int h, float u, float v, float out[4])
{
    out[0] = out[1] = out[2] = out[3] = 0;
    u -= 0.5f, v -= 0.5f;
    const int u0 = int(std::floor(u)), v0 = int(std::floor(v));
    const float fu = u - float(u0), fv = v - float(v0);
    for (int k = 0; k < 4; ++k) {
        const int x = u0 + (k & 1), y = v0 + (k >> 1);
        if (x < 0 || y < 0 || x >= w || y >= h) continue;
        const uint8_t* s = &px[(size_t(y) * size_t(w) + size_t(x)) * 4];
        const float a = ((k & 1) ? fu : 1 - fu) * ((k >> 1) ? fv : 1 - fv) * float(s[3]) / 255.0f;
        out[0] += float(s[0]) * a, out[1] += float(s[1]) * a, out[2] += float(s[2]) * a, out[3] += a;
    }
}
}   // namespace

// a text in the page's style: x its left / middle / right (align 0 / 1 / 2), h its capitals, shrunk to `room` units
void Frontend::creatorText(const std::string& s, float x, float y, float h, uint32_t rgb, int align, float room, bool raw, int fx)
{
    if (s.empty())
        return;
    const std::string t = raw ? s : T(s);
    if (sc_ == 1) {
        float cap = h * 0.94f;
        int w = cScaledWidth(t, cap);
        while (room > 0 && float(w) > room && cap > 6.5f)
            cap -= 0.5f, w = cScaledWidth(t, cap);
        cScaledText(t, int(x) - (align == 1 ? w / 2 : align == 2 ? w : 0), int(y + (h - cap) / 2), cap, rgb);
        return;
    }
    const RawText keep(this);
    float th = h;
    if (const float w = rTextWidthRaw(t, th); room > 0 && w > room)
        th = std::max(5.5f, th * room / w);
    if (langCheck && room > 0 && rTextWidthRaw(t, th) > room + 2.0f)
        langOverflow(t, int(x), int(rTextWidthRaw(t, th)), int(room), nullptr);
    rText(t, x, y + (h - th) / 2, th, rgb, align, 0.05f, 7, fx < 0 ? kTxOutline | kTxShadow : fx);
}

void Frontend::creatorRect(float x, float y, float w, float h, uint32_t rgb, float a0, float a1)
{
    const float S = sc_ == 1 ? 1.0f : ps_;
    const int X0 = int(std::lround(x * S)), X1 = std::max(X0 + 1, int(std::lround((x + w) * S)));
    const int Y0 = int(std::lround(y * S)), Y1 = std::max(Y0 + 1, int(std::lround((y + h) * S)));
    for (int py = Y0; py < Y1; ++py)
        for (int px = X0; px < X1; ++px)
            rangePut(px, py, rgb, a0 + (a1 - a0) * float(px - X0) / float(std::max(1, X1 - X0)));
}

void Frontend::creatorFrame(float x, float y, float w, float h, float t, uint32_t rgb, float a)
{
    creatorRect(x, y, w, t, rgb, a, a), creatorRect(x, y + h - t, w, t, rgb, a, a);
    creatorRect(x, y + t, t, h - 2 * t, rgb, a, a), creatorRect(x + w - t, y + t, t, h - 2 * t, rgb, a, a);
}

// ---- the page ----
void Frontend::screenCreator()
{
    cv_ = creator ? creator() : CreatorView{};
    const V& v = cv_;
    const bool classic = style != kStyleRemake;
    const std::string key = "set|creator|" + v.key;
    if (key != creatorKey_)   // (another character, the list: from its top; the current choice in view)
        creatorKey_ = key, creatorListScroll_ = 0, creatorPart_ = -1;
    if (classic) {
        screen_ = 100;
        freeTree();
        root_ = widgetNew();
        setRect(root_, 0, 0, 0, 0);
        setImage(root_, 0xD1, -1, 0x20000A);
    } else {
        remakeBegin(100, key);
        rebuild_ = [this]() { screenCreator(); };
        root_->user = 1;
        rGrid_ = true;
    }
    cl_ = creatorLayout(cw_, classic);
    const CreatorLayout& l = cl_;
    rPanel_[0] = l.px, rPanel_[1] = l.py, rPanel_[2] = l.pw, rPanel_[3] = l.ph;
    creatorFloor = l.floorY(), creatorUnder = l.under();
    creatorStage[0] = l.sx, creatorStage[1] = l.sy, creatorStage[2] = l.sw, creatorStage[3] = l.sh;
    auto add = [&](int x, int y, int w, int h, void (Frontend::*draw)(Widget&), int id = -1) {
        Widget* wd = widgetNew();
        addChild(root_, wd);
        setRect(wd, x, y, w, h);
        wd->draw = draw;
        wd->flags |= 0x100;
        wd->id = int16_t(id);
        return wd;
    };
    auto act = [&](Widget* w, std::function<void()> f, const std::string& help) {
        w->help = help;
        if (!f) return;
        w->nav = true;
        setHandlers(w, [this, f](Widget&) {
            walking_ = false;
            f();
        }, &Frontend::hitRect);
    };
    rHome_ = nullptr;

    // the left list
    const int np = int(v.parts.size());
    const int visP = std::min(np, l.rows);
    if (v.part >= 0 && v.part != creatorPart_)
        creatorListScroll_ = gridpick::scrollTo(creatorListScroll_, v.part, visP, np);
    creatorListScroll_ = std::clamp(creatorListScroll_, 0, std::max(0, np - visP));
    const int fromPart = creatorPart_;
    if (v.part != creatorPart_)
        creatorPart_ = v.part, creatorScroll_ = -1;
    for (int r = 0; r < visP; ++r) {
        const int i = creatorListScroll_ + r;
        const V::Part& p = v.parts[size_t(i)];
        const int y = l.ly + r * l.rowH;
        Widget* w = add(l.lx - 8, y - 2, l.lw + 8, 43, &Frontend::drawCreatorPart, i);
        w->text = p.name, w->value = p.value;
        w->user = i == v.part ? 1 : 0;
        w->seed = p.bar;
        int pw = 0, ph = 0;
        if (p.kind == V::Part::kPicture)
            w->value += "|" + pictureMark(p.picture ? p.picture(pw, ph) : nullptr);   // (a picture made since: drawn again)
        if (p.kind == V::Part::kSwatches)
            for (int c : p.swatch) w->value += "|" + std::to_string(c);
        if (creatorWorld && p.kind == V::Part::kPicture) w->value += creatorWorld(pw, ph) ? "w" : "";
        act(w, p.select, p.help);
        if (i == v.part || !rHome_) rHome_ = w;
        if (p.kind == V::Part::kSlider && p.barSet) {
            sliderBar(root_, l.lx + 74, y + 22, 112, 16, p.bar, p.barMax, p.barStep, p.barSet);
            root_->child->draw = &Frontend::drawCreatorBar;
        }
        if (p.kind == V::Part::kPlay && p.play)
            act(add(l.cardX, y + 2, l.card, l.card, &Frontend::drawCreatorNone), p.play, "Hear it"), root_->child->nav = false;
    }
    if (np > visP)
        scrollBar(root_, l.div1 - 9, l.ly, 5, visP * l.rowH - 6, creatorListScroll_, visP, np, [this](int first) {
            creatorListScroll_ = first;
            walking_ = false;
            screenCreator();
        });

    // the page moved to another part on its own (not by a click on its line or the keys) with the hand / the focus on the list:
    // onto that part's line, so one line is lit and the hint is its
    if (v.part >= 0 && v.part != fromPart && px_ >= l.lx - 8 && px_ < l.lx + l.lw && py_ >= l.ly - 2 && py_ < l.ly + visP * l.rowH &&
        (py_ - l.ly + 2) / l.rowH != v.part - creatorListScroll_)
        creatorFocus(&Frontend::drawCreatorPart, v.part);

    // the right column: tabs or the heading, the choices, the bars, texts, buttons
    const int under = (v.tabs.empty() ? 0 : 20) + (v.chips.size() > kChipRow ? 20 : 0);   // (a row of tabs over the chips; a second row of chips)
    for (int row = v.tabs.empty() ? 1 : 0; row < 2; ++row) {
        const std::vector<V::Chip>& cs = row ? v.chips : v.tabs;
        const int all = int(cs.size()), n = all > int(kChipRow) ? (all + 1) / 2 : all, gap = 4, w = (l.gw - (n - 1) * gap) / std::max(n, 1);   // (n: in a row)
        for (int k = 0; k < all; ++k) {
            const V::Chip& c = cs[size_t(k)];
            Widget* b = add(l.gx + k % n * (w + gap), l.chipY + (row && !v.tabs.empty() ? 20 : 0) + k / n * 20, w, 17, &Frontend::drawCreatorChip, row ? k : kTabId + k);
            b->text = c.name, b->user = c.now ? 1 : c.off ? 2 : 0;
            act(b, c.off ? nullptr : c.pick, c.help);
        }
    }
    if (v.chips.empty() && !v.heading.empty())
        add(l.gx + 6, l.chipY + 4, l.gw, 13, &Frontend::drawCreatorLabel, 0)->text = v.heading;
    int y = l.gy + under;
    creatorNow_ = v.now >= 0 && size_t(v.now) < v.choices.size() ? v.choices[size_t(v.now)].name : std::string();
    creatorCols_ = 1;
    if (v.grid != V::kNone && !v.choices.empty()) {
        const int n = int(v.choices.size());
        const bool ph = v.grid == V::kPhotos, sq = v.grid == V::kSquares;
        const int cols = ph ? l.cols : sq ? l.squareCols() : 1;
        const int stepX = ph ? CreatorLayout::kStepX : sq ? CreatorLayout::kSquareStep : l.gw;
        const int stepY = ph ? CreatorLayout::kStepY : sq ? CreatorLayout::kSquareStep : CreatorLayout::kListStep;
        const int cw = ph ? CreatorLayout::kPhotoW : sq ? CreatorLayout::kSquare : l.gw, ch = ph ? CreatorLayout::kPhotoH : sq ? CreatorLayout::kSquare : 30;
        const int rowsAll = (n + cols - 1) / cols, vis = std::min(rowsAll, ph ? l.photoRows - (under ? 1 : 0) : 9);
        creatorCols_ = cols, creatorVis_ = vis;
        if (creatorScroll_ < 0)
            creatorScroll_ = v.now >= 0 ? gridpick::scrollTo(0, v.now / cols, vis, rowsAll) : 0;
        creatorScroll_ = std::clamp(creatorScroll_, 0, std::max(0, rowsAll - vis));
        for (int k = creatorScroll_ * cols; k < std::min(n, (creatorScroll_ + vis) * cols); ++k) {
            const V::Choice& c = v.choices[size_t(k)];
            Widget* w = add(l.gx + (k % cols) * stepX, y + (k / cols - creatorScroll_) * stepY, cw, ch,
                            ph ? &Frontend::drawCreatorPhoto : sq ? &Frontend::drawCreatorSquare : &Frontend::drawCreatorLine, k);
            w->text = ph || sq ? std::string() : c.name;
            w->user = k == v.now ? 1 : 0;
            int tw = 0, th = 0;
            w->value = ph ? pictureMark(c.picture ? c.picture(tw, th) : nullptr) : std::to_string(c.color);
            act(w, c.pick, v.part >= 0 && size_t(v.part) < v.parts.size() ? v.parts[size_t(v.part)].help : std::string());
        }
        rScroll_ = [this, vis, rowsAll](int dir) {
            if (px_ < cl_.div1) {   // (the hand over the left list)
                const int f = creatorListScroll_;
                creatorListScroll_ += dir > 0 ? 1 : -1;
                screenCreator();
                return creatorListScroll_ != f;
            }
            const int s = std::clamp(creatorScroll_ + (dir > 0 ? 1 : -1), 0, std::max(0, rowsAll - vis));
            if (s == creatorScroll_) return false;
            creatorScroll_ = s;
            screenCreator();
            return true;
        };
        if (rowsAll > vis)
            scrollBar(root_, l.barX, y + 2, 5, vis * stepY - 6, creatorScroll_, vis, rowsAll, [this](int first) {
                creatorScroll_ = first;
                walking_ = false;
                screenCreator();
            });
        y += vis * stepY + 6;
        if (ph || sq) {   // the name of the choice under the focus, else the current one's
            creatorName_ = add(l.gx, l.nameY, l.gw, 10, &Frontend::drawCreatorLabel, 1);
            creatorName_->text = creatorNow_;
            creatorName_->live = !classic;
        } else
            creatorName_ = nullptr;
    } else {
        rScroll_ = [this](int dir) {
            const int f = creatorListScroll_;
            creatorListScroll_ += dir > 0 ? 1 : -1;
            screenCreator();
            return creatorListScroll_ != f;
        };
        creatorName_ = nullptr;
    }
    if (v.grid == V::kNone && !v.heading.empty()) y += 12;   // (the bars under the heading)
    const int barStep = v.grid == V::kNone ? 46 : 32;
    for (size_t k = 0; k < v.bars.size(); ++k, y += barStep) {
        const V::Bar& b = v.bars[k];
        Widget* w = add(l.gx - 4, y - 3, l.gw + 8, barStep - 3, &Frontend::drawCreatorBarBox, int(k));
        w->text = b.name, w->value = b.value;
        act(w, [this, k]() { creatorBarStep(int(k), 1, true); }, v.part >= 0 && size_t(v.part) < v.parts.size() ? v.parts[size_t(v.part)].help : std::string());
        sliderBar(root_, l.gx, y + 10, l.gw, 16, b.at, b.max, b.step, b.set);
        Widget* s = root_->child;
        s->draw = &Frontend::drawCreatorBar;
        s->id = int16_t(k);
        s->value += "|" + std::to_string(int(b.hsv[0] * 360)) + "," + std::to_string(int(b.hsv[1] * 100)) + "," + std::to_string(int(b.hsv[2] * 100));
    }
    for (const std::string& s : v.info) {
        Widget* t = add(l.gx + 2, y, l.gw - 4, 11, &Frontend::drawCreatorLabel, 2);
        t->text = s;
        y += 19;
    }
    if (!v.info.empty()) y += 8;
    auto button = [&](const V::Button& b, int x, int by, int w, int h, int seed) {
        Widget* wd = add(x, by, w, h, &Frontend::drawCreatorButton, seed);
        wd->text = b.label;
        wd->user = b.off.empty() && b.act ? 0 : 1;
        wd->seed = 40 + x;
        act(wd, b.off.empty() ? b.act : nullptr, b.off.empty() ? b.help : b.off);
        return wd;
    };
    for (size_t k = 0; k < v.side.size(); ++k)
        button(v.side[k], l.gx + 14, y + int(k) * 36, l.gw - 28, l.bh, 100 + int(k));

    // the bottom buttons
    int total = 0;
    for (const V::Button& b : v.buttons) total += b.width + 8;
    const int room = l.pw - 60;
    const float shrink = total > room ? float(room) / float(total) : 1.0f;
    int x = l.bx;
    for (size_t k = 0; k < v.buttons.size(); ++k) {
        const int w = int(float(v.buttons[k].width) * shrink);
        button(v.buttons[k], x, l.by, w, l.bh, int(k));
        x += w + int(8 * shrink);
    }

    if (v.ask && !creatorAsked_) creatorFocus(&Frontend::drawCreatorButton, 0);   // (the question: the focus on its first answer)
    creatorAsked_ = v.ask;

    // the character's name under it (a click: typed), a note over it
    if (!v.caption.empty() || v.typing) {
        Widget* c = add(l.sx + 4, l.captionY - 2, l.sw - 8, 14, &Frontend::drawCreatorCaption);
        c->text = v.caption + (v.typing ? "_" : "");
        c->user = v.typing ? 1 : v.rename ? 0 : 2;
        act(c, v.rename, v.rename ? "Click, then type the name (Enter keeps it, Escape cancels)" : "");
    }
    if (!v.note.empty())
        add(l.sx + 4, l.noteY, l.sw - 8, 11, &Frontend::drawCreatorLabel, 3)->text = v.note;
    // (drawn first: the panel (Classic), the light under the character, the dividers, the title)
    add(l.px, l.ty, l.pw, l.py + l.ph - l.ty, &Frontend::drawCreatorGround)->text = v.title;
    if (classic) {
        Widget* bk = add(0, 0, 0, 0, &Frontend::drawCreatorNone);   // (Escape)
        setHandlers(bk, [this](Widget&) {
            walking_ = false;
            if (const auto f = cv_.back) f();
        }, &Frontend::hitNever);
        bk->tag = 1;
        add(l.sx + 4, l.sy, l.sw - 8, 11, &Frontend::drawCreatorLabel, 1)->text = std::string(padPrompts_ ? "RS: " : "Drag: ") + lang::tr("Rotate");
        return;
    }
    remakeTabs_ = np > 1 && !v.typing ? np : 0, rTabCur_ = v.part;
    rTabFn_ = [this](int i) { creatorSelect(i); };
    rHelp_[0] = l.px + l.pw / 2, rHelp_[1] = 465, rHelp_[2] = l.pw - 40;
    if (cw_ < 740) rHelp_[1] = -40;   // (4:3: the prompts are there: no help line)
    remakePrompts(root_, remakeTabs_ > 0, [this]() {
        if (const auto f = cv_.back) f();
    }, true);
    // long words (German): the prompts are a row beside the buttons: the buttons narrower, up to where it starts
    int from = cw_, right = l.bx;
    for (const Widget* w = root_->child; w; w = w->next) {
        if (w->draw == &Frontend::drawRPrompt && w->y < l.by + l.bh && w->y + w->h > l.by) from = std::min(from, w->x);
        if (w->draw == &Frontend::drawCreatorButton && w->id < 100) right = std::max(right, w->x + w->w);
    }
    if (from < right + 8 && from > l.bx + 200)
        for (Widget* w = root_->child; w; w = w->next)
            if (w->draw == &Frontend::drawCreatorButton && w->id < 100) {
                const float k = float(from - 8 - l.bx) / float(right - l.bx);
                w->x = l.bx + int(float(w->x - l.bx) * k), w->w = int(float(w->w) * k);
            }
    if (remakeFirstFocus_ && !handShown_ && rHome_)
        px_ = rHome_->x + rHome_->w / 2, py_ = rHome_->y + rHome_->h / 2;
}

bool Frontend::hitNever(Widget&, int, int) { return false; }
void Frontend::drawCreatorNone(Widget&) {}

// a line of the left list chosen by the keys (Up / Down, Q / E): its choices, the focus on it
void Frontend::creatorSelect(int i)
{
    if (i < 0 || size_t(i) >= cv_.parts.size())
        return;
    walking_ = false;
    if (i != cv_.part && cv_.parts[size_t(i)].select) {
        const auto f = cv_.parts[size_t(i)].select;
        f();
    }
    creatorFocus(&Frontend::drawCreatorPart, i);
}

bool Frontend::creatorFocus(void (Frontend::*draw)(Widget&), int id)
{
    for (Widget* w = root_ ? root_->child : nullptr; w; w = w->next)
        if (w->draw == draw && (id < 0 || w->id == id) && w->nav) {
            px_ = w->x + w->w / 2, py_ = w->y + w->h / 2;
            return true;
        }
    return false;
}

// a bar's value a step up / down (wrap: Enter on it goes round)
void Frontend::creatorBarStep(int k, int dir, bool wrap)
{
    if (k < 0 || size_t(k) >= cv_.bars.size())
        return;
    const V::Bar b = cv_.bars[size_t(k)];
    const int top = b.max / b.step * b.step;
    int at = b.at + dir * b.step;
    if (wrap && at > top) at = 0;
    at = std::clamp(at, 0, top);
    if (at != b.at && b.set) b.set(at);
}

// the arrows (dx, dy) on the page; false: the nearest widget that way (remakeFocusDir)
bool Frontend::creatorNavKey(int dx, int dy)
{
    if (!creator || screen_ != 100 || !root_)
        return false;
    Widget* cur = nullptr;
    for (Widget* w = root_->child; w && !cur; w = w->next)
        if (w->nav && w->activate && px_ >= w->x && px_ < w->x + w->w && py_ >= w->y && py_ < w->y + w->h)
            cur = w;
    if (!cur)   // (the hand on nothing: to the list)
        return sc_ == 1 && creatorFocus(&Frontend::drawCreatorPart, cv_.part);
    const auto choiceDraw = cv_.grid == V::kPhotos ? &Frontend::drawCreatorPhoto : cv_.grid == V::kSquares ? &Frontend::drawCreatorSquare : &Frontend::drawCreatorLine;
    auto toChoices = [&]() {   // (the current one when it is shown, else the first shown, the bars, the side buttons)
        if (cv_.now >= 0 && creatorFocus(choiceDraw, cv_.now)) return true;
        return creatorFocus(choiceDraw, creatorScroll_ * creatorCols_) || creatorFocus(&Frontend::drawCreatorBarBox, 0) || creatorFocus(&Frontend::drawCreatorButton, 100);
    };
    const int id = cur->id;
    if (cur->draw == &Frontend::drawCreatorPart) {
        if (dx > 0) {
            if (toChoices()) creatorCue();
            return true;
        }
        if (dx < 0) return true;
        const int t = id + dy;
        if (t < 0) return true;
        if (size_t(t) >= cv_.parts.size()) return creatorFocus(&Frontend::drawCreatorButton, 0);
        creatorCue();
        creatorSelect(t);
        return true;
    }
    if (cur->draw == choiceDraw && cv_.grid != V::kNone) {
        const int n = int(cv_.choices.size()), cols = std::max(1, creatorCols_), rows = (n + cols - 1) / cols;
        if (dx < 0 && id % cols == 0) {
            creatorCue();
            return creatorFocus(&Frontend::drawCreatorPart, cv_.part);
        }
        if (dx > 0 && (id % cols == cols - 1 || id == n - 1)) return true;
        if (dy < 0 && id < cols) {
            int chip = -1;   // (the tab shown)
            for (size_t k = 0; k < cv_.chips.size(); ++k)
                if (cv_.chips[k].now) chip = int(k);
            if (creatorFocus(&Frontend::drawCreatorChip, chip)) creatorCue();
            return true;
        }
        if (dy > 0 && id / cols == rows - 1) {
            creatorCue();
            return creatorFocus(&Frontend::drawCreatorBarBox, 0) || creatorFocus(&Frontend::drawCreatorButton, -1);
        }
        const int t = gridpick::step(id, dx, dy, n, cols);
        const int s = gridpick::scrollTo(creatorScroll_, t / cols, creatorVis_, rows);
        if (s != creatorScroll_) creatorScroll_ = s, screenCreator();
        creatorCue();
        return creatorFocus(choiceDraw, t);
    }
    if (cur->draw == &Frontend::drawCreatorBarBox && dx != 0) {
        creatorCue();
        creatorBarStep(id, dx, false);
        return true;
    }
    if (cur->draw == &Frontend::drawCreatorBarBox && dy < 0 && id == 0 && cv_.grid != V::kNone) {
        creatorCue();
        return creatorFocus(choiceDraw, int(cv_.choices.size()) - 1);
    }
    if (cur->draw == &Frontend::drawCreatorChip) {
        auto lit = [](const std::vector<V::Chip>& cs) {
            for (size_t k = 0; k < cs.size(); ++k)
                if (cs[k].now) return int(k);
            return 0;
        };
        if (id < kTabId && dy < 0 && !cv_.tabs.empty()) {   // (the tabs over the chips)
            creatorCue();
            return creatorFocus(&Frontend::drawCreatorChip, kTabId + lit(cv_.tabs));
        }
        if (id >= kTabId && dy > 0 && !cv_.chips.empty()) {
            creatorCue();
            return creatorFocus(&Frontend::drawCreatorChip, lit(cv_.chips));
        }
        const int chips = int(cv_.chips.size()), inRow = chips > int(kChipRow) ? (chips + 1) / 2 : chips;
        if (const int t = id + dy * inRow; dy != 0 && id < kTabId && inRow < chips && t >= 0 && t < chips) {
            creatorCue();
            return creatorFocus(&Frontend::drawCreatorChip, t);
        }
        if (dy > 0) {
            creatorCue();
            return toChoices();
        }
        if (dx < 0 && (id == 0 || id == kTabId || (id < kTabId && inRow < chips && id == inRow))) {
            creatorCue();
            return creatorFocus(&Frontend::drawCreatorPart, cv_.part);
        }
    }
    if (cur->draw == &Frontend::drawCreatorButton && id >= 100 && dx < 0) {
        creatorCue();
        return creatorFocus(&Frontend::drawCreatorPart, cv_.part);
    }
    return false;
}

// the focus's sound (Remake; the Classic hand moves without one)
void Frontend::creatorCue()
{
    if (sc_ > 1) remakeCue();
}

// Classic: the arrows / a d-pad step the hand from widget to widget here, as the Remake focus (its other pages: the hand
// slides); true: the arrows are used up
bool Frontend::creatorClassicKeys(const FrontendInput& in, uint32_t nowMs)
{
    const bool held[4] = {in.up, in.down, in.left, in.right};
    const uint32_t dt = navLastMs_ ? nowMs - navLastMs_ : 0;
    navLastMs_ = nowMs;
    for (int k = 0; k < 4; ++k)
        if (nav_[k].update(held[k], dt)) {
            idleSince_ = nowMs;
            const int dx = k == 2 ? -1 : k == 3 ? 1 : 0, dy = k == 0 ? -1 : k == 1 ? 1 : 0;
            if (!creatorNavKey(dx, dy)) remakeFocusDir(dx, dy);
            break;
        }
    if ((in.tabPrev || in.tabNext) && packShown()) packSelect(std::clamp(pv_.part + (in.tabNext ? 1 : -1), 0, std::max(0, int(pv_.parts.size()) - 1)));
    else if (in.tabPrev || in.tabNext) creatorSelect(std::clamp(cv_.part + (in.tabNext ? 1 : -1), 0, std::max(0, int(cv_.parts.size()) - 1)));
    return true;
}

// the mouse wheel: the column under the hand (Classic; the Remake page's right column: rScroll_)
void Frontend::creatorWheel(int notches)
{
    int& s = px_ < cl_.div1 ? creatorListScroll_ : creatorScroll_;
    s = std::max(0, s - notches);
    screenCreator();
}

// the end of update(): the name under the choices follows the focus
void Frontend::creatorFollowHover()
{
    if (!creator || screen_ != 100 || !creatorName_ || !root_)
        return;
    std::string s = creatorNow_;
    for (const Widget* w = root_->child; w; w = w->next)
        if ((w->flags & 0x40000) && w->id >= 0 && size_t(w->id) < cv_.choices.size() &&
            (w->draw == &Frontend::drawCreatorPhoto || w->draw == &Frontend::drawCreatorSquare))
            s = cv_.choices[size_t(w->id)].name;
    creatorName_->text = s;
}

// ---- drawing ----

// the ground: Classic: the dark panel; both: a soft light behind the character and his shadow on the floor, the dividers,
// the title (Remake: on its paper)
void Frontend::drawCreatorGround(Widget& w)
{
    const CreatorLayout& l = cl_;
    const float S = sc_ == 1 ? 1.0f : ps_;
    if (sc_ == 1) {
        creatorRect(float(l.px), float(l.py), float(l.pw), float(l.ph), 0x0C0A0A, 0.80f, 0.80f);
        creatorFrame(float(l.px), float(l.py), float(l.pw), float(l.ph), 1, 0x908880, 1);
    }
    const float cx = float(l.sx) + float(l.sw) / 2, floor = creatorFloor;
    const float cy = float(l.sy) + float(l.sh) * 0.43f;
    const int X0 = int(float(l.sx) * S), X1 = int(float(l.sx + l.sw) * S), Y0 = int(float(l.sy - 8) * S), Y1 = int(float(l.sy + l.sh + 12) * S);
    for (int py = Y0; py < Y1; ++py)
        for (int px = X0; px < X1; ++px) {
            const float ux = float(px) / S, uy = float(py) / S;
            const float dx = (ux - cx) / 105.0f, dy = (uy - cy) / 165.0f;
            const float side = cl01(std::min(ux - float(l.sx), float(l.sx + l.sw) - ux) / 26.0f);   // (gone at the dividers)
            const float ends = cl01(std::min(uy - float(l.sy - 8), float(l.sy + l.sh + 12) - uy) / 40.0f);
            const float lit = ends * std::exp(-1.5f * (dx * dx + dy * dy)) * side * side * (3 - 2 * side);
            rangePut(px, py, sc_ == 1 ? 0xA08874 : 0xC4A890, lit * 0.50f);
            const float fx = (ux - cx) / 72.0f, fy = (uy - floor) / 9.0f;
            rangePut(px, py, 0x000000, 0.8f * std::exp(-1.6f * (fx * fx + fy * fy)));
        }
    for (const int x : {l.div1, l.div2})
        creatorRect(float(x), float(l.divY), 0.8f, float(l.divH), sc_ == 1 ? 0x6A1A14 : tint(0x8A1410), 0.75f, 0.75f);
    if (sc_ == 1)
        creatorText(w.text, float(cw_) / 2, float(l.ty) + 6, 20, kCText, 1, float(l.pw - 40));
    else {
        rPaper(float(l.tx), float(l.ty), float(l.tw), float(l.th), 21, 0.0f, 0);
        creatorText(w.text, float(l.tx) + float(l.tw) / 2, float(l.ty) + (float(l.th) - 18) / 2, 18, paperInk(kTitleInk), 1, float(l.tw - 30));
    }
}

// a picture fitted over the rectangle (cover: its shorter side fills it; zoom about its top), clipped to it
void Frontend::creatorPicture(const std::vector<uint8_t>& px, int pw, int ph, float x, float y, float w, float h, float zoom)
{
    if (pw <= 0 || ph <= 0 || px.size() < size_t(pw) * size_t(ph) * 4)
        return;
    const float S = sc_ == 1 ? 1.0f : ps_;
    const float k = std::max(w / float(pw), h / float(ph)) * zoom;   // units a picture pixel
    const float ox = x + (w - float(pw) * k) / 2, oy = zoom > 1.0f ? y - float(ph) * k * 0.04f : y + (h - float(ph) * k) * 0.2f;
    const int n = std::max(1, int(std::lround(1.0f / (k * S))));   // (made smaller: averaged)
    for (int py = int(std::lround(y * S)); py < int(std::lround((y + h) * S)); ++py)
        for (int qx = int(std::lround(x * S)); qx < int(std::lround((x + w) * S)); ++qx) {
            float acc[4] = {}, c[4];
            for (int j = 0; j < n; ++j)
                for (int i = 0; i < n; ++i) {
                    sample(px, pw, ph, ((float(qx) + (float(i) + 0.5f) / float(n)) / S - ox) / k, ((float(py) + (float(j) + 0.5f) / float(n)) / S - oy) / k, c);
                    for (int q = 0; q < 4; ++q) acc[q] += c[q] / float(n * n);
                }
            if (acc[3] > 0.004f)
                rangePut(qx, py, uint32_t(std::min(255.0f, acc[0] / acc[3])) << 16 | uint32_t(std::min(255.0f, acc[1] / acc[3])) << 8 | uint32_t(std::min(255.0f, acc[2] / acc[3])), acc[3]);
        }
}

void Frontend::drawCreatorPart(Widget& w)
{
    if (w.id < 0 || size_t(w.id) >= cv_.parts.size())
        return;
    const V::Part& p = cv_.parts[size_t(w.id)];
    const CreatorLayout& l = cl_;
    const bool classic = sc_ == 1, sel = w.user == 1, lit = (w.flags & 0x40000) != 0;
    const float x = float(l.lx), y = float(w.y + 2);
    const float right = float(cv_.parts.size() > size_t(l.rows) ? l.div1 - 14 : l.div1 - 4);
    if (sel) {
        creatorRect(x - 8, y - 2, right - x + 8, 43, classic ? 0x6A1A14 : tint(0x8A120C), 0.75f, 0.25f);
        creatorRect(x - 14, y - 2, 3, 43, classic ? kCLit : tint(0xD0241A), 1, 1);
    } else if (lit)
        creatorRect(x - 8, y - 2, right - x + 8, 43, classic ? 0x6A1A14 : tint(0x8A120C), 0.40f, 0.08f);
    const bool pic = p.kind != V::Part::kText;
    const float room = pic ? float(l.cardX) - x - 6 : right - x - 4;
    creatorText(p.name, x, y + 6, 12, classic ? (sel || lit ? kCLit : kCText) : sel || lit ? kWhite : kCream, 0, room, p.rawName);
    creatorText(p.value, x, y + 24, 9, classic ? kCNote : lit && !sel ? kCream : kDim, 0, p.kind == V::Part::kSlider ? 48 : room, p.rawValue);
    const float cx = float(l.cardX), cy = y + 2, cs = float(l.card);
    if (p.kind == V::Part::kPicture) {
        creatorRect(cx, cy, cs, cs, 0x1C1512, 1, 1);
        int pw = 0, ph = 0;
        if (creatorWorld)
            if (const std::vector<uint8_t>* b = creatorWorld(pw, ph)) creatorPicture(*b, pw, ph, cx, cy, cs, cs, 1.0f);
        if (p.picture)
            if (const std::vector<uint8_t>* t = p.picture(pw, ph)) creatorPicture(*t, pw, ph, cx + 1, cy + 1, cs - 2, cs - 2, p.zoom);
        creatorFrame(cx, cy, cs, cs, 0.9f, classic ? 0x908880 : 0x6B5A48, 1);
    } else if (p.kind == V::Part::kSwatches) {
        for (int k = 0; k < p.swatches; ++k) {
            const float sx = cx + float(k) * cs / float(p.swatches), sw = cs / float(p.swatches);
            if (p.swatch[k] == V::kRainbow)
                for (int j = 0; j < 12; ++j) creatorRect(sx, cy + float(j) * cs / 12, sw, cs / 12, hsvToRgb(float(j) / 12, 1.0f, 1.0f), 1, 1);
            else if (p.swatch[k] >= 0)
                creatorRect(sx, cy, sw, cs, uint32_t(p.swatch[k]), 1, 1);
            else
                for (int j = 0; j < 8; ++j)
                    creatorRect(sx, cy + float(j) * cs / 8, sw, cs / 8, (j + k) & 1 ? 0x8A8078 : 0x4A443F, 1, 1);
        }
    } else if (p.kind == V::Part::kPlay)
        creatorPlay(cx + 13, cy + 9, 11, lit);
}

// the play arrow: a red triangle s units high
void Frontend::creatorPlay(float x, float y, float s, bool lit)
{
    const float S = sc_ == 1 ? 1.0f : ps_;
    const uint32_t c = sc_ == 1 ? (lit ? kCLit : 0xC83020) : tint(lit ? 0xF03A2C : 0xD0241A);
    for (int py = int(y * S); py < int((y + s) * S) + 1; ++py)
        for (int px = int(x * S); px < int((x + s) * S) + 1; ++px) {
            const float u = (float(px) + 0.5f) / S - x, v = (float(py) + 0.5f) / S - y;
            const float d = (s / 2 - std::fabs(v - s / 2)) * 1.6f - u;
            const float a = cl01(std::min(d, u) * S + 0.5f);
            if (a > 0) rangePut(px, py, c, a);
        }
}

// a photograph: a cream border, the choice on a grey studio wall, tilted a little; the current one's border red
void Frontend::drawCreatorPhoto(Widget& w)
{
    if (w.id < 0 || size_t(w.id) >= cv_.choices.size())
        return;
    const bool classic = sc_ == 1, cur = w.user == 1, lit = (w.flags & 0x40000) != 0;
    const float S = classic ? 1.0f : ps_;
    const float W = float(w.w), H = float(w.h), b = 3.5f, iw = W - 2 * b, ih = 57.0f;
    const float ang = classic ? 0.0f : kTilt[w.id % 12] * 3.14159265f / 180.0f, ca = std::cos(ang), sa = std::sin(ang);
    const float cx = float(w.x) + W / 2, cy = float(w.y) + H / 2;
    const uint32_t border = cur ? (classic ? kCLit : tint(0xC41E16)) : 0xECE4D2;
    int pw = 0, ph = 0;
    const V::Choice& c = cv_.choices[size_t(w.id)];
    const std::vector<uint8_t>* pic = c.picture ? c.picture(pw, ph) : nullptr;
    if (pic && (pw <= 0 || ph <= 0 || pic->size() < size_t(pw) * size_t(ph) * 4)) pic = nullptr;
    const float R = 9.0f;
    for (int py = int((float(w.y) - R) * S); py < int((float(w.y) + H + R + 2) * S); ++py)
        for (int px = int((float(w.x) - R) * S); px < int((float(w.x) + W + R + 2) * S); ++px) {
            const float ux = (float(px) + 0.5f) / S - cx, uy = (float(py) + 0.5f) / S - cy;
            const float x = ca * ux + sa * uy + W / 2, y = -sa * ux + ca * uy + H / 2;
            const float d = std::min({x, y, W - x, H - y});
            if (d <= -R)
                continue;
            if (d < 1.0f / S) {   // under / beside it: the shadow (down and right), or the focus's glow
                const float ox = std::max({-(x - 1.5f), x - 1.5f - W, 0.0f}), oy = std::max({-(y - 2.5f), y - 2.5f - H, 0.0f});
                const float q = std::sqrt(ox * ox + oy * oy);
                if (lit) {
                    const float g = cl01(1 + d / 6.0f);
                    rangePut(px, py, classic ? kCLit : tint(0xE8301E), 0.8f * g * g);
                } else if (q < 6)
                    rangePut(px, py, 0x000000, 0.55f * (1 - q / 6) * (1 - q / 6));
            }
            const float a = classic ? (d >= 0 ? 1.0f : 0.0f) : cl01(d * S + 0.5f);
            if (a <= 0)
                continue;
            const float ix = x - b, iy = y - b;
            if (ix < 0 || iy < 0 || ix >= iw || iy >= ih) {
                rangePut(px, py, border, a);
                continue;
            }
            const float g = iy / ih;
            float col[3] = {156 + (98 - 156) * g, 150 + (93 - 150) * g, 140 + (85 - 140) * g};
            if (pic) {
                float s[4];
                sample(*pic, pw, ph, ix / iw * float(pw), iy / ih * float(ph), s);
                for (int q = 0; q < 3; ++q) col[q] = s[q] + col[q] * (1 - s[3]);
            }
            auto byte = [](float v) { return uint32_t(std::clamp(v, 0.0f, 255.0f)); };
            rangePut(px, py, byte(col[0]) << 16 | byte(col[1]) << 8 | byte(col[2]), a);
        }
}

// a color square: the color, the model's own (a check, crossed), the custom choice (the hues)
void Frontend::drawCreatorSquare(Widget& w)
{
    if (w.id < 0 || size_t(w.id) >= cv_.choices.size())
        return;
    const bool classic = sc_ == 1, cur = w.user == 1, lit = (w.flags & 0x40000) != 0;
    const float S = classic ? 1.0f : ps_, x = float(w.x), y = float(w.y), s = float(w.w);
    const int color = cv_.choices[size_t(w.id)].color, own = cv_.choices[size_t(w.id)].own;
    if (color == V::kOwn && own >= 0) {   // (its own color, with a cream corner: no chosen one)
        if (own <= 0xFFFFFF) creatorRect(x, y, s, s, uint32_t(own), 1, 1);
        else   // (Default blood while the game's cycles)
            for (int j = 0; j < 12; ++j) creatorRect(x, y + float(j) * s / 12, s, s / 12, hsvToRgb(float(j) / 12, 1.0f, 1.0f), 1, 1);
        for (int py = int(y * S); py < int((y + s) * S); ++py)
            for (int px = int(x * S); px < int((x + s) * S); ++px)
                if (float(px) / S - x + float(py) / S - y > 1.55f * s) rangePut(px, py, 0xECE4D2, 1);
    } else if (color >= 0)
        creatorRect(x, y, s, s, uint32_t(color), 1, 1);
    else if (color == V::kOwn) {
        for (int j = 0; j < 4; ++j)
            for (int i = 0; i < 4; ++i)
                creatorRect(x + float(i) * s / 4, y + float(j) * s / 4, s / 4, s / 4, (i + j) & 1 ? 0x8A8078 : 0x4A443F, 1, 1);
    } else if (color == V::kRainbow) {   // (creator2: slanting bands of full colors; Custom is a field of all colors)
        for (int py = int(y * S); py < int((y + s) * S); ++py)
            for (int px = int(x * S); px < int((x + s) * S); ++px)
                rangePut(px, py, hsvToRgb(std::floor(((float(px) / S - x) + (float(py) / S - y)) / (2 * s) * 7) / 7, 1.0f, 1.0f), 1);
    } else
        for (int py = int(y * S); py < int((y + s) * S); ++py)
            for (int px = int(x * S); px < int((x + s) * S); ++px) {
                const float v = (float(py) / S - y) / s;
                rangePut(px, py, hsvToRgb((float(px) / S - x) / s, v < 0.5f ? v * 2 : 1.0f, v < 0.5f ? 1.0f : 1.6f - v * 1.2f), 1);
            }
    const uint32_t f = cur ? (classic ? kCLit : tint(0xE0261C)) : lit ? 0xF8F0E8 : 0x2A1E1A;
    const float t = cur || lit ? 2.0f : 1.0f;
    creatorFrame(x - t, y - t, s + 2 * t, s + 2 * t, t, f, 1);
    if (cur && lit) creatorFrame(x, y, s, s, 1, 0xF8F0E8, 1);
}

// a line of a list (the hurt sounds): the play arrow, its name; the current one on red
void Frontend::drawCreatorLine(Widget& w)
{
    const bool classic = sc_ == 1, cur = w.user == 1, lit = (w.flags & 0x40000) != 0;
    const float x = float(w.x), y = float(w.y), W = float(w.w), H = float(w.h);
    if (cur || lit)
        creatorRect(x, y, W, H, classic ? 0x6A1A14 : tint(0x8A120C), cur ? 0.75f : 0.4f, cur ? 0.25f : 0.08f);
    if (cur) creatorRect(x - 5, y, 3, H, classic ? kCLit : tint(0xD0241A), 1, 1);
    creatorPlay(x + 8, y + H / 2 - 5, 10, lit);
    creatorText(w.text, x + 28, y + H / 2 - 5.5f, 11, classic ? (cur || lit ? kCLit : kCText) : cur || lit ? kWhite : kCream, 0, W - 32);
}

// a tab of the right column
void Frontend::drawCreatorChip(Widget& w)
{
    const bool classic = sc_ == 1, cur = w.user == 1, off = w.user == 2, lit = (w.flags & 0x40000) != 0;
    const float x = float(w.x), y = float(w.y), W = float(w.w), H = float(w.h);
    creatorRect(x, y, W, H, cur ? (classic ? 0x6A1A14 : tint(0x8A120C)) : 0x0A0606, cur ? 0.85f : 0.5f, cur ? 0.85f : 0.5f);
    creatorRect(x, y + H - 1.2f, W, 1.2f, cur ? (classic ? kCLit : tint(0xD0241A)) : lit ? kDim : 0x4A3A34, 1, 1);
    creatorText(w.text, x + W / 2, y + (H - 9) / 2 - 0.5f, 9, off ? kCOff : classic ? (cur || lit ? kCLit : kCText) : cur || lit ? kWhite : kDim, 1, W - 5);
}

// a text: id 0 the heading, 1 the choice's name, 2 a line of the right column, 3 the note
void Frontend::drawCreatorLabel(Widget& w)
{
    const bool classic = sc_ == 1;
    const float mid = float(w.x) + float(w.w) / 2;
    switch (w.id) {
    case 0: creatorText(w.text, float(w.x), float(w.y), 13, classic ? kCText : kWhite, 0, float(w.w)); break;
    case 1: creatorText(w.text, mid, float(w.y), 10, classic ? kCText : kCream, 1, float(w.w)); break;
    case 2: creatorText(w.text, float(w.x), float(w.y), 10, classic ? kCNote : kDim, 0, float(w.w)); break;
    default: creatorText(w.text, mid, float(w.y), 10, classic ? kCLit : 0xF0D8A0, 1, float(w.w)); break;
    }
}

void Frontend::drawCreatorCaption(Widget& w)
{
    const bool classic = sc_ == 1, lit = (w.flags & 0x40000) != 0 && w.activate, typing = w.user == 1;
    creatorText(w.text, float(w.x) + float(w.w) / 2, float(w.y) + 2, 10.5f, typing || lit ? (classic ? kCLit : tint(0xF03A2C)) : classic ? kCText : kCream, 1, float(w.w), true);
    if (typing || lit)
        creatorRect(float(w.x) + float(w.w) / 2 - 50, float(w.y + w.h), 100, 0.8f, classic ? kCLit : tint(0xD0241A), 1, 1);
}

// a value bar's box: its name and value over the bar, lit under the focus
void Frontend::drawCreatorBarBox(Widget& w)
{
    const bool classic = sc_ == 1, lit = (w.flags & 0x40000) != 0;
    const float x = float(w.x), y = float(w.y), W = float(w.w);
    if (lit) creatorRect(x, y, W, float(w.h), classic ? 0x6A1A14 : tint(0x8A120C), 0.45f, 0.15f);
    const uint32_t c = classic ? (lit ? kCLit : kCText) : lit ? kWhite : kCream;
    creatorText(w.text, x + 4, y + 2, 9.5f, c, 0, W * 0.66f);
    creatorText(w.value, x + W - 4, y + 2, 9, classic ? kCNote : kDim, 2, W * 0.3f, true);
}

// a value bar: the part up to the value red, a light knob; the color bars: their range
void Frontend::drawCreatorBar(Widget& w)
{
    if (w.user < 0 || w.user >= int(slbars_.size()))
        return;
    const SliderBar& b = slbars_[size_t(w.user)];
    const bool classic = sc_ == 1;
    const float S = classic ? 1.0f : ps_, cy = float(b.y) + float(b.h) / 2, x0 = float(b.x) + 4, x1 = float(b.x + b.w) - 4;
    const float k = float(b.value) / float(std::max(1, b.max)), kx = x0 + (x1 - x0) * k;
    const V::Bar* bar = w.id >= 0 && size_t(w.id) < cv_.bars.size() ? &cv_.bars[size_t(w.id)] : nullptr;
    if (bar && bar->look != V::Bar::kPlain) {
        for (int py = int((cy - 4.5f) * S); py < int((cy + 4.5f) * S); ++py)
            for (int px = int(x0 * S); px < int(x1 * S); ++px) {
                const float t = cl01((float(px) / S - x0) / (x1 - x0));
                const uint32_t c = bar->look == V::Bar::kHue ? hsvToRgb(t, 1, 1) : bar->look == V::Bar::kSaturation ? hsvToRgb(bar->hsv[0], t, std::max(0.35f, bar->hsv[2]))
                                                                                                          : hsvToRgb(bar->hsv[0], bar->hsv[1], t);
                rangePut(px, py, c, 1);
            }
        creatorFrame(x0 - 1, cy - 5.5f, x1 - x0 + 2, 11, 1, 0x2A1E1A, 1);
        creatorRect(kx - 3, cy - 8, 6, 16, 0x140A08, 1, 1);
        creatorRect(kx - 2, cy - 7, 4, 14, 0xF4ECE4, 1, 1);
        return;
    }
    creatorRect(x0, cy - 1.5f, x1 - x0, 3, classic ? 0x484848 : tint(0x3A1512), 1, 1);
    creatorRect(x0, cy - 1.5f, kx - x0, 3, classic ? kCLit : tint(0xB81A12), 1, 1);
    creatorRect(kx - 2.5f, cy - 6.5f, 5, 13, kCream, 1, 1);
}

// a button: Remake: red letters on torn paper; Classic: the PC style's box
void Frontend::drawCreatorButton(Widget& w)
{
    const bool lit = (w.flags & 0x40000) != 0, off = w.user == 1;
    const float x = float(w.x), y = float(w.y), W = float(w.w), H = float(w.h);
    if (sc_ == 1) {
        creatorRect(x, y, W, H, 0x100C0C, 1, 1);
        creatorFrame(x, y, W, H, 1, lit ? kCLit : off ? 0x504A46 : 0x908880, 1);
        creatorText(w.text, x + W / 2, y + (H - 11) / 2, 11, off ? kCOff : lit ? kCLit : kCText, 1, W - 8);
        return;
    }
    const float g = lit ? 2.0f : 0.0f;
    if (lit) {   // (the strips' red glow)
        const float S = ps_, R = 8.0f;
        for (int py = int((y - g - R) * S); py < int((y + H + g + R) * S); ++py)
            for (int px = int((x - g - R) * S); px < int((x + W + g + R) * S); ++px) {
                const float ux = float(px) / S, uy = float(py) / S;
                const float d = std::hypot(std::max({x - g - ux, ux - x - W - g, 0.0f}), std::max({y - g - uy, uy - y - H - g, 0.0f}));
                if (d < R) rBlend(px, py, tint(0xB01008), 0.6f * (1 - d / R) * (1 - d / R));
            }
    }
    rPaper(x - g, y - g, W + 2 * g, H + 2 * g, w.seed, 0.0f, off ? 2 : lit || w.id == 0 ? 0 : 1);
    creatorText(w.text, x + W / 2, y + (H - 10.5f) / 2 + 0.5f, 10.5f, off ? kOffInk : paperInk(lit ? 0xE0261C : kInk), 1, W - 18, false, off ? kTxShadow : -1);
}

// a picture made since the page was built (the host's thumbnails): the page again
void Frontend::extrasRefresh()
{
    if (screen_ != 100)
        return;
    if (sc_ > 1 && rebuild_) {
        const auto f = rebuild_;
        f();
    } else if (sc_ == 1)
        screenExtras();
}

// the hand alone on a clear picture (Classic: the host draws the character over the page, then this over him)
void Frontend::renderHand(std::vector<uint8_t>& canvas)
{
    canvas.assign(size_t(canvasPixelsW()) * size_t(canvasPixelsH()) * 4, 0);
    canvas_ = &canvas;
    if (!hideHand) drawCursor();
    canvas_ = nullptr;
}

}   // namespace hotd::game
