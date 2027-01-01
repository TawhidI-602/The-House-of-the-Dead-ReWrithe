// Options > Video > Effects (user 2026-12-28: "some of these mods (the ones that dont require hotd2) could be built into the
// options"): Rainbow Blood, Big Head, Ragdoll, HOTD2 Effects and Bodies Stay on one page of the pack page's kind (game/pack_page.h): the
// effects at the left, the chosen one's switch and options at the right, the game itself as the example (game/effect_demo.h).
// They stay mods inside: the same ids, settings (mods= / modsoff= / modset.), --mod and packs' [uses]
#pragma once

#include "game/pack_page.h"

namespace hotd::game {

// one of them (by its mod.ini type): it is on the Effects page, not on the Mods page
bool isEffectMod(const ModPack& p);
// `s.part` / `s.row`: what is open. changed: after LaunchConfig's mods changed (save, apply)
PackView effectsPageView(LaunchConfig& c, const std::vector<ModPack>& mods, PackPageState& s, std::function<void()> changed);

} // namespace hotd::game
