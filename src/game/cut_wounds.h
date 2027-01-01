// The wounds of the cut creatures the game never gave any (user 2026-12-29: "i want these cut creatures to be like they were
// never cut at all"): Disiprin takes Neil's, Syndy Simon's (and Samson's arms), Baba Kageo's and MrG Rubin's, step by step as they do. The game
// puts another model in a wounded part's place, with less skin and torn flesh; so here: their own part cut away where the
// donor's is (cutSkinModel, in its place), and the donor's flesh in their size (cutWoundModel, drawn with it in the donor's
// texture area and colors). Made from the player's own game files as a stage loads; draws only, but for the steps
// themselves (game/cut_gore.h). Debu, Neozom and Lubin have damage models of their own in the game
#pragma once

#include <cstdint>
#include <vector>

namespace hotd {
struct Model;
struct StageData;
}

namespace hotd::game {

constexpr uint32_t kCutWound = 0xF2B30000;   // + type x 0x100 + class x 8 + step (1 ..): a wound's flesh
constexpr uint32_t kCutSkin = 0xF2B40000;    // .. and what it leaves of the part
int cutWoundDonor(int type, int cls = 8, int step = 1);   // whose wound this type's part takes at this step (0: none)
std::vector<int> cutWoundDonors(int type);   // all whose wounds he takes
int cutWoundSteps(int type, int cls);        // how many wounds a part of this class takes before its stump (cut_gore.h)
inline uint32_t cutWoundModel(int type, int cls, int step) { return kCutWound + uint32_t(type) * 0x100 + uint32_t(cls) * 8 + uint32_t(step); }
inline uint32_t cutSkinModel(int type, int cls, int step) { return kCutSkin + uint32_t(type) * 0x100 + uint32_t(cls) * 8 + uint32_t(step); }
constexpr uint32_t kMrgHips = 0xAB8, kPlainHips = kCutSkin + 0x500 + 9 * 8 + 1;   // MrG's, and without the emblem: under a torn chest
constexpr uint16_t kEmblem = 704;            // (its picture's place)
Model plainHips(const Model& hips);
constexpr uint32_t kBabaHips = 0xCD5, kOpenHips = kPlainHips + 1;   // Baba's, and without their closed top
Model openHips(const Model& hips);
// The game has two tones for torn flesh, its own palette entries: raw flesh (11: Sam's, Simon's, most chests) and blood (1023: the
// small ones', the arms'). A head and its neck come from another than the chest here: they take the chest's tone (user 2026-12-29:
// Disiprin's "head and torso are different color so it looks kinda weird")
constexpr uint16_t kFleshEntry = 11, kBloodTone = 1023;
uint16_t cutWoundTone(int type);
void cutWoundTint(Model& wound, uint16_t tone);   // (all of it but the bones)
void cutWoundsAddModels(StageData& stage);   // arcade stages with the donors' areas

} // namespace hotd::game
