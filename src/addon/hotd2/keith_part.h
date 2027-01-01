// HOTD2 add-on: HOTD2's Keith (zskamere) on HOTD1's Saruzou (the user, 2026-12-30) (body 1 and its variants), a part of the
// creatures-hotd2 member (frogs_member.cpp). Keith's skeleton is the monkey's node for node, so every part goes on its
// own part, as long as that bone, z mirrored; his tail goes with the hips. HOTD1's motions, hit areas and scores stay.
// Needs HOTD1's data. Our own code.
#pragma once

#include "addon/hotd2/character.h"
#include "addon/hotd2/creature_stills.h"
#include "addon/hotd2/hotd1_data.h"

#include <filesystem>
#include <string>

namespace hotd::hotd2 {

// the node (of both skeletons) a HOTD1 monkey model is drawn at, by its name; 0: left as it is
int monkeyNode(const std::string& name);
int monkeyWound(const std::string& name);   // how badly that model is wounded: 0 whole, 1, 2
// his waist, which no node of his skeleton has, on his hips in every step; false: a step without hips
bool addKeithWaist(CharacterBuilder& builder, std::vector<Pose>& steps);
// writes the models into `member`\models and their sections into `ini`
bool keithPart(CharacterBuilder& builder, Hotd1Data& h1, const std::filesystem::path& member, std::string& ini, std::string& err);

} // namespace hotd::hotd2
