// zombieplay (user 2026-12-17): the zombies, the Magician and Syndy as playable characters (docs/pcmode.md "Zombie
// Characters"). The roster itself is port/zombie_chars.h (data); this is the unlock (any Chapter 4 finish, kept in the
// settings folder's unlocks.ini through game/unlocks.h, shared with the Character Maker's Creature group) and the
// typewriter's per-body placement.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "port/zombie_chars.h"

namespace hotd::game {
class Runtime;
struct DrawModel;
}
namespace hotd::game::zp {

// main: once the settings folder is known. readOnly (a test run without its own folder): the finish is never written.
// HOTD_UNLOCK_ALL=1 (testing, headless proof shots): everything unlocked, nothing written
void init(const std::string& prefDir, bool readOnly);
// (the state itself: one flag the whole program shares, header-only so the menus and the online pages read it too)
inline bool& unlockedFlag()
{
    static bool v = false;
    return v;
}
inline bool unlocked() { return unlockedFlag(); }
// Runtime::game_ending_finish (the ending is over, Arcade or PC Mode, any difficulty, continues allowed)
void onGameCleared();

// the highest character number the pick screens offer (and the online roster accepts from a peer): the extras as they
// were (19) while the zombies are locked, else the whole roster
std::vector<int> pickOrder();   // the pick screens' characters in order: the people, then every creature by its first chapter
inline int lastPick() { return unlocked() ? port::zp::kLastChar : port::zp::kLastBase; }

// The Typing of the Dead 0's typewriter on a body's back (game/typewriter.cpp): in the chest part's own space, the
// default being Rogan's and G's (tuned by hand, user 2026-12-17). A creature type without an entry has the default.
struct TypewriterPlace {
    float scale = 1.1f;
    float at[3] = {1.6f, 1.5f, 0.0f};   // the base on the back: +x up the spine from the chest joint, +y out of the back
    float tiltDeg = 18.0f;              // the top leans toward the head
};
TypewriterPlace typewriterPlace(int bodyType);

// the playable creature bodies (the roster's types): the human body of the cut-scene is drawn as one (creature.cpp
// actor_dress): classMap gives the human part models -> the creature's part of the same class (0: none: not drawn) and
// the role -> model table; retarget then re-poses the draws [first, end) of `body` (a human type `from`) on the
// creature's own bone offsets. Both leave a non-roster `to` alone (false / nothing)
bool isRosterType(int type);
bool classMap(Runtime& rt, int from, int to, std::map<uint32_t, uint32_t>& models, std::map<int, uint32_t>& joints);
void retarget(Runtime& rt, uint32_t body, int from, int to, std::vector<DrawModel>& d, size_t first);

} // namespace hotd::game::zp
