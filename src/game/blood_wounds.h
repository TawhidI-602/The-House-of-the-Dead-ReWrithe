// Options > Gameplay > Blood Color on Wounds (user 2026-12-29: "like vanilla hotd1 where you change the blood color but the
// model stayed the same"): whether the creatures' open wounds and gore take the Blood Color with the sprays and pools. The
// arcade's own colors leave the wounds red; the Custom color has colored them since v1.3. Arcade models; draws only
#pragma once

#include "game/launcher.h"

namespace hotd::game::bloodwounds {

// LaunchConfig::bloodWounds: 1 on, 0 off, -1 never picked: as it always was, on with Custom alone
inline bool on(const LaunchConfig& c) { return c.bloodWounds < 0 ? c.blood == 5 : c.bloodWounds == 1; }
// an arcade color drawn as a custom one, for its wounds: the game's logic keeps red then
inline bool asCustom(const LaunchConfig& c) { return c.models != 1 && c.blood > 0 && c.blood < 5 && on(c); }
inline bool& drawn()   // what the view and the Gallery draw by now
{
    static bool d = true;
    return d;
}

} // namespace hotd::game::bloodwounds
