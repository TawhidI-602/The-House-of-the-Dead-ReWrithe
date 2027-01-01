// mobile (2026-12-17, docs/mobile.md): the touch rules (game/touch_input.h): a tap's aim on the picture (aspect and
// pillarbox aware), the buttons, the fingers (no phantom players: one gun, the second finger reloads / presses)
#include "check.h"

#include "game/touch_input.h"

using namespace hotd::touch;

namespace {
// main.cpp's gameHalfW
float halfW(int aspect, int lw, int lh)
{
    const float win = float(lw) * 192.0f / float(lh);
    return aspect == 1 ? (win < 248.0f ? win : 248.0f) : aspect == 2 ? (win < 307.2f ? win : 307.2f) : win;
}
} // namespace

TEST(touch, aim_widescreen_whole_window)
{
    const int lw = 2400, lh = 1080;
    const float h = halfW(0, lw, lh);
    Aim m = aimAt(1200, 540, lw, lh, h);
    CHECK(m.onScreen);
    CHECK(std::fabs(m.x) < 0.01f && std::fabs(m.y) < 0.01f);
    CHECK(aimAt(0, 0, lw, lh, h).onScreen);                 // the corner pixel: on the picture (a touch has no off-screen)
    CHECK(aimAt(float(lw) - 1, float(lh) - 1, lw, lh, h).onScreen);
    CHECK(std::fabs(aimAt(0, 540, lw, lh, h).x + h) < 0.5f);   // the left edge is -halfW (a pixel's middle)
    CHECK(std::fabs(aimAt(1200, 0, lw, lh, h).y + 192.0f) < 0.5f);
}

TEST(touch, aim_pillarbox_bars_are_off_screen)
{
    const int lw = 2400, lh = 1080;
    const float h4 = halfW(1, lw, lh);   // 4:3: 248
    CHECK(std::fabs(h4 - 248.0f) < 0.001f);
    // the 4:3 picture is 1395 px wide: bars of 502 px each side
    CHECK(aimAt(520, 540, lw, lh, h4).onScreen);
    CHECK(!aimAt(480, 540, lw, lh, h4).onScreen);   // in the bar: the off-screen shot (reload)
    CHECK(!aimAt(1950, 540, lw, lh, h4).onScreen);
    const float h16 = halfW(2, lw, lh);  // 16:10: 307.2
    CHECK(aimAt(1200 + 300, 540, lw, lh, h16).onScreen);
    CHECK(!aimAt(2300, 540, lw, lh, h16).onScreen);
    // a window narrower than the picture's shape: the whole window is the picture
    CHECK(aimAt(5, 540, 1280, 1024, halfW(1, 1280, 1024)).onScreen);
}

TEST(touch, buttons_by_page)
{
    const int lw = 2400, lh = 1080;
    const Layout l = layoutFor(lw, lh);
    CHECK(l.pause.x + l.pause.w <= float(lw) && l.start.x + l.start.w <= l.pause.x);
    CHECK(l.pause.h >= 48.0f);
    const float px = l.pause.x + 5, py = l.pause.y + 5;
    CHECK(hit(l, Page::Game, px, py) == Button::Pause);
    CHECK(hit(l, Page::Game, l.start.x + 5, l.start.y + 5) == Button::Start);
    CHECK(hit(l, Page::Menu, px, py) == Button::None);   // no Pause in the menus
    CHECK(hit(l, Page::Menu, l.back.x + 5, l.back.y + 5) == Button::Back);
    CHECK(hit(l, Page::Game, l.back.x + 5, l.back.y + 5) == Button::None);
    CHECK(hit(l, Page::None, px, py) == Button::None);
    CHECK(hit(l, Page::Game, 1200, 540) == Button::None);
    Layout tiny = layoutFor(300, 200);
    CHECK(tiny.pause.h >= 48.0f);
}

