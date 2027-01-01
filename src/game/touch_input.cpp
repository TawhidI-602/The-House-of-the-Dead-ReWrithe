// mobile (2026-12-17, docs/mobile.md): the touch screen's input rules (touch_input.h)
#include "game/touch_input.h"

#include <algorithm>
#include <cmath>

namespace hotd::touch {

Aim aimAt(float px, float py, int lw, int lh, float halfW)
{
    Aim a;
    // a touch is an absolute pointer put on a pixel's middle: main's gunPoint clamps it to 0.5 .. size - 0.5
    px = std::clamp(px, 0.5f, std::max(float(lw) - 0.5f, 0.5f));
    py = std::clamp(py, 0.5f, std::max(float(lh) - 0.5f, 0.5f));
    const float half = float(std::max(lh, 1)) * 0.5f;
    a.x = (px - float(lw) * 0.5f) * 192.0f / half;
    a.y = (py - float(lh) * 0.5f) * 192.0f / half;
    a.onScreen = std::fabs(a.x) < halfW - 1e-3f && std::fabs(a.y) < 192.0f;
    return a;
}

Layout layoutFor(int lw, int lh)
{
    // finger-sized: 12 % of the height tall (never under 48 px), 1.6 x as wide, 2 % in from the corner
    const float h = std::max(48.0f, float(lh) * 0.12f), w = h * 1.6f, m = float(lh) * 0.02f;
    Layout l;
    l.pause = Rect{float(lw) - m - w, m, w, h};
    l.start = Rect{l.pause.x - m - w, m, w, h};
    l.back = Rect{m, m, w, h};
    l.reload = Rect{float(lw) - m - w, float(lh) - m - h, w, h};
    return l;
}

Button hit(const Layout& l, Page page, float px, float py, const Options& o)
{
    if (page == Page::Game) {
        if (l.pause.has(px, py)) return Button::Pause;
        if (l.start.has(px, py)) return Button::Start;
        if (o.button && l.reload.has(px, py)) return Button::Reload;
    } else if (page == Page::Menu) {
        if (l.back.has(px, py)) return Button::Back;
    }
    return Button::None;
}

void Gestures::setScreen(int lw, int lh, Page page, const Options& o)
{
    layout_ = layoutFor(lw, lh);
    page_ = page;
    opt_ = o;
}

Gestures::Answer Gestures::mouseDown(float px, float py)
{
    Answer a;
    a.press = hit(layout_, page_, px, py, opt_);
    swallow_ = a.press != Button::None;
    a.drop = swallow_;
    return a;
}

Gestures::Answer Gestures::mouseUp()
{
    Answer a;
    a.drop = swallow_;
    swallow_ = false;
    return a;
}

Gestures::Answer Gestures::fingerDown(float px, float py)
{
    Answer a;
    // the first finger is the gun (its touch-mouse events already came); a later one is a button, else the reload
    if (fingers_ >= 1) {
        a.press = hit(layout_, page_, px, py, opt_);
        a.reload = a.press == Button::None && page_ == Page::Game && opt_.offscreen;
    }
    ++fingers_;
    return a;
}

void Gestures::fingerUp()
{
    fingers_ = std::max(0, fingers_ - 1);
}

bool inEdgeStrip(float px, float areaX, float areaW)
{
    const float w = areaW * kEdgeStrip;
    return px < areaX + w || px >= areaX + areaW - w;
}

TapAction tapAction(bool geomOnScreen, bool inStrip, const Options& o)
{
    if (inStrip && o.edge) return TapAction::Reload;
    if (!geomOnScreen) return o.offscreen ? TapAction::Reload : TapAction::Ignore;
    return TapAction::Shoot;
}

} // namespace hotd::touch
