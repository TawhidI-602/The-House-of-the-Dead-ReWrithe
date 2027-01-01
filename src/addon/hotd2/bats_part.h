// HOTD2 add-on: HOTD2's bat on HOTD1's bats (kinds 66 to 68), a part of the creatures-hotd2 member (frogs_member.cpp).
// HOTD1 draws a bat as one model a wing frame: every one of them gets HOTD2's bat, body and wings, its own wing
// beat (22 ticks) over HOTD1's (19 frames). Needs HOTD1's data. Our own code.
#pragma once

#include "addon/hotd2/character.h"
#include "addon/hotd2/hotd1_data.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace hotd::hotd2 {

// HOTD1's bat models: the wing beat, the two shot ones (the hanging ones,
// 0xA72 on, are never drawn: nothing makes a bat hang)
std::vector<uint32_t> batModelIds();
// how far HOTD1's wing frame (0 .. 19) is in the beat, 0 to 1
double batBeat(int frame);
// the pack's [item] section: Devilon in the Gallery's HOTD2 side (it lists no still models by itself)
std::string batGalleryEntry();
// writes the models into `member`\models and their sections into `ini`
bool batParts(CharacterBuilder& builder, Hotd1Data& h1, const std::filesystem::path& member, std::string& ini, std::string& err);

} // namespace hotd::hotd2
