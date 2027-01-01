// A mod pack's options page (game/pack_page.h; Layout A), both menu styles, with the Character Creator page's panel,
// buttons, chips, color squares and bars (frontend_creator.cpp): the parts at the left, the chosen part's options and
// the live preview (the host draws the model in creatorStage) at the right
#include "game/frontend.h"
#include "game/grid_pick.h"
#include "game/hsv.h"
#include "game/hud_mods.h"

#include <algorithm>
#include <map>
#include <memory>

namespace hotd::game {

namespace {
using V = CreatorView;
constexpr uint32_t kCream = 0xE0D8CC, kDim = 0xB4A99C, kWhite = 0xFFFFFF;
constexpr uint32_t kCText = 0xD8D0C8, kCLit = 0xF0D048, kCNote = 0x9A938C;
constexpr int kRowH = 27, kListH = 29, kAllRow = 31;   // (kAllRow: All On / All Off over Reset Pack and Back)
constexpr uint32_t kSwatches[10] = {0x00FF00, 0xFF0000, 0xCC7711, 0x660000, 0x2060FF, 0x20D0E0, 0x9020E0, 0xFF50A0, 0xF0D020, 0xF0F0F0};
}   // namespace

void Frontend::screenPack()
{
    pv_ = packPage ? packPage() : PackView{};
    const PackView& v = pv_;
    const bool classic = style != kStyleRemake;
    const std::string key = "set|pack|" + v.key;
    if (classic) {
        screen_ = 100;
        freeTree();
        root_ = widgetNew();
        setRect(root_, 0, 0, 0, 0);
        setImage(root_, 0xD1, -1, 0x20000A);
    } else {
        remakeBegin(100, key);
        rebuild_ = [this]() { screenPack(); };
        root_->user = 1;
        rGrid_ = true;
    }
    cl_ = creatorLayout(cw_, classic);
    const CreatorLayout& l = cl_;
    rPanel_[0] = l.px, rPanel_[1] = l.py, rPanel_[2] = l.pw, rPanel_[3] = l.ph;
    cv_ = CreatorView{};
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
            screenPack();
        }, &Frontend::hitRect);
    };
    rHome_ = nullptr;

    // the parts
    const int np = int(v.parts.size()), room = l.py + l.ph - 44 - kAllRow - l.ly;
    const int vis = std::min(np, std::max(1, room / kListH));
    if (v.part != packShownPart_)
        packListScroll_ = gridpick::scrollTo(packListScroll_, v.part, vis, np), packShownPart_ = v.part;
    packListScroll_ = std::clamp(packListScroll_, 0, std::max(0, np - vis));
    for (int r = 0; r < vis; ++r) {
        const int i = packListScroll_ + r;
        const PackView::Part& p = v.parts[size_t(i)];
        Widget* w = add(l.lx - 8, l.ly + r * kListH, l.lw + (np > vis ? -2 : 8), kListH - 2, &Frontend::drawPackLine, i);
        w->text = p.name, w->value = p.state;
        w->user = i == v.part ? 1 : 0;
        w->tag = p.raw ? 1 : 0;
        act(w, [f = v.select, i]() { f(i); }, "");
        if (i == v.part || !rHome_) rHome_ = w;
    }
    if (np > vis)
        scrollBar(root_, l.div1 - 9, l.ly, 5, vis * kListH - 4, packListScroll_, vis, np, [this](int first) {
            packListScroll_ = first;
            walking_ = false;
            screenPack();
        });

    // the chosen part: its name, its rows, the color editor, the preview
    const int rx = l.div1 + 16, rw = l.px + l.pw - 18 - rx;
    int y = l.chipY;
    add(rx, y, rw, 13, &Frontend::drawCreatorLabel, 0)->text = v.heading;
    y += 17;
    if (!v.about.empty())
        add(rx, y, rw, 10, &Frontend::drawCreatorLabel, 2)->text = v.about, y += 14;
    const int labelW = std::min(150, rw * 3 / 10);
    int widest = 2;
    for (const PackView::Row& row : v.rows)
        if (row.colors.empty()) widest = std::max(widest, int(row.options.size()));
    for (size_t k = 0; k < v.rows.size(); ++k, y += kRowH) {
        const PackView::Row& row = v.rows[k];
        // (an On / Off row: its words have the room left of the two chips; a mod's name can be a sentence)
        const bool onOffRow = row.options.size() == 2 && row.options[1] == "On";
        Widget* t = add(rx, y + 6, onOffRow ? rw - 180 : labelW - 4, 11, &Frontend::drawPackRowLabel, int(k));
        t->text = row.label, t->tag = row.rawLabel ? 1 : 0;
        if (!row.colors.empty()) {   // (colors: squares, as the Blood part's)
            const int step = std::min(30, (rw - labelW) / int(row.colors.size()));
            for (int i = 0; i < int(row.colors.size()); ++i) {
                V::Choice ch;
                ch.color = row.colors[size_t(i)];
                cv_.choices.push_back(ch);
                Widget* sq = add(rx + rw - (int(row.colors.size()) - i) * step + 7, y + 1, std::min(18, step - 7), std::min(18, step - 7), &Frontend::drawCreatorSquare, int(cv_.choices.size()) - 1);
                sq->user = i == row.now ? 1 : 0;
                sq->value = std::to_string(ch.color);
                act(sq, [f = row.pick, i]() { f(i); }, row.options[size_t(i)]);
            }
            continue;
        }
        const int n = int(row.options.size()), gap = 3, space = onOffRow ? 170 : rw - labelW;
        const int each = std::min(112, (space - (std::max(n, widest) - 1) * gap) / std::max(n, widest > 3 ? widest : 3));
        const int w = n > 3 ? (space - (n - 1) * gap) / n : std::max(each, 56);
        for (int i = 0; i < n; ++i) {
            Widget* b = add(rx + rw - (n - i) * w - (n - 1 - i) * gap, y + 1, w, 21, &Frontend::drawCreatorChip, int(k) * 16 + i);
            b->text = row.options[size_t(i)];
            b->user = i == row.now ? 1 : 0;
            act(b, [f = row.pick, i]() { f(i); }, row.help);
        }
    }
    if (v.color) {
        if (!v.barsOnly) {
        add(rx, y + 2, labelW - 4, 11, &Frontend::drawPackRowLabel, -1)->text = v.colorLabel;
        const int step = std::min(30, (rw - labelW) / 11);
        for (int i = 0; i < 11; ++i) {
            V::Choice c;
            c.color = i < 10 ? int(kSwatches[i]) : V::kRainbow;
            cv_.choices.push_back(c);
            Widget* w = add(rx + labelW + i * step, y + 1, step - 7, step - 7, &Frontend::drawCreatorSquare, int(cv_.choices.size()) - 1);
            w->user = i < 10 ? (!v.rainbow && v.rgb == kSwatches[i]) : v.rainbow;
            w->value = std::to_string(c.color);
            if (i < 10)
                act(w, [f = v.setRgb, i]() { f(kSwatches[i]); }, "");
            else
                act(w, [f = v.setRainbow, on = v.rainbow]() { f(!on); }, "Rainbow");
        }
        y += step + 2;
        }
        float hsv[3];
        rgbToHsv(v.rgb, hsv);
        static const char* const kNames[3] = {"Hue", "Saturation", "Brightness"};
        for (int k = 0; k < 3; ++k, y += 17) {
            V::Bar b;
            b.look = V::Bar::Look(V::Bar::kHue + k);
            std::copy(hsv, hsv + 3, b.hsv);
            b.max = k ? 100 : 359, b.step = k ? 5 : 6;
            b.at = int(hsv[k] * float(k ? 100 : 359) + 0.5f);
            b.set = [f = v.setRgb, h0 = hsv[0], s0 = hsv[1], v0 = hsv[2], k, this](int at) {
                float n[3] = {h0, s0, v0};
                n[k] = float(at) / float(k ? 100 : 359);
                f(hsvToRgb(n[0], n[1], n[2]));
                screenPack();
            };
            cv_.bars.push_back(b);
            add(rx, y + 4, labelW - 4, 11, &Frontend::drawPackRowLabel, -2)->text = kNames[k];
            sliderBar(root_, rx + labelW, y, rw - labelW, 16, b.at, b.max, b.step, b.set);
            Widget* s = root_->child;
            s->draw = &Frontend::drawCreatorBar;
            s->id = int16_t(k);
            s->value += "|" + std::to_string(v.rgb);
        }
    }
    // the preview: the rest of the panel
    const int pb = l.py + l.ph - 10;
    creatorStage[0] = rx, creatorStage[1] = y + 6, creatorStage[2] = rw, creatorStage[3] = std::max(0, pb - y - 6);
    creatorFloor = float(pb) - 8.0f;
    if (creatorStage[3] < 40 || (v.demo < 0 && v.preview.empty() && v.image.empty() && !v.showBlood)) creatorStage[2] = creatorStage[3] = 0;
    if (v.showBlood && creatorStage[2] > 0) {   // the Player Blood's mark at the left, the creature at the right
        const int third = creatorStage[2] / 3;
        packMark_ = add(creatorStage[0] + 4, creatorStage[1] + 4, third - 8, creatorStage[3] - 8, &Frontend::drawPackMark);
        packMark_->value = packMarkValue();
        creatorStage[0] += third, creatorStage[2] -= third;
    }

    if (!v.image.empty() && creatorStage[2] > 0)
        add(creatorStage[0] + 8, creatorStage[1] + 8, creatorStage[2] - 16, creatorStage[3] - 16, &Frontend::drawPackPicture)->value = v.image;

    // Pack: Off / On at the top right; Reset Pack and Back under the parts
    if (!v.corner.options.empty()) {   // (the page's own choice there)
        add(l.px + l.pw - 178, l.ty + 14, 66, 11, &Frontend::drawPackRowLabel, -3)->text = v.corner.label;
        for (int i = 0; i < 2; ++i) {
            Widget* b = add(l.px + l.pw - 108 + i * 48, l.ty + 10, 46, 21, &Frontend::drawCreatorChip, 900 + i);
            b->text = v.corner.options[size_t(i)];
            b->user = v.corner.now == i ? 1 : 0;
            act(b, [f = v.corner.pick, i]() { f(i); }, "");
        }
    } else if (v.toggle)
        add(l.px + l.pw - 168, l.ty + 14, 56, 11, &Frontend::drawPackRowLabel, -3)->text = "Pack";
    for (int i = 0; i < 2 && v.toggle; ++i) {
        Widget* b = add(l.px + l.pw - 108 + i * 48, l.ty + 10, 46, 21, &Frontend::drawCreatorChip, 900 + i);
        b->text = i ? "On" : "Off";
        b->user = (v.packOn ? 1 : 0) == i ? 1 : 0;
        act(b, (v.packOn ? 1 : 0) == i ? std::function<void()>([]() {}) : v.toggle, "");
    }
    const int bw = (l.lw - 6) / 2, by = l.py + l.ph - 34;
    Widget* rs = add(l.lx - 8, by, bw + 14, l.bh, &Frontend::drawCreatorButton, 0);
    rs->text = v.resetLabel.empty() ? "Reset Pack" : v.resetLabel, rs->seed = 61;
    act(rs, v.reset, "");
    for (int i = 0; i < 2; ++i) {
        const int half = (l.lw - 2) / 2;
        Widget* b = add(l.lx - 8 + i * (half + 6), by - kAllRow, half, l.bh, &Frontend::drawCreatorButton, 2 + i);
        b->text = i ? "All Off" : "All On", b->seed = 63 + i * 7;
        act(b, i ? v.allOff : v.allOn, "");
    }
    Widget* bk = add(l.lx + bw + 12, by, bw - 8, l.bh, &Frontend::drawCreatorButton, 1);
    bk->text = "Back", bk->seed = 77;
    bk->nav = true;   // (Back replaces the page: not built again)
    setHandlers(bk, [this](Widget&) {
        walking_ = false;
        if (const auto f = pv_.back) f();
    }, &Frontend::hitRect);
    // (drawn first: the panel, the dividers, the title, the preview's frame)
    add(l.px, l.ty, l.pw, l.py + l.ph - l.ty, &Frontend::drawPackGround)->text = v.title;
    if (classic) {
        Widget* esc = add(0, 0, 0, 0, &Frontend::drawCreatorNone);
        setHandlers(esc, [this](Widget&) {
            walking_ = false;
            if (const auto f = pv_.back) f();
        }, &Frontend::hitNever);
        esc->tag = 1;
        return;
    }
    remakeTabs_ = np > 1 ? np : 0, rTabCur_ = v.part;
    rTabFn_ = [this](int i) { packSelect(i); };
    rScroll_ = [this](int dir) {
        const int f = packListScroll_;
        packListScroll_ += dir > 0 ? 1 : -1;
        screenPack();
        return packListScroll_ != f;
    };
    rHelp_[0] = l.px + l.pw / 2, rHelp_[1] = 465, rHelp_[2] = l.pw - 40;
    if (cw_ < 740) rHelp_[1] = -40;
    remakePrompts(root_, remakeTabs_ > 0, [this]() {
        if (const auto f = pv_.back) f();
    });
    if (remakeFirstFocus_ && !handShown_ && rHome_)
        px_ = rHome_->x + rHome_->w / 2, py_ = rHome_->y + rHome_->h / 2;
}

