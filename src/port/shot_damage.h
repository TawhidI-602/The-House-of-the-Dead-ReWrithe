// "Shot Damage" (GitHub #65; docs/shot_damage.md): a percent on what a player's shot takes from a creature or a boss, in
// Story (Arcade) and Horde. 100: the arcade's own numbers, untouched.
#pragma once

#include <algorithm>
#include <cstdint>

namespace hotd::port {

constexpr int kShotDamageMin = 25, kShotDamageMax = 400, kShotDamageNormal = 100;

// d x pct %, rounded; a hit that did damage keeps at least 1
inline int32_t shot_damage(int32_t d, int pct)
{
    if (pct == kShotDamageNormal || d <= 0)
        return d;
    return std::clamp((d * pct + 50) / 100, 1, 30000);
}

} // namespace hotd::port
