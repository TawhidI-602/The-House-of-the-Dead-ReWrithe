// HOTD2 add-on: what the Character Creator's colors do to each picture of the pack's people (docs/charmaker.md "A pack's
// characters"): a class per texel. The prototype's classes.py. Our own code.
#pragma once

#include "addon/hotd2/formats.h"

#include <cstdint>
#include <string>
#include <vector>

namespace hotd::hotd2 {

// 0 the part's own color (cloth; on a head: hair), 1 skin, 2 kept (eyes, teeth, buckles), 3 painted blood, 4 the Top
// color on any part
struct CreatorClass {
    std::string tag;              // "cloth", "skin", "keep" or "texels"
    std::vector<uint8_t> texels;  // one class per texel; empty: the whole picture is `tag`
};

// a picture's name: the first 8 hex digits of its colors' and size's digest
std::string pictureKey(const Image& picture);
// `head`: the picture is worn on the head
CreatorClass creatorClass(const std::string& key, const Image& picture, bool head);
// the picture has painted blood (material "blood": "mark"): its red texels are the blood's, the rest `skin` or cloth
CreatorClass creatorBloodMark(const Image& picture, bool skin);

} // namespace hotd::hotd2