void Frontend::packSelect(int i)
{
    if (i < 0 || size_t(i) >= pv_.parts.size() || !pv_.select)
        return;
    walking_ = false;
    const auto f = pv_.select;
    f(i);
    screenPack();
    creatorFocus(&Frontend::drawPackLine, i);
}

void Frontend::drawPackGround(Widget& w)
{
    const CreatorLayout& l = cl_;
    const bool classic = sc_ == 1;
    creatorRect(float(l.px), float(l.py), float(l.pw), float(l.ph), 0x0C0A0A, classic ? 0.82f : 0.72f, classic ? 0.82f : 0.72f);
    creatorFrame(float(l.px), float(l.py), float(l.pw), float(l.ph), 1, classic ? 0x908880 : 0x6A1A14, 1);
    creatorRect(float(l.div1), float(l.py + 12), 1, float(l.ph - 24), classic ? 0x605850 : tint(0x8A120C), 0.9f, 0.9f);
    if (creatorStage[2] > 0) {
        const float x = float(creatorStage[0]), y = float(creatorStage[1]), W = float(creatorStage[2]), H = float(creatorStage[3]);
        creatorRect(x, y, W, H, 0x120A08, 0.6f, 0.6f);
        creatorFrame(x, y, W, H, 1, classic ? 0x504A46 : 0x4A2420, 1);
    }
    if (classic)
        creatorText(w.text, float(l.tx - 6), float(l.ty + 8), 20, kCLit, 0, float(l.pw - 240), true);
    else {
        rPaper(float(l.tx), float(l.ty), float(l.tw), float(l.th), 7, 0.0f, 0);
        creatorText(w.text, float(l.tx) + float(l.tw) / 2, float(l.ty) + (float(l.th) - 18) / 2, 18, paperInk(0xD0241A), 1,
                    float(l.tw - 24), true);   // (outline and shadow as the Creator's title: user 2026-12-26)
    }
}

