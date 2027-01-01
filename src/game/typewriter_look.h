// The Typing of the Dead 0's typewriter: its surface, baked at load (user 2026-12-17: "black or dark grey like a normal
// typewriter ... slightly shine, reasonably so in this game via baked textures or shading"). The model has 3 flat
// materials and no UVs, so the look is made from its geometry: dark / darker patches (cavities + low-frequency noise, 4 hard
// tone steps like the arcade's color table) and a baked, view-independent satin highlight on the up-facing planes.
// typewriter.cpp applies them as arcade palette entries / PC vertex colors; nothing here touches the normal drawing.
#pragma once

#include "assets/assets.h"

#include <cstdint>
#include <vector>

namespace hotd::game {

// one triangle of the model, in model space
struct TwTri {
    float p[3][3];
    float n[3];     // unit face normal (zero if degenerate)
    float lum;      // the .mtl's value of the face: ~0.4 ivory keys, < 0.23 iron black, between: iron grey / straps
};

// per triangle a tone step 0 (the base color) .. 3 (the darkest), from the geometry's cavities (neighbouring faces standing in
// front of a face) and low-frequency noise; ranked, so every step is used (about 45 / 30 / 17 / 8 %)
std::vector<int> typewriterMottle(const std::vector<TwTri>& tris);

// per triangle a satin highlight band 0 (none) .. 2 (brightest) from a fixed key light above and in front (its outward normal
// against the light, stepped), for up-facing / rounded-edge faces
std::vector<int> typewriterSheen(const std::vector<TwTri>& tris);

// arcade: the polygon palette entry of the stage's texture set whose base color is closest to the grey level 0..31 (its
// channels within `spread` of each other: no tan / green; warm: red >= green >= blue and red 2 above blue, for ivory). The game's
// own colors; entries 24..199 only (0..23 are animated by the game, the high ones are the world's)
int typewriterGreyEntry(const hotd::StageData& stage, int set, int level, int spread, bool warm = false);

// arcade: the luma curve the game's dark worn-iron texture's polygons use (a hash-named texture of the stage; 0 if it is not there)
uint8_t typewriterIronLuma(const hotd::StageData& stage);

} // namespace hotd::game
