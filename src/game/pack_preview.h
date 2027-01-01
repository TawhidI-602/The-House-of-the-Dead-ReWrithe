// The pack page's example picture (game/pack_page.h): what a row's preview name stands for with the mods an option would
// switch on. Names: a Gallery key ("t76": that body as those mods draw it; "h2_<rig file>": that body wearing that rig
// while its mod is on) or "member:<mod id>" (the mod's own rig or models, the game's own ones while it is off)
#pragma once

#include "game/gallery.h"
#include "game/pack_page.h"

#include <functional>
#include <string>
#include <vector>

namespace hotd::game {

// `g`: the open preview Gallery (the bodies' models); `on`: the mods in effect, highest first; hotd1Looks: the pack page's Zombies pick is HOTD1. An ask with an empty sig:
// no model to show
Gallery::SubjectAsk packSubject(const Gallery& g, const std::string& preview, const std::vector<ModPack>& on, const std::vector<ModPack>& all,
                                bool hotd1Looks, bool blood = false);
// the pack page's Zombies pick is HOTD1
bool packHotd1Looks(const LaunchConfig& c);
// the looks one pick away from the page as it is (each option of each row): read ahead, a pick then shows at once.
// onOf: the mods in effect with a config
std::vector<Gallery::SubjectAsk> packAhead(const Gallery& g, const LaunchConfig& c, const std::vector<ModPack>& all,
                                           const PackPageState& s,
                                           const std::function<std::vector<ModPack>(const LaunchConfig&)>& onOf);
// a member shown by a model (a rig or models of its own)
bool packMemberHasModel(const ModPack& m);
// a member without a model: the picture of its own that shows it ("": none, sounds and scripts)
std::string packMemberPicture(const ModPack& m);

} // namespace hotd::game
