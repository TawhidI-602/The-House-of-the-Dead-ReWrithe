// proof 2026-12-17, #122: Video > Aspect "16:9" is a real 16:9 picture (bars on an ultrawide); the old fill choice is
// named "Fill" (aspect 0, the saved default). The picture's half width in arcade units is 192 x (width / height).
#include "check.h"

#include "game/aspect.h"
#include "game/launcher.h"

#include <filesystem>
#include <fstream>

using namespace hotd;
using game::LaunchConfig;

TEST(fixes, aspect_cap_values)
{
    CHECK_NEAR(game::aspectCap(0), 0.0, 1e-9);            // Fill: no limit
    CHECK_NEAR(game::aspectCap(1), 496.0 / 384.0, 1e-9);   // 4:3 (the arcade's screen)
    CHECK_NEAR(game::aspectCap(2), 1.6, 1e-9);             // 16:10
    CHECK_NEAR(game::aspectCap(3), 16.0 / 9.0, 1e-9);      // 16:9 (#122)
}

TEST(fixes, aspect_16_9_caps_an_ultrawide)
{
    // a 3440 x 1440 window (21.5:9): Fill shows 458.7 units each side (more than the game was made for); 16:9 stops at
    // 341.3 (= 192 x 16 / 9), so bars fill the rest; 16:10 at 307.2; 4:3 at 248
    CHECK_NEAR(game::gameHalfW(0, 3440, 1440), 3440.0 * 192.0 / 1440.0, 0.01);
    CHECK_NEAR(game::gameHalfW(3, 3440, 1440), 192.0 * 16.0 / 9.0, 0.01);
    CHECK_NEAR(game::gameHalfW(2, 3440, 1440), 307.2, 0.01);
    CHECK_NEAR(game::gameHalfW(1, 3440, 1440), 248.0, 0.01);
    // the same on a window that already is 16:9: Fill and 16:9 are one picture
    CHECK_NEAR(game::gameHalfW(3, 1920, 1080), game::gameHalfW(0, 1920, 1080), 0.01);
    // a window narrower than the cap (5:4, 1280 x 1024) is not widened: the bars are for wider windows only
    CHECK_NEAR(game::gameHalfW(3, 1280, 1024), 1280.0 * 192.0 / 1024.0, 0.01);
}

TEST(fixes, aspect_3_is_saved_and_loaded)
{
    // launcher.ini aspect=3 comes back as 3 (it was clamped to 2 before #122); 0 (the old "16:9" fill) stays 0
    LaunchConfig::readOnly = false;
    const std::string dir = test::tempDir("fix_aspect");
    const std::string a = dir + "/a.ini";
    for (int v : {0, 1, 2, 3}) {
        LaunchConfig c;
        c.aspect = v;
        c.save(a);
        LaunchConfig l;
        CHECK(l.load(a));
        CHECK_EQ(l.aspect, v);
    }
    LaunchConfig d;
    CHECK_EQ(d.aspect, 0);   // the default is Fill: a player's saved "16:9" (0) keeps the picture it had
}
