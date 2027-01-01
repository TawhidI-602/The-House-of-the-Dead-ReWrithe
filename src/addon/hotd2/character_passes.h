// HOTD2 add-on: what the pack does to a character after the builder, in this order (the prototype's charpack.py):
// waist skin, chest under the hips, red blood, the held gun as its own mesh, clip labels, the Gallery's clip order.
// Our own code.
#pragma once

#include "addon/hotd2/character_model.h"

#include <string>

namespace hotd::hotd2 {

// rig_passes.cpp: instead of the plain waist band, the chest's lowest strip stretched to the hips and weighted between
// the two joints (a model without a band is left as it is)
void skinWaist(CharacterModel& model);
// rig_passes.cpp: the chest (node 1) a child of the hips (node 9), every clip looking the same
bool chestUnderHips(CharacterModel& model, std::string& err, int chest = 1, int hips = 9);
// limb_roll.cpp: the limb whose upper part is node `root` (and the two nodes after it) rolled about its own bone
bool rollLimb(CharacterModel& model, int root, double degrees);
// look_passes.cpp: HOTD2's green wounds red, as HOTD1's blood is. `cards`: also the few character cards' pictures
// whose wound edges the general rule leaves green
void redBlood(CharacterModel& model, bool cards = true);
// rogan_coat.cpp: the corner of Rogan's jacket that showed through his coat, under it. false: no such corner
bool tuckRogansJacket(CharacterModel& model);
// look_passes.cpp: the pictures of the players' held gun as the mesh "gun" (hidden while the hand is drawn empty)
void splitGun(CharacterModel& model);
bool holdsGun(const std::string& body);   // the bodies whose hand model holds one
// clip_passes.cpp: still / death / lying / getup, told from the motion itself
void labelClips(CharacterModel& model);
// clip_passes.cpp: the body's own clips first, the one the Gallery opens on at the very top
void orderClips(CharacterModel& model);
// creator_pass.cpp: what the Character Creator's colors do to each material and picture (the last pass: it goes by
// the pictures' final colors). `body`: the rig file's name
void creatorTags(CharacterModel& model, const std::string& body);

} // namespace hotd::hotd2
