// the setup window at Windows' 125 % and 175 % display scaling (100 / 150 / 200 %: setup_layout.window_sizes): inside the
// screen, its 960 x 600 shape kept, at the display's scale where the screen takes it
#include "check.h"

#include "game/launcher.h"
#include "game/setup_window.h"

#include <cstdlib>
#include <string>

using namespace hotd;

TEST(setup_scaling, window_at_125_and_175_percent)
{
    const std::pair<int, int> areas[] = {{1280, 672}, {1366, 720}, {1920, 1032}, {2560, 1392}, {3840, 2112}, {1080, 1872}};
    for (const auto& [w, h] : areas)
        for (const float sc : {1.25f, 1.75f}) {
            const game::SetupSize least = game::setupWindowMinimum(w, h, sc), open = game::setupWindowSize(w, h, sc, 0, 0);
            const std::string at = std::to_string(w) + "x" + std::to_string(h) + " at " + std::to_string(int(sc * 100));
            CHECK_MSG(open.w <= w && open.h + 32 * sc <= h + 1, at);
            CHECK_MSG(open.w >= least.w && open.h >= least.h && least.w <= w && least.h <= h, at);
            CHECK_MSG(std::abs(open.w * 600 - open.h * 960) <= 960, at);
            if (600 * sc + 32 * sc <= h && 960 * sc <= w) CHECK_MSG(least.h == int(600 * sc) && open.h >= least.h, at);
        }
}
