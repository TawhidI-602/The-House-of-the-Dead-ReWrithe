// HOTD2's Magician over HOTD1's (h2play; user 2026-12-22: "the magician has white afterimages ... also he has a red aura
// coming from him"). Only with a pack whose model 1c20 (his afterimage) says afterimage = hotd2; draws only: nothing here
// writes the address space (scores, timing, online play: the game's own).
//
// Read from Hod2.exe (static reading; the NAOMI footage shows the same, BrotherBatch 26:00 - 27:14):
// - his last move (state 0x47D6A0) sets his phase (+0x131A) to 3 and flies him up into the sky in 30 frames, an afterimage
//   every [move record + 0x19] frames: by 0x47D580 those are drawn (c, c, c): WHITE (blue in phase 0, red in phase 1). The
//   same step sets +0x136C bit 5 and starts his aura (0x47DA20 -> task 0x47DA80): the flat picture models 0xB4..0xC7 (20
//   frames, one a frame), 15 up from his place, facing as he does, light (c, c / 4, 0): RED, grown in over 20 frames, half
//   see-through, added; until the bit is cleared.
// - HOTD1's last move is the same one: state 6 (magician_barrage 0x72DE0), reached by the flight of state 3
//   (magician_next_pattern 0x71F40) when the next step of his pattern (0xC69C0) is 6.
// - his afterimages come one a frame or so: HOTD1 leaves one every few frames, so the ones between two are put in here.
#pragma once

#include <cstdint>
#include <vector>

namespace hotd {
struct StageData;
}

namespace hotd::game {

class Runtime;

constexpr uint32_t kMagicianAuraModel = 0xF2B100D1;   // a model pack gives it (id = hotd2-magician-aura); empty without one
void hotd2MagicianAddModels(StageData& stage);

// his last move (white afterimages, the aura): HOTD1's state (+0x5C) and the state of his pattern's next step
constexpr bool hotd2MagicianLast(int state, int nextState) { return state == 6 || (state == 3 && nextState == 6); }
// the ages of the afterimages put between one of age `newer` and the one before it of age `older` (none past `most` apart:
// another flight's)
std::vector<int> hotd2ImagesBetween(int newer, int older, int most = 16);

// The book that opens before HOTD2's boss, in HOTD1's card of the Magician (magician_descend's 180 frames, its picture 0x1C9
// left out): HOTD2's own (the port's boss_page.cpp): eight leaves, six of which turn, then the seventh, his page, comes nearer
// while the others shrink and his name fades in. Before the camera, on the card's side
constexpr uint32_t kBossCoverModel = 0xF2B100E0, kBossPageModel = 0xF2B100E1, kBossLeafModel = 0xF2B10100;
constexpr int kBossLeafPoses = 16, kBossLeaves = 8, kBossPage = 6, kBossTurned = 80;
struct BossLeaf {
    int angle = 0;       // 0 .. -0x8000 (turned over)
    float scale = 1;     // of its size in the open book
    float coming = 0;    // the page: 0 in the book .. 1 where it ends
    bool over = false;   // on the other pile
};
BossLeaf hotd2BossLeaf(int leaf, int frame);   // frame: since the book opened
int hotd2BossLeafPose(int angle);              // its shape, 0 .. kBossLeafPoses
float hotd2BossText(int frame);                // how solid his name is
int hotd2BossBookFrame(const Runtime& rt);     // the frame of the book on the screen; -1: none (or no pack's book)

// HOTD1's glowing veins on the arms and legs that can be hurt: four loops of 25 models
constexpr bool hotd1MagicianVein(uint32_t model)
{
    for (const uint32_t first : {0x1C07u, 0x1C2Au, 0x1C47u, 0x1C75u})
        if (model >= first && model < first + 25) return true;
    return false;
}

void hotd2MagicianFrame(Runtime& rt);   // once a frame after the draw list is complete (Runtime::frame)

} // namespace hotd::game
