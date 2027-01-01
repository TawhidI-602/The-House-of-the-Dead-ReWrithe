// proof 2026-12-17, #104: F9 (the light guns' calibration) needs Shift during live play; a Sinden border button mapped
// to F9 no longer takes the next trigger pulls as calibration targets in the middle of the shooting.
#include "check.h"

#include "game/gun_keys.h"

using namespace hotd;

TEST(fixes, f9_needs_shift_in_live_play)
{
    // (guns on, not paused)
    CHECK(!game::f9StartsCalibration(true, false, /*livePlay*/ true, /*shift*/ false));   // the bug: F9 alone in the shooting
    CHECK(game::f9StartsCalibration(true, false, true, true));                           // Shift + F9 in the shooting
    CHECK(game::f9StartsCalibration(true, false, false, false));                         // F9 in the menus / cut-scenes, as before
    CHECK(game::f9StartsCalibration(true, false, false, true));
}

TEST(fixes, f9_ignored_without_guns_or_while_paused)
{
    for (bool live : {false, true})
        for (bool shift : {false, true}) {
            CHECK(!game::f9StartsCalibration(false, false, live, shift));   // no light gun connected
            CHECK(!game::f9StartsCalibration(true, true, live, shift));     // paused
        }
}
