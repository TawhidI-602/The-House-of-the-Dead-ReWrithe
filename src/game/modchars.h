// rigchars (2026-12-20; docs/rigged_characters.md "Playable characters"): rig mods' own playable characters. A mod.ini
// [character] (assets/mods.h ModPack::CharDef) becomes a read-only entry of the Character Maker's list
// (game/charmaker.h Entry::rigChar), so Character Select offers it in every mode and the picks, the rules and the online
// wire work as for the Character Maker's characters. The game logic runs the seat's base character (its rules, its
// body); only the drawing (the rig over that body: game/rigswap.h) and the hurt cries (the mod's files) change. Online
// nothing of it is sent: the other PCs see and hear the base character.
#pragma once

#include "assets/mods.h"

#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace hotd::game::modchars {

// the On mods' characters, in the Mods page's order (each with its mod's id)
struct Def {
    std::string mod;
    ModPack::CharDef c;
};
const std::vector<Def>& list();
// main, after charmaker::loadLibrary: the On mods' [character]s into the list and the Character Maker's list (up to its
// limit), their cries into the mod sounds (codes below)
void load(const std::vector<ModPack>& active);

// the hurt cries: character i's three arcade-style codes (the player's two hurt cries, then the big one: knocked down /
// flying). Audio::cue plays the mod's file for them (assets/mod_audio.h registerModCode); Game::seat_hurt takes the
// first, voice_cue adds the cry's place (0..2)
constexpr uint32_t kCodeFirst = 0xA0F000u;   // (0xA0F000 .. 0xA0F3FF: no arcade code there)
constexpr int kMaxChars = 256;
constexpr int kMixSeat = 1000;   // Runtime::rigSeat: kMixSeat + the seat: a Character Creator character of a pack's parts (Runtime::mixSeat)
inline bool isCode(uint32_t code) { return code >= kCodeFirst && code < kCodeFirst + 4u * kMaxChars; }
inline uint32_t hurtCode(int i) { return i >= 0 && i < kMaxChars ? kCodeFirst + 4u * uint32_t(i) : 0u; }
// rigfix: the characters this game's seats picked (main, at the game's start): only their rigs' meshes go into the stages
void setPicked(const std::set<int>& picked);
bool picked(int i);
// h2play (user 2026-12-22: "for the boss mode, the character should default to the p1 from hotd2"): the Character Select
// number an On pack gives seat 0-3 in Boss Mode when the player picked none (pack.ini boss_players =), 0: the game's own
int bossPlayer(int seat);
// a rig that is HOTD2's (or its recap's, or the Emperor's) Magician, by its file
bool isMagician(const std::string& rigFile);
// whether character i has any cry of its own (else the seat's default plays)
bool hasCries(int i);
// packroster: its voice = line when it has no cries of its own: 0 the seat's, 1 Rogan's set, 2 G's, or another of Game::seat_hurt's values
int voiceOf(int i);
// its fall_sound's code (Game::seat_fall), 0: none; and the same from a hurt code of its (a Creator head's: packparts::hurtOf)
uint32_t fallCode(int i);
inline uint32_t fallOfHurt(uint32_t code) { return isCode(code) ? fallCode(int((code - kCodeFirst) / 4u)) : 0u; }
// the three files a character's cries are (hurt files in turn, the death sound for the big one; "" none)
void cryFiles(const ModPack::CharDef& c, std::string out[3]);

// online (roster3): a rig character goes to the other PCs as its number only (packparts::idOf of "<mod>/<rig file's
// name>"; never a path or file data). netId: list entry i's (0: none); byNetId: the entry here with it, -1 none
uint32_t netId(int i);
int byNetId(uint32_t id);
// and the closest HOTD1 character, drawn on a PC that has not got it: by its rig file's name, else by its group
// (port/game.h character numbers; never 0)
int standInFor(const std::string& rigStem, const std::string& group);
int standIn(int i);

} // namespace hotd::game::modchars
