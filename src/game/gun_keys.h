// Which key presses start the light guns' calibration, as plain numbers so a unit test can hold them (proof 2026-12-17, #104).
#pragma once

namespace hotd::game {

// F9 starts the light-gun calibration: always when the guns are on and the game is not paused, except in live play (the
// shots on: game_mode 4 and shot_enable) where it needs Shift as well (#104: a Sinden border button mapped to F9 took the
// next two trigger pulls as calibration targets in the middle of the shooting)
inline bool f9StartsCalibration(bool gunsActive, bool paused, bool livePlay, bool shift)
{
    return gunsActive && !paused && (!livePlay || shift);
}

} // namespace hotd::game
