// A pack's name entry laid out as HOTD2's (around, B9; [model] name_entry = hotd2 on the letter A's model, id adb;
// docs/modding/models.md). HOTD2 writes its names on an open notebook (Hod2.exe 0x4813C0 the desk and the two pages,
// 0x4819C0 the letters): two pages of four columns, four rows. With such a pack HOTD1's name entry puts its keys, the three
// letters of a name, their lines and the countdown where HOTD2 does, at HOTD2's letter size. Not with PC models (their name
// entry is the PC's 2D pictures) nor online (the keys' places are game state: every side must have the same).
#pragma once

#include <cstdint>

namespace hotd {
struct StageData;
}

namespace hotd::game {

struct NamePlace {
    float x = 0, y = 0;   // HOTD1's name entry units: pixels of its 496 x 384 screen from the middle, y up
};

// HOTD2's camera: 240 / tan 0.35866 = 640.2 pixels on 640 x 480; what lies 5 units away (its letters) on 496 x 384
constexpr float kPageUnitX = 640.208f / 5.0f * 496.0f / 640.0f;   // pixels a HOTD2 unit
constexpr float kPageUnitY = 640.208f / 5.0f * 384.0f / 480.0f;

// HOTD1's key i (table 0xC54A0: A .. Z . - ? ! back forward END). HOTD2 has no forward key: it stands under -
NamePlace namePageKey(int i);
// player p's letter s (0 .. 2): player 1 on the left page, player 2 on the right
NamePlace namePageSlot(int p, int s);
// where the line under that letter's task goes (HOTD1's line model hangs 20 pixels under its task)
NamePlace namePageLine(int p, int s);
NamePlace namePageTimer();

// HOTD2's desk and notebook behind the keys: a flat picture the pack gives as model id = f2b10300, in the game's pixels
// (x -248 .. 248, y -192 .. 192, y up). The arcade's own photo is a 2D layer under the 3D picture, which a HUD mod cannot
// replace; this covers it.
constexpr uint32_t kNamePageModel = 0xF2B10300;
constexpr float kNamePageDepth = 0.002f;   // behind the keys (0.001)
// HOTD2 marks each player with a photo (James / Gary) and the place with its handwritten "1st" .. "10th" (0x481CC5 /
// 0x481E15): the pack gives them as f2b10301 / f2b10302 and f2b10310 + place, flat pictures in the same pixels
constexpr uint32_t kNamePhotoModel = 0xF2B10301, kNamePlaceModel = 0xF2B10310;
constexpr int kNamePlaces = 10;
NamePlace namePagePhoto(int p);
NamePlace namePageRank(int p);
// adds the ids to a stage's models (nothing without a pack's); before the stage's upload
void hotd2nameentryAddModels(StageData& stage);
bool packNameModel(uint32_t id);   // the active packs lay the name entry out and give this model

// the active packs lay the name entry out so (looked up again when the packs change)
bool packNameEntry();

} // namespace hotd::game