void Frontend::drawPackLine(Widget& w)
{
    const bool classic = sc_ == 1, sel = w.user == 1, lit = (w.flags & 0x40000) != 0;
    const float x = float(w.x), y = float(w.y), W = float(w.w), H = float(w.h);
    if (sel || lit)
        creatorRect(x, y, W, H, classic ? 0x6A1A14 : tint(0x8A120C), sel ? 0.75f : 0.4f, sel ? 0.3f : 0.1f);
    if (sel) creatorRect(x - 5, y, 3, H, classic ? kCLit : tint(0xD0241A), 1, 1);
    creatorRect(x, y + H, W, 0.8f, classic ? 0x403830 : 0x3A201C, 1, 1);
    creatorText(w.text, x + 8, y + H / 2 - 5.5f, 11, classic ? (sel || lit ? kCLit : kCText) : sel || lit ? kWhite : kCream, 0, W - 60, w.tag == 1);
    creatorText(w.value, x + W - 8, y + H / 2 - 4.5f, 9, classic ? kCNote : sel ? kCream : kDim, 2, 46);
}

// a member without a model: its own picture, whole, in the preview's frame
void Frontend::drawPackPicture(Widget& w)
{
    std::shared_ptr<const ReplImage> img;
    if (w.value.rfind("hotd1:", 0) == 0 || w.value.rfind("scene:", 0) == 0) {
        static std::map<std::string, std::shared_ptr<const ReplImage>> made;
        auto it = made.find(w.value);
        if (it == made.end()) {
            auto own = std::make_shared<ReplImage>();
            if (!hotd1Picture || !hotd1Picture(w.value[0] == 'h' ? w.value.substr(6) : w.value, own->width, own->height, own->rgba)) own.reset();
            if (!own) return;   // (not there yet, a scene made in the background: asked again)
            it = made.emplace(w.value, own).first;
        }
        img = it->second;
    } else
        img = texturePacks().loadImage(w.value);
    if (!img)
        return;
    const float k = std::min(float(w.w) / float(img->width), float(w.h) / float(img->height));
    const float W = float(img->width) * k, H = float(img->height) * k;
    creatorPicture(img->rgba, img->width, img->height, float(w.x) + (float(w.w) - W) / 2, float(w.y) + (float(w.h) - H) / 2, W, H, 1.0f);
}

