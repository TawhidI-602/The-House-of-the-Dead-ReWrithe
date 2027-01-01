// The Gallery's HOTD2 entries with animation clips of their own (galanim, 2026-12-21; docs/rigged_characters.md
// "In the Gallery"): which motions the Motion row lists, which one is shown, and its time. A rig whose file has
// clips plays them on its own skeleton (Animations: HOTD2 (own), the default), or HOTD1's motions retargeted onto it
// (Animations: HOTD1, as a rig without clips always is). No drawing here (game/gallery.cpp draws)
#pragma once

#include "assets/model_import.h"

#include <string>
#include <vector>

namespace hotd::game {

// the Animations row: the rig's own clips, or HOTD1's motions retargeted
enum GalleryAnimations : int { kGalAnimOwn = 0, kGalAnimHotd1 = 1, kGalAnimCount };
const char* galleryAnimationsName(int setting);   // "HOTD2 (own)", "HOTD1"

// the rig's own clips are shown: the setting is Own and the file has clips (skin null: no rig)
bool galleryOwnClips(const ImportSkin* skin, int setting);
// the Motion row's list: each clip's name (an unnamed one "Clip <n>", from 1), in the file's order
std::vector<std::string> galleryClipNames(const ImportSkin* skin);
// the next clip (dir +1 / -1, wrapping) of n; 0 when there are none
int galleryStepClip(int current, int dir, int n);
// the Motion row's text: "2 / 5:  walk"; "-" when there are none
std::string galleryClipLabel(const std::vector<std::string>& names, int current);
// the clip's time after dt seconds at speed (x the clip's own rate), looping over its length (a clip of length 0:
// held at 0)
float galleryClipAdvance(float time, float dt, float speed, float length);

} // namespace hotd::game
