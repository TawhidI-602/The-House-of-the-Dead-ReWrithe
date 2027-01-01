// HOTD2 add-on: HOTD2's Murrer on HOTD1's Murrers (kind 6), a part of the creatures-hotd2 member (frogs_member.cpp).
// Both are the same body: the same joints, the same rings part by part, z mirrored. So every HOTD1 part gets HOTD2's
// (the light brown one) and HOTD1's own motions move it; the head shot off gets HOTD2's torn ring in the creature's
// blood color. Needs no HOTD1 data. Our own code.
#pragma once

#include "addon/hotd2/character.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace hotd::hotd2 {

struct MurrerPart {
    uint32_t id;      // HOTD1's model
    uint32_t model;   // HOTD2's
    double shift;     // along HOTD1's z
    bool torn;        // its second picture draws as blood
};
const std::vector<MurrerPart>& murrerParts();
// writes the models into `member`\models and their sections into `ini`
bool murrerPart(CharacterBuilder& builder, const std::filesystem::path& member, std::string& ini, std::string& err);

} // namespace hotd::hotd2