// the focused row's picture: a row's chips carry its number
void Frontend::packFollowFocus()
{
    if (!packShown() || !pv_.focusRow || !root_)
        return;
    for (Widget* w = root_->child; w; w = w->next)
        if (w->draw == &Frontend::drawCreatorChip && w->id >= 0 && w->id < 900 && (w->flags & 0x40000) && size_t(w->id / 16) < pv_.rows.size()) {
            const PackView::Row& row = pv_.rows[size_t(w->id / 16)];
            if ((row.preview.empty() && row.image.empty() && !row.blank) || (row.preview == pv_.preview && row.image == pv_.image))
                return;
            pv_.focusRow(w->id / 16);
            extrasRefresh();
            return;
        }
}

// the rainbow's step of the example's marks now (0 .. kPackMarkSteps - 1), at the speed picked
int Frontend::packMarkStep() const
{
    if (packRainbowPhase >= 0.0f) return int(packRainbowPhase * float(kPackMarkSteps)) % kPackMarkSteps;
    const float speed = pv_.rainbowBlood.on ? pv_.rainbowBlood.speed : 0.2f;
    return int(uint64_t(double(nowMs_) / 1000.0 * speed * kPackMarkSteps) % uint64_t(kPackMarkSteps));
}

// what the marks look like: another value draws them again (only their part of the page)
std::string Frontend::packMarkValue() const
{
    return std::to_string(pv_.playerChoice) + "|" + std::to_string(pv_.playerRgb) + "|" +
           (pv_.playerRainbow ? std::to_string(packMarkStep()) + "." + std::to_string(pv_.rainbowBlood.together) : std::string());
}

