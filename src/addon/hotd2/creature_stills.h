// HOTD2 add-on: a HOTD2 creature as still models for the Gallery: HOTD2's rigid models, each placed where the creature
// draws it in one pose, merged and written as one GLB a step (z mirrored into HOTD1's space), and the pack's [item]
// section naming them. One center for every step, so Motion's poses do not jump. Our own code.
#pragma once

#include "addon/hotd2/character.h"
#include "addon/hotd2/still_figure.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace hotd::hotd2 {

struct Piece {
    uint32_t model;   // the cartridge's model number
    Affine at;
};
using Pose = std::vector<Piece>;
struct Creature {
    std::string key;    // the GLBs' names: items\<key>_<step>.glb
    std::string name, text;
    std::vector<Pose> steps;
};

// `model`'s strips, moved by `at` (normals turned), after what `into` has
void addPiece(Model& into, const Model& model, const Affine& at);
// every piece of every step turned `degrees` about the upright axis (to show its face to the Gallery)
void turnAll(std::vector<Pose>& steps, double degrees);
// the middle of the box around every step's corners
V3 sharedCenter(const std::vector<std::vector<V3>>& steps);
// the [item] section: group = creature, file = the first step, step = the others
std::string creatureSection(const Creature& c);
// writes the GLBs into `dir` and appends the section to `ini`; all pieces' models are in one pol file
bool writeCreature(CharacterBuilder& builder, const Creature& c, const std::filesystem::path& dir, std::string& ini, std::string& err);

// the nodes of `body` in the frames of one of its motions, as `model` numbers them (each node's model; the root does
// not travel); `frames` of them spread evenly over the motion; false: no such body or motion
bool posedBody(CharacterBuilder& builder, const char* body, int motion, int frames, std::vector<Pose>& out, std::string& err);

} // namespace hotd::hotd2
