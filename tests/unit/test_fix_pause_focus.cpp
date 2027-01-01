// proof 2026-12-17: the window's focus coming back never releases the game's pause. Alt+Tab in the pause menu's Settings
// (the menu screen over the held game) used to call Audio::pause(false) and the music went on under the pause.
#include "check.h"

#include "game/audio.h"

using namespace hotd;

TEST(fixes, pause_focus_holds_are_separate)
{
    game::Audio a;
    CHECK(!a.held());
    a.pause(true);                 // the pause menu
    CHECK(a.held());
    a.focusHold(true);             // Alt+Tab away in Settings
    CHECK(a.held());
    a.focusHold(false);            // and back: still paused
    CHECK(a.held());
    a.pause(false);                // Continue
    CHECK(!a.held());
}

TEST(fixes, focus_alone_holds_and_releases)
{
    game::Audio a;
    a.focusHold(true);
    CHECK(a.held());
    a.pause(true);
    a.pause(false);                // the game's pause ends while the window is away: still held
    CHECK(a.held());
    a.focusHold(false);
    CHECK(!a.held());
}
