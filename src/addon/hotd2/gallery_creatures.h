// HOTD2 add-on: the Gallery's HOTD2 creatures that the pack's replacements do not show (Devilon and Buyo do:
// bats_part.cpp, slugs_member.cpp), each drawn as HOTD2 draws it, as still models (creature_stills.h). Our own code.
#pragma once

#include "addon/hotd2/creature_stills.h"

namespace hotd::hotd2 {

// Bouere: every step's head model, from the closed mouth to the open one and back
void croak(std::vector<Pose>& steps);
// Murrer: the green one, every part the next model
void greenWorm(std::vector<Pose>& steps);
// Moowl: its wings up and down once over `count` poses, as class 0x42 draws it (its head nodding, tail and legs still)
std::vector<Pose> owlFlight(int count);

// writes every entry's GLBs into `dir` and appends their [item] sections to `ini`
bool writeGalleryCreatures(CharacterBuilder& builder, const std::filesystem::path& dir, std::string& ini, std::string& err);

} // namespace hotd::hotd2
