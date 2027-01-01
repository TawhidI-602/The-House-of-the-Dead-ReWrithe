// The torn end a cut creature's head or hand leaves (user 2026-12-29: the last head wounds and the torn hands were "not good
// enough"): the game's stump is one zombie's wrist, meat and a torn edge round it; stretched over another's neck it was a flat
// cap or loose shreds. Here the same pictures are laid on the very corners of the neck or the forearm it closes, with the bone of
// the donor's own torn arm in it. Lubin's neck is Rubin's corner for corner: he takes Rubin's own bloody one (user 2026-12-29).
// Made from the player's own game files as a stage loads; draws only
#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace hotd {
struct Mesh;
struct Model;
struct Vertex;
struct StageData;
}

namespace hotd::game {

constexpr int kStumpStep = 7;                // cutWoundModel's step for it (past every wound)
constexpr int kLubin = 39;
uint32_t cutStumpModel(int type, int cls);   // the torn end a part of this class leaves (1 the head, 6 / 7 the hands); 0: none of ours
int cutStumpOn(int cls);                     // the class of the part it sits on, whose place it takes: the chest, a forearm
int cutStumpDonor(int type, int cls);        // in whose colors and texture area
bool cutNeckShows(int type, uint32_t chest);   // this chest still has its neck (Lubin's: torn off with the last of his chest)
// MrG's right arm: the game draws its upper part twice, and the forearm hangs on the one that is never shot: a class that is gone
// once the upper arm is torn
bool cutArmGone(int type, int cls, uint32_t model);
// Disiprin's neck is a long one: without her head it ends lower (user 2026-12-29: "the only one with a long neck"). The same chest,
// whole or wounded, with the shorter neck; 0: as it is
uint32_t cutLowNeck(int type, uint32_t chest);
void cutStumpsAddModels(StageData& stage);
// the same torn end over these corners (in order round it), out of them along `out`; `meat`, `edge`: a corner with each picture; `tall`: its height, 1 a neck's;
// `hangs`: flesh so far down over the skin below, in sizes of the end
Mesh cutStumpOver(const std::vector<std::array<float, 3>>& corners, const std::array<float, 3>& out, const Vertex& meat, const Vertex& edge, float tall, float hangs = 0);

} // namespace hotd::game
