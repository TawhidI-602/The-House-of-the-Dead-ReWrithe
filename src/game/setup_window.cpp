#include "game/setup_window.h"

#include <algorithm>
#include <cmath>

namespace hotd::game {

namespace {
constexpr float kDesignW = 960, kDesignH = 600, kTitleBar = 32;   // (units at 100 %)

SetupSize of(float h) { return {int(std::lround(h * kDesignW / kDesignH)), int(std::lround(h))}; }

// the tallest 8 : 5 window the screen takes under its title bar
float tallest(int workW, int workH, float scale)
{
    return std::max(1.0f, std::min(float(workH) - kTitleBar * scale, float(workW) * kDesignH / kDesignW));
}
} // namespace

SetupSize setupWindowMinimum(int workW, int workH, float scale)
{
    return of(std::min(kDesignH * std::max(scale, 1.0f), std::floor(tallest(workW, workH, scale))));
}

SetupSize setupWindowSize(int workW, int workH, float scale, int savedW, int savedH)
{
    const SetupSize least = setupWindowMinimum(workW, workH, scale);
    if (savedW >= least.w && savedH >= least.h && savedW <= workW && float(savedH) <= float(workH) - kTitleBar * scale)
        return {savedW, savedH};
    const float want = std::max(0.65f * float(workH), kDesignH * std::max(scale, 1.0f));
    return of(std::min(want, std::floor(tallest(workW, workH, scale))));
}

} // namespace hotd::game
