// zombieplay (user 2026-12-17): the playable zombies, the Magician and Syndy: PC Mode / Character Select characters
// 20.. (after the Extra Characters 7-19, port/game.h). DATA ONLY: one row per character, so the roster is changed here
// and nowhere else (docs/pcmode.md "Zombie Characters"; the reasons for each row: private notes ROSTER.md).
//
// Each plays by a PC character's rules (`base`: its hit points, rounds, damage, reload, hit size, its body type in the
// game logic: first person, nothing changes there); only the DRAWN body differs (Runtime::actor_pm_sync puts `type` in
// actorSwap, the cut-scene bodies are the actor draws of game/creature.cpp, retargeted onto the type's own skeleton by
// game/zombieplay.cpp). They unlock with any Chapter 4 finish (game/zombieplay.h).
#pragma once

#include <cstdint>

namespace hotd::port::zp {

struct Entry {
    const char* name;     // shown on the card (en.txt key)
    int32_t type;         // the creature type drawn (arcade_categories.cpp's table)
    int base;             // the PC character whose rules it plays by (1 Rogan, 2 G, 5 Sophie, 6 Researcher)
    const char* key;      // --char / launcher.ini characters= word
    bool pcModel;         // the 1998 PC files have its model (else: the arcade's draws with --models pc too)
    const char* group;    // the card's group line: "Zombie Characters" / "Special Characters"
    // the hurt cry (the player's hit voice, port/game.h voice_cue): the creature type whose hit voice it is (-1: the
    // cue below), or a fixed arcade cue (0: Rogan's / G's as before). The CUT-SCENE voices are never changed (the
    // original lines of each scene, Rogan / G / both, whatever body is shown)
    int32_t hurtType;
    uint32_t hurtCue;
    const char* hurtNote; // ROSTER.md's "sound" column
    const char* stand;    // the portrait's standing motion (Gallery motion prefixes; "" = the entry's own list)
    // The Typing of the Dead 0's typewriter on this body's back (game/typewriter.cpp), in its chest part's space: scale,
    // base x (up the spine), y (out of the back), z (across), tilt (degrees). The defaults are Rogan's and G's
    float tw[5];
};

constexpr const char* kZombies = "Zombie Characters";
constexpr const char* kSpecial = "Special Characters";

constexpr Entry kRoster[] = {
    // the standard zombie build (the 17-part tree: chest, head, two 3-part arms, hips, two 4-part legs)
    {"Sam", 11, 1, "sam", true, kZombies, 11, 0, "Sam's own hit cry", "MO_z_kamae", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Simon", 16, 1, "simon", true, kZombies, 16, 0, "Simon's own hit cry", "MO_z_saim_kamae", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Neil", 28, 1, "neil", true, kZombies, 28, 0, "Neil's own hit cry", "MO_z_kamae", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Cyril", 29, 1, "cyril", true, kZombies, 29, 0, "Cyril's own hit cry", "MO_z_ono_kamae", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Kageo", 24, 1, "kageo", true, kZombies, 24, 0, "Kageo's own hit cry", "MO_z_kag", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Drake", 37, 1, "drake", true, kZombies, 37, 0, "Drake's own hit cry", "MO_dr_", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Moody", 59, 1, "moody", true, kZombies, 59, 0, "Moody's own hit cry", "MO_mood", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Parlor", 68, 1, "parlor", true, kZombies, 68, 0, "Parlor's own hit cry", "", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Robert", 53, 1, "robert", true, kZombies, 53, 0, "Robert's own hit cry", "MO_z_tetu", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    // the specials: their own cards (user 2026-12-17)
    {"The Magician", 76, 2, "magician", true, kSpecial, -1, 0xA0145Cu, "his boss cry 0xA0145C", "MO_boss4", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Syndy", 10, 5, "syndy", false, kSpecial, -1, 6u, "a large creature's hit cry and the Magician's in turn (port/hurt_set.h kSyndy)", "MO_synd", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
};
constexpr int kCount = int(sizeof kRoster / sizeof kRoster[0]);
constexpr int kLastBase = 19;                 // the Extra Characters' last (port::Game::kPmPcChars + 13 - 1)
constexpr int kFirst = kLastBase + 1;         // the roster's first character number
constexpr int kLastChar = kLastBase + kCount; // the last character number (online: the highest a peer may pick)
static_assert(kLastChar <= 31, "an input's character is 5 bits (net/session.h Input::kCharShift)");

// the creatures with numbers after the roster's: the little ones (user 2026-12-28: "i would like if all little creatures
// from hotd1 and hotd2 are playable"), then (roster3, the same day) every other humanoid creature, the cut ones last
constexpr Entry kMore[] = {
    {"Rubin", 18, 1, "rubin", true, kZombies, 18, 0, "Rubin's own hit cry", "MO_dr_", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Hanzou", 38, 1, "hanzou", true, kZombies, 38, 0, "Hanzou's own hit cry", "", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Ivan", 41, 1, "ivan", true, kZombies, 41, 0, "Ivan's own hit cry", "", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Shawn", 42, 1, "shawn", true, kZombies, 42, 0, "Shawn's own hit cry", "", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Vincent", 43, 1, "vincent", true, kZombies, 43, 0, "Vincent's own hit cry", "", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Lubin", 39, 1, "lubin", true, kZombies, 39, 0, "Lubin's own hit cry", "MO_dr_", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Bourbon", 57, 1, "bourbon", true, kZombies, 57, 0, "Bourbon's own hit cry", "MO_z_kag", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Ebitan A", 3, 1, "ebitan", true, kZombies, 3, 0, "Ebitan A's own hit cry", "MO_z_kamae", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Harris", 47, 1, "harris", true, kZombies, 47, 0, "Harris's own hit cry", "MO_z_kamae", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Burner", 84, 1, "burner", true, kZombies, 84, 0, "Burner's own hit cry", "MO_z_kamae", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Taalu", 83, 1, "taalu", true, kZombies, 83, 0, "Taalu's own hit cry", "MO_z_kamae", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Bentley", 33, 1, "bentley", true, kZombies, 33, 0, "Bentley's own hit cry", "MO_z_kamae", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Samson", 30, 1, "samson", true, kZombies, 30, 0, "Samson's own hit cry", "MO_z_kamae", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Gilmore", 32, 1, "gilmore", true, kZombies, 32, 0, "Gilmore's own hit cry", "MO_z_kamae", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    // (cut: the arcade only, the 1998 PC files have no meshes of them)
    {"Disiprin", 52, 1, "disiprin", false, kZombies, 52, 0, "Disiprin's own hit cry", "MO_z_kamae", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"MrG", 5, 1, "mrg", false, kZombies, 5, 0, "MrG's own hit cry", "MO_mrg", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Neozom", 56, 1, "neozom", false, kZombies, 56, 0, "Neozom's own hit cry", "MO_z_kamae", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
    {"Debu", 12, 1, "debu", false, kZombies, 12, 0, "Debu's own hit cry", "MO_z_kamae", {1.1f, 1.6f, 1.5f, 0.0f, 18.0f}},
};
constexpr int kMoreFirst = 40;
constexpr int kMoreLast = kMoreFirst + int(sizeof kMore / sizeof kMore[0]) - 1;
static_assert(kMoreFirst > kLastChar && kMoreLast < 60, "between the roster and the Character Maker's (60..)");
constexpr bool isMore(int ch) { return ch >= kMoreFirst && ch <= kMoreLast; }
// character ch's row of either table; nullptr: not one of them
constexpr const Entry* entryOf(int ch)
{
    return ch >= kFirst && ch <= kLastChar ? &kRoster[ch - kFirst] : isMore(ch) ? &kMore[ch - kMoreFirst] : nullptr;
}
// f(entry) for every one of both
template <class F> constexpr void each(F f)
{
    for (const Entry& e : kRoster) f(e);
    for (const Entry& e : kMore) f(e);
}

// the enemies' hit voice set (port/enemy.cpp enemy_voice's kSet0): 0 for these types, else 1
constexpr bool voiceSet0(int type)
{
    constexpr uint8_t k[] = {3, 4, 12, 16, 30, 31, 32, 33, 45, 46, 47, 51, 53, 58, 63, 65, 71, 72, 74, 77, 84, 85, 89};
    for (uint8_t v : k)
        if (v == type)
            return true;
    return false;
}

} // namespace hotd::port::zp
