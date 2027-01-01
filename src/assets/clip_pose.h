// A rigged glTF's own animation clips, sampled (galanim, 2026-12-21): the one place a clip's channels are read at a
// time and turned into the joints' matrices. The scene player (game/scene_player.cpp), the rig swaps' own clips
// (assets/rig.cpp poseClip) and the Gallery's HOTD2 entries (game/gallery.cpp) all pose by it.
// Matrices here are the glTF file's: 4 x 4, column-major, in the file's own (right-handed) space.
#pragma once

#include "assets/model_import.h"

#include <array>
#include <vector>

namespace hotd::clip {

using M4 = std::array<float, 16>;   // column-major

// a channel's value at time t (seconds; held at the ends): linear (rotations by normalised lerp the short way), or
// step. out: 4 floats for a rotation (x, y, z, w), else 3
void sample(const ImportSkin::Channel& ch, float t, float* out);

// a clip's time: t (seconds) wrapped into [0, length) when loop (a negative t from 0), else as it is (sample holds
// the ends)
float wrapTime(float t, float length, bool loop);

// the joints posed by `clip` at time t (null: the rest pose): per joint its skinning matrix (its world now times the
// inverse of its rest world) and, when wanted, its world now. order: the joints parents first
void skinMatrices(const ImportSkin& sk, const ImportSkin::Clip* clip, float t, const std::vector<int>& order,
                  std::vector<M4>& skin, std::vector<M4>* world = nullptr);

// 4 x 4 helpers (column-major, affine)
M4 mul(const M4& a, const M4& b);
M4 inverse(const M4& m);

} // namespace hotd::clip
