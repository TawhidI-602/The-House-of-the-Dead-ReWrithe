// mobile (2026-12-17, docs/mobile.md "Menu zoom"): the phone's menu view (game/menu_zoom.h): zoom 1 is the plain fit
// (the desktop, bit for bit), the zoomed rows reach the touch size, and a tap's menu point is the row that was drawn
#include "check.h"

#include "game/hud.h"
#include "game/menu_zoom.h"

using hotd::game::MenuView;

namespace {
// the plain fit the desktop always had (Hud::pictureRect before the zoom existed)
void plain(int w, int h, float ww, float wh, float& s, float& x0, float& y0)
{
    s = std::min(ww / float(w), wh / float(h));
    x0 = (ww - float(w) * s) / 2.0f;
    y0 = (wh - float(h) * s) / 2.0f;
}
} // namespace

TEST(menuzoom, zoom_1_is_the_plain_fit)
{
    MenuView v;   // zoom 1, any pan
    v.panX = 0.3f, v.panY = -0.2f;
    for (float ww : {2400.0f, 1920.0f, 992.0f, 800.0f})
        for (float wh : {1080.0f, 768.0f, 600.0f}) {
            float s, x, y, ps, px, py;
            v.rect(1066, 480, ww, wh, s, x, y);
            plain(1066, 480, ww, wh, ps, px, py);
            CHECK(s == ps && x == px && y == py);
            // and Hud::pictureRect (the real one, view off) agrees
            hotd::game::Hud::pictureRect(1066, 480, ww, wh, s, x, y);
            CHECK(s == ps && x == px && y == py);
        }
}

TEST(menuzoom, phone_rows_reach_the_touch_size)
{
    // measured: a Remake row is 72 px at 2400 x 1080 (4.5 mm on a 6.5 inch phone); the target is 110 px (7 mm)
    const float z = MenuView::zoomFor(true, 1080);   // (the fallback before a page is built)
    CHECK(z == MenuView::kPhoneZoom);
    CHECK(72.0f * z >= 110.0f);
    MenuView v;
    v.zoom = z;
    float s, x0, y0, s1, a, b;
    v.rect(1066, 480, 2400, 1080, s, x0, y0);
    plain(1066, 480, 2400, 1080, s1, a, b);
    CHECK(std::fabs(s / s1 - z) < 1e-5f);
    // proportional on other phone sizes: a row is the same share of the window's height
    for (int lh : {720, 1080, 1200}) {
        const float zz = MenuView::zoomFor(true, lh);
        CHECK(zz * 72.0f / 1080.0f * float(lh) >= 110.0f * float(lh) / 1080.0f);
    }
    CHECK(MenuView::zoomFor(false, 1080) == 1.0f);   // touch UI off: desktop
    CHECK(MenuView::zoomFor(true, 1600) == 1.0f);    // a tablet's height: plain
}

TEST(menuzoom, tap_lands_on_the_drawn_row)
{
    const float ww = 2400, wh = 1080;
    MenuView v;
    v.zoom = MenuView::kPhoneZoom;
    // a row centred at menu point (533, 200): after any pan the finger on its drawn centre gives that point back
    for (float panY : {0.0f, 0.1f, -0.3f, 0.7f}) {
        for (float panX : {0.0f, -0.2f, 0.25f}) {
            v.panX = panX, v.panY = panY;
            float s, x0, y0, ux, uy;
            v.rect(1066, 480, ww, wh, s, x0, y0);
            const float px = x0 + 533.0f * s, py = y0 + 200.0f * s;   // where the row's middle is drawn
            v.toUnits(1066, 480, ww, wh, px, py, ux, uy);
            CHECK(std::fabs(ux - 533.0f) < 0.01f && std::fabs(uy - 200.0f) < 0.01f);
            // the picture always covers the window
            CHECK(x0 <= 0.001f && y0 <= 0.001f && x0 + 1066.0f * s >= ww - 0.01f && y0 + 480.0f * s >= wh - 0.01f);
        }
    }
}

TEST(menuzoom, the_drawing_and_the_hit_test_share_the_rect)
{
    MenuView& g = hotd::game::Hud::menuView;
    g.zoom = MenuView::kPhoneZoom;
    g.centreOn(1066, 480, 2400, 1080, 533, 100);
    float s, x, y;
    hotd::game::Hud::pictureRect(1066, 480, 2400, 1080, s, x, y);   // (what drawRemake / the hit test call)
    float s2, x2, y2;
    g.rect(1066, 480, 2400, 1080, s2, x2, y2);
    CHECK(s == s2 && x == x2 && y == y2);
    g = MenuView{};   // (back to the desktop's)
}