// the Player Blood's mark as the game draws it now (the HUD mod's picture for the choice, else painted)
void Frontend::drawPackMark(Widget& w)
{
    hudmods::sync();
    // four of them, one kind of attack each: a bite, claws, a blade, a blow
    static constexpr uint32_t kMarks[4] = {0x29, 0x2A, 0x2B, 0x2C};
    const float cellW = float(w.w) / 2, cellH = float(w.h - 12) / 2;
    for (int m = 0; m < 4; ++m) {
    const hudmods::Element* el = hudmods::registry().find(hudmods::kArcade, hudmods::spriteId(kMarks[m]));
    if (!el || !el->image)
        continue;
    const int choice = pv_.playerChoice;
    const bool own = choice < 2 && el->blood[choice];
    const hudmods::Image& in = own ? *el->blood[choice] : *el->image;
    std::vector<uint8_t> px = in.rgba;
    if (pv_.playerRainbow) {   // (as in play: each mark one color, going round; Together: all the same one)
        const float at = float(packMarkStep()) / float(kPackMarkSteps) + (pv_.rainbowBlood.together == 1 ? 0.0f : float(m) * 0.25f);
        hudmods::bloodPaint(px.data(), px.size() / 4, hsvToRgb(at - std::floor(at), 1.0f, 1.0f));
    }
    else if (!own)
        hudmods::bloodPaint(px.data(), px.size() / 4, pv_.playerRgb);
    const float k = std::min((cellW - 6) / float(in.w), (cellH - 6) / float(in.h));
    const float W = float(in.w) * k, H = float(in.h) * k;
    creatorPicture(px, in.w, in.h, float(w.x) + float(m % 2) * cellW + (cellW - W) / 2, float(w.y) + float(m / 2) * cellH + (cellH - H) / 2, W, H, 1.0f);
    }
    creatorText("Player Blood", float(w.x) + float(w.w) / 2, float(w.y + w.h - 10), 9, sc_ == 1 ? kCNote : kDim, 1, float(w.w));
}

void Frontend::drawPackRowLabel(Widget& w)
{
    creatorText(w.text, float(w.x), float(w.y), 10.5f, sc_ == 1 ? kCText : kCream, 0, float(w.w), w.tag == 1);
}

}   // namespace hotd::game
