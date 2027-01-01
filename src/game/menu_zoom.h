// mobile (2026-12-17, docs/mobile.md "Menu zoom"): the phone's menu view, pure (no SDL, no GL). The menus keep their own
// layout (480 units high, as wide as the window); on a phone the picture is shown `zoom` times larger and the part of it
// in the window is panned by a finger's drag. Everything that places or hit-tests the menu picture (the drawing, a tap's
// menu point) goes through rect() / toUnits(), so a tap lands on the row that was drawn under the finger. Desktop: zoom 1,
// pan 0: rect() is exactly the plain "fit and centre" it replaces (Hud::pictureRect).
#pragma once

#include <algorithm>
#include <cmath>

namespace hotd::game {

struct MenuView {
    float zoom = 1.0f;           // the picture's size over its fitted size (1: the plain fit)
    float panX = 0.0f, panY = 0.0f;   // how far the picture is moved from its centred place, as a share of the window (so the window's pixel and unit sizes agree)

    // a phone's zoom: the measured Remake rows are 72 px at 1080 px high (4.5 mm on a 6.5 inch phone); 1.55 makes them
    // 112 px (7 mm). It is a ratio of the window, so every phone size gets the same share of its screen. A taller window
    // (a tablet: 1300+ px high) keeps the plain size: its rows are already big enough
    static constexpr float kPhoneZoom = 1.55f;
    static float zoomFor(bool touchUi, int windowHeight) { return touchUi && windowHeight > 0 && windowHeight <= 1300 ? kPhoneZoom : 1.0f; }
    // the zoom that makes a page's rows (rowUnits: their median height in menu units) kRowShare of the window's height
    // (110 px of 1080 = 7 mm on a 6.5 inch phone), kept within 1.3 .. 2: a main menu's tall paper rows (30 units) get
    // 1.63, a settings list's slim rows (24 units) 2.0 (108 px). rowUnits <= 0 (no rows known): kPhoneZoom
    static constexpr float kRowShare = 110.0f / 1080.0f, kMinZoom = 1.3f, kMaxZoom = 2.0f;
    // extentUnits: the page's whole content height (logo / title to the panel's foot; 0: unknown). A page of wide paper rows
    // (pitch >= kPaperPitch units: 5-6 mm rows are fine) is capped so all of it fits the screen (never below 1); slim lists
    // keep the row zoom and scroll
    static constexpr int kPaperPitch = 30;
    static float zoomForRows(bool touchUi, int windowHeight, int rowUnits, int extentUnits = 0)
    {
        if (!touchUi || windowHeight <= 0 || windowHeight > 1300)
            return 1.0f;
        if (rowUnits <= 0)
            return kPhoneZoom;
        const float z = std::clamp(kRowShare * 480.0f / float(rowUnits), kMinZoom, kMaxZoom);
        return rowUnits >= kPaperPitch && extentUnits > 0 ? std::max(1.0f, std::min(z, 480.0f / float(extentUnits))) : z;
    }

    // the picture (w x h units) in a ww x wh window: scale (window pixels a unit) and top-left. zoom 1: the fit, centred
    void rect(int w, int h, float ww, float wh, float& scale, float& x0, float& y0) const
    {
        scale = std::min(ww / float(w), wh / float(h)) * zoom;
        const float pw = float(w) * scale, ph = float(h) * scale;
        x0 = (ww - pw) / 2.0f, y0 = (wh - ph) / 2.0f;
        if (zoom == 1.0f)
            return;   // (desktop: bit for bit the plain fit)
        // a picture larger than the window covers it: the pan stays inside; a smaller one stays centred
        x0 = pw > ww ? std::clamp(x0 + panX * ww, ww - pw, 0.0f) : x0;
        y0 = ph > wh ? std::clamp(y0 + panY * wh, wh - ph, 0.0f) : y0;
    }
    // the menu point (units) under a window pixel
    void toUnits(int w, int h, float ww, float wh, float px, float py, float& ux, float& uy) const
    {
        float s, x0, y0;
        rect(w, h, ww, wh, s, x0, y0);
        ux = (px - x0) / s, uy = (py - y0) / s;
    }
    // a finger's drag of dx, dy window pixels: the picture follows the finger. Returns the vertical part the picture
    // could not follow (it is at its edge): the menu's own lists take that as a wheel
    float drag(int w, int h, float ww, float wh, float dx, float dy)
    {
        float s, x0, y0;
        rect(w, h, ww, wh, s, x0, y0);   // (the clamped place now: the pan restarts from it)
        setPan(w, h, ww, wh, x0 + dx, y0 + dy);
        float s2, nx, ny;
        rect(w, h, ww, wh, s2, nx, ny);
        return dy - (ny - y0);
    }
    // put the menu point (ux, uy) in the window's middle (the page's first view); the pan clamps
    void centreOn(int w, int h, float ww, float wh, float ux, float uy)
    {
        float s, x0, y0;
        rect(w, h, ww, wh, s, x0, y0);
        setPan(w, h, ww, wh, ww / 2.0f - ux * s, wh / 2.0f - uy * s);
    }
    // the keyboard / pad moved the focus to (ux, uy): scroll just enough to show it, `margin` units clear of the edges
    void reveal(int w, int h, float ww, float wh, float ux, float uy, float margin = 40.0f)
    {
        float s, x0, y0;
        rect(w, h, ww, wh, s, x0, y0);
        float nx = x0, ny = y0;
        const float m = margin * s;
        const float px = x0 + ux * s, py = y0 + uy * s;
        if (px < m) nx += m - px;
        else if (px > ww - m) nx -= px - (ww - m);
        if (py < m) ny += m - py;
        else if (py > wh - m) ny -= py - (wh - m);
        setPan(w, h, ww, wh, nx, ny);
    }

private:
    // the picture's top-left x0, y0 asked for: stored as the pan from the centred place
    void setPan(int w, int h, float ww, float wh, float x0, float y0)
    {
        const float pw = float(w) * std::min(ww / float(w), wh / float(h)) * zoom, ph = float(h) * std::min(ww / float(w), wh / float(h)) * zoom;
        panX = (x0 - (ww - pw) / 2.0f) / ww, panY = (y0 - (wh - ph) / 2.0f) / wh;
    }
};

// a finger's tap or drag on the menu: a move shorter than this (window pixels, a fraction of the window's height) is
// still a tap (a finger rolls a little), longer is a scroll
inline float menuDragThreshold(int windowHeight) { return std::max(10.0f, float(windowHeight) * 0.018f); }

} // namespace hotd::game