TEST(menuzoom, drag_scrolls_and_clamps_and_reports_the_edge)
{
    MenuView v;
    v.zoom = MenuView::kPhoneZoom;
    float s, x0, y0, nx, ny;
    v.rect(1066, 480, 2400, 1080, s, x0, y0);
    CHECK(y0 < -100.0f);   // taller than the window: scrolls
    const float left0 = v.drag(1066, 480, 2400, 1080, 0.0f, 50.0f);   // a finger down 50 px: the picture follows
    v.rect(1066, 480, 2400, 1080, s, nx, ny);
    CHECK(std::fabs(ny - (y0 + 50.0f)) < 0.01f && std::fabs(left0) < 0.01f);
    const float left1 = v.drag(1066, 480, 2400, 1080, 0.0f, 5000.0f);   // far: the top edge: the rest is left over
    v.rect(1066, 480, 2400, 1080, s, nx, ny);
    CHECK(std::fabs(ny) < 0.01f && left1 > 4000.0f);
    // reveal: a focus below the window scrolls just enough (40 units clear of the edge)
    v.reveal(1066, 480, 2400, 1080, 533, 470);
    v.rect(1066, 480, 2400, 1080, s, nx, ny);
    CHECK(std::fabs((ny + 470.0f * s) - (1080.0f - 40.0f * s)) < 0.5f || std::fabs(ny + 480.0f * s - 1080.0f) < 0.01f);
    // a page whose rows fit: centreOn puts their middle in the window's middle
    v.centreOn(1066, 480, 2400, 1080, 533, 240);
    v.rect(1066, 480, 2400, 1080, s, nx, ny);
    CHECK(std::fabs((ny + 240.0f * s) - 540.0f) < 0.5f);
}

TEST(menuzoom, zoom_follows_the_pages_row_height)
{
    // a main menu's paper rows (30 units, 67 px at 1080) and a settings list's slim rows (24 units, 54 px)
    for (int units : {30, 24, 40}) {
        const float z = MenuView::zoomForRows(true, 1080, units);
        const float rowPx = float(units) * (1080.0f / 480.0f) * z;
        CHECK(rowPx >= 108.0f || z == MenuView::kMaxZoom);
        CHECK(z >= MenuView::kMinZoom && z <= MenuView::kMaxZoom);
        CHECK(rowPx >= 100.0f);   // every page's row reaches the touch size (110 px, 7 mm) within the 2x cap, +-8 %
    }
    // proportional: the same page on a 720 px high phone: the same zoom (rows are the same share of the height)
    CHECK(MenuView::zoomForRows(true, 720, 24) == MenuView::zoomForRows(true, 1080, 24));
    CHECK(MenuView::zoomForRows(true, 1080, 0) == MenuView::kPhoneZoom);   // no rows known yet
    CHECK(MenuView::zoomForRows(false, 1080, 24) == 1.0f);                 // touch UI off: the desktop
    CHECK(MenuView::zoomForRows(true, 1800, 24) == 1.0f);                  // a tablet
}

TEST(menuzoom, paper_pages_fit_whole_slim_lists_scroll)
{
    // the main menu: rows 32 apart, logo to panel foot 364 units: capped so all of it is on screen
    const float zm = MenuView::zoomForRows(true, 1080, 32, 364);
    CHECK(zm <= 480.0f / 364.0f + 1e-5f && zm >= 1.0f);
    CHECK(zm * 364.0f <= 480.0f + 0.01f);
    CHECK(32.0f * 2.25f * zm >= 85.0f);   // still 5-6 mm rows
    // a slim list (26 apart) keeps its row zoom whatever its extent (it scrolls)
    CHECK(MenuView::zoomForRows(true, 1080, 26, 400) == MenuView::zoomForRows(true, 1080, 26, 0));
    // never below 1, and no extent known: the row zoom
    CHECK(MenuView::zoomForRows(true, 1080, 32, 900) == 1.0f);
    CHECK(MenuView::zoomForRows(true, 1080, 32, 0) == MenuView::zoomForRows(true, 1080, 32));
}
