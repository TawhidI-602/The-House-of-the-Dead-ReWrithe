// civvoices (docs/modding/sounds.md "Civilian voices"): a mod's own voices for HOTD1's civilians, by who speaks and what
// for. Sound and captions only: the game's cue, memory and random draws are the same with and without them.
#pragma once

#include "port/civ_voice.h"

#include <cstdint>
#include <string>

namespace hotd::civ {

constexpr uint32_t kCodeBase = 0xA0E000;   // the mods' codes: 0xA0E0<voice><role> (no code of the game's)

// the voice of a civilian of creature type `type`: 0 young men (17, 20-22, 49), 1 an old man (19), 2 / 3 women (23, 25-27), -1 not a researcher
int voiceOf(int type);
bool isCode(uint32_t code);
// the code whose file an On mod has for this civilian's line (kGift without its own file: kThanks); 0: the game's sound
uint32_t codeFor(int type, int role);
// the caption beside that file (<the sound's name>.txt, one line); empty: none
std::string captionFor(uint32_t code);
// hotd --mods-test: speakers, roles, files and captions (adds its checks; returns the failures)
int test(int& checks);

} // namespace hotd::civ