TEST(touch, one_gun_second_finger_reloads)
{
    Gestures g;
    g.setScreen(2400, 1080, Page::Game);
    Gestures::Answer a = g.mouseDown(1200, 540);   // the first finger: the gun
    CHECK(!a.drop && a.press == Button::None);
    a = g.fingerDown(1200, 540);
    CHECK(!a.reload && a.press == Button::None);
    CHECK(!g.mouseMotion().drop);
    a = g.fingerDown(800, 400);                    // a second finger: the reload, no second gun
    CHECK(a.reload);
    g.fingerUp();
    g.fingerUp();
    CHECK(g.fingers() == 0);
    // a lone finger never reloads
    a = g.fingerDown(1000, 500);
    CHECK(!a.reload);
    g.cancel();
    CHECK(g.fingers() == 0);
}

TEST(touch, button_finger_is_no_gun)
{
    Gestures g;
    g.setScreen(2400, 1080, Page::Game);
    const Layout l = layoutFor(2400, 1080);
    Gestures::Answer a = g.mouseDown(l.pause.x + 4, l.pause.y + 4);
    CHECK(a.drop && a.press == Button::Pause);
    g.fingerDown(l.pause.x + 4, l.pause.y + 4);    // (its finger event, after the mouse's: nothing more)
    CHECK(g.mouseMotion().drop);                   // dragging off the button stays dropped
    CHECK(g.mouseUp().drop);
    CHECK(!g.mouseMotion().drop);                  // lifted: the next touch is a gun again
    g.fingerUp();
    // the gun finger down, then a second finger on Start: the button, not a reload
    g.mouseDown(900, 500);
    g.fingerDown(900, 500);
    a = g.fingerDown(l.start.x + 4, l.start.y + 4);
    CHECK(a.press == Button::Start && !a.reload);
    // in the menus a second finger is nothing (no reload outside play)
    g.setScreen(2400, 1080, Page::Menu);
    a = g.fingerDown(800, 400);
    CHECK(!a.reload && a.press == Button::None);
}

// every combination of the three reload methods (game/touch_input.h Options)
TEST(touch, reload_methods_combinations)
{
    const int lw = 2400, lh = 1080;
    const Layout l = layoutFor(lw, lh);
    for (int bits = 0; bits < 8; ++bits) {
        Options o;
        o.offscreen = bits & 1, o.button = bits & 2, o.edge = bits & 4;
        // a tap on the picture shoots; in the black bars: the reload when offscreen, else nothing
        CHECK(tapAction(true, false, o) == TapAction::Shoot);
        CHECK(tapAction(false, false, o) == (o.offscreen ? TapAction::Reload : TapAction::Ignore));
        // the edge strip: a reload only with the edge method on, else the tap is a plain shot on the picture
        CHECK(tapAction(true, true, o) == (o.edge ? TapAction::Reload : TapAction::Shoot));
        CHECK(tapAction(false, true, o) == (o.edge ? TapAction::Reload : (o.offscreen ? TapAction::Reload : TapAction::Ignore)));
        // the Reload button: only with the button method on, in play; the finger is no gun
        Gestures g;
        g.setScreen(lw, lh, Page::Game, o);
        const Gestures::Answer a = g.mouseDown(l.reload.x + 4, l.reload.y + 4);
        CHECK((a.press == Button::Reload) == o.button);
        CHECK(a.drop == o.button);
        g.mouseUp();
        g.cancel();
        // the second finger: a reload only with the off-screen method on
        g.mouseDown(900, 500);
        g.fingerDown(900, 500);
        CHECK(g.fingerDown(700, 400).reload == o.offscreen);
        CHECK(hit(l, Page::Menu, l.reload.x + 4, l.reload.y + 4, o) == Button::None);   // (not in the menus)
    }
}

TEST(touch, edge_strip_is_thin_and_on_the_sides)
{
    const float w = 2400.0f;
    CHECK(inEdgeStrip(0, 0, w));
    CHECK(inEdgeStrip(w * kEdgeStrip - 1, 0, w));
    CHECK(!inEdgeStrip(w * kEdgeStrip + 1, 0, w));        // thin: 4 % each side, creatures nearby stay shootable
    CHECK(!inEdgeStrip(w * 0.5f, 0, w));
    CHECK(inEdgeStrip(w - 1, 0, w));
    CHECK(!inEdgeStrip(w - w * kEdgeStrip - 1, 0, w));
    CHECK(kEdgeStrip <= 0.05f);
    CHECK(inEdgeStrip(2050, 100, 2000) && !inEdgeStrip(1300, 100, 2000));                   // (a picture that does not start at 0)
}
