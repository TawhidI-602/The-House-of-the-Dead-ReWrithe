// HOTD2 add-on: the cartridge's bodies (skeletons): the body type table first, then every other node tree in the data
// block, each named after the pol file most of its parts come from (a second of the same name: name_2), and HOTD2's
// motion files that fit each by name. Port of convert.py's label_for / motion_files_for. Our own code.
#pragma once

#include "addon/hotd2/tables.h"

#include <cstdint>
#include <string>
#include <vector>

namespace hotd::hotd2 {

struct Body {
    std::string name;
    uint64_t root = 0;
    int type = -1;       // its first index in the body type table (the belts'), -1: none
    int slots = 0;       // rotations a motion of it has
    // a body put together from more than its tree (judgment.h); all empty for the others
    std::string family;                      // its one motion family ("": by name) ...
    int firstPlace = 0, lastPlace = 1 << 30; // ... and the places in it that are this body's
    uint64_t hung = 0;                       // a second tree hung on node hungOn (0: none), its belts' type, and
    int hungType = -1, hungOn = 0;           // the motion (a place in the family) that moves it, over and over
    int hungPlace = 0, hungSlots = 0;
    float lift = 0;                          // every clip's root this much higher
};
std::vector<Body> listBodies(const Tables& tables);

// HOTD2's motion families (the PC port's mot file names without .bin) for a body, best guess by name first
std::vector<std::string> motionFamiliesFor(const std::string& body);

// the blocks of a family on the cartridge: {place in the family, mot file, block}
struct MotionAt {
    int place = 0;
    std::string file;
    int block = 0;
};
std::vector<MotionAt> familyMotions(const std::string& family);

} // namespace hotd::hotd2
