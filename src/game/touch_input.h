// mobile (2026-12-17, docs/mobile.md): the touch screen's input rules, pure (no SDL, no window): where a tap aims, the
// on-screen buttons (Start / Pause in play, Back in the menus), and which fingers count. main.cpp feeds it the touch
// events and acts on what it answers (touch_ui in main.cpp). The shot itself is the game's own path: a tap is SDL's
// touch mouse (the first finger = player 1's / the touch's player's gun), and a tap off the picture (the Aspect's black
// bars) is the arcade's off-screen shot = the reload, exactly as a mouse's.
#pragma once

namespace hotd::touch {

// the arcade screen's units (496 x 384: +-248 across at 4:3, +-192 down), as GameView::toArcade gives them in the
// widescreen / hor+ view: x scaled by the window's height, so a window wider than 4:3 shows more at the sides
struct Aim {
    float x = 0, y = 0;     // arcade units, 0,0 = the window's middle
    bool onScreen = false;  // on the picture: the shot hits the screen; false: off it = the reload
};
// a tap at window pixel (px, py) of an lw x lh window; halfW: the picture's half width in arcade units (main's
// gameHalfW: 4:3 248, 16:10 307.2, widescreen the window's own)
Aim aimAt(float px, float py, int lw, int lh, float halfW);

// the reload methods, independent (a phone Controls page; launcher.ini touchoffreload= touchreloadbtn= touchedgereload=):
//   offscreen: a tap off the picture (the black bars) is the arcade's off-screen shot = the reload, and a second finger
//              down in play reloads (a tap off the picture with this off is ignored)
//   button:    an on-screen Reload button (bottom right in play); its finger never fires a shot
//   edge:      HOTD 2's border reload: a tap in a thin strip along the left / right edges is a reload, not a shot
struct Options {
    bool offscreen = true, button = false, edge = false;
};
constexpr float kEdgeStrip = 0.04f;   // the strip's width, a fraction of the picture's width: thin, creatures near the edge stay shootable
bool inEdgeStrip(float px, float areaX, float areaW);
enum class TapAction { Shoot, Reload, Ignore };
// what a tap does: geomOnScreen: it lands on the picture (aimAt .onScreen); inStrip: it lands in the edge strip
TapAction tapAction(bool geomOnScreen, bool inStrip, const Options& o);

enum class Button { None, Start, Pause, Back, Reload };
struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    bool has(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};
// which buttons the page shows: in play Start + Pause (top right), elsewhere Back (top left)
enum class Page { Menu, Game, None };
struct Layout {
    Rect start, pause, back, reload;
};
Layout layoutFor(int lw, int lh);
Button hit(const Layout& l, Page page, float px, float py, const Options& o = Options{});

// the fingers: what each touch event does. Feed every event in order; the answers say what main does with it.
class Gestures {
public:
    struct Answer {
        bool drop = false;         // a touch-mouse event: do not deliver it (a button's finger is no gun)
        bool reload = false;       // a two-finger tap: the touch's player reloads
        Button press = Button::None;   // a button was tapped
    };
    void setScreen(int lw, int lh, Page page, const Options& o = Options{});
    // the first finger's touch-mouse events (SDL makes them from it, before its finger event)
    Answer mouseDown(float px, float py);
    Answer mouseMotion() const { return Answer{swallow_, false, Button::None}; }
    Answer mouseUp();
    // every finger's events (pixels)
    Answer fingerDown(float px, float py);
    void fingerUp();
    void cancel() { fingers_ = 0; swallow_ = false; }
    int fingers() const { return fingers_; }
private:
    Layout layout_;
    Page page_ = Page::None;
    Options opt_;
    int fingers_ = 0;
    bool swallow_ = false;   // the first finger started on a button: its mouse events are dropped until it lifts
};

} // namespace hotd::touch
