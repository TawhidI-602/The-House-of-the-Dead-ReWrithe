// Which damage stage a creature part is drawn in, for drawing only (a rig with several damage meshes a part): the
// step of the model in the game's own replacement table and whether that model is the part torn short.
#pragma once

#include <cstdint>

namespace hotd {
struct StageData;
namespace port {
class Mem;
}
}

namespace hotd::game {

// the 1-based place of `model` in the creature type's part_replacement chains (0: not one of them). A head drawn as the
// placeholder of a destroyed one (model 1) counts as the last step there is (3)
int woundStep(const port::Mem& mem, int type, uint32_t model, bool head);
// A part drawn with another model than its own is a wound only when that model is a step of the replacement table: the
// other swaps (a hand in another pose: neil_tel, samson_ter2) draw no wound mesh on a body nobody shot
bool woundSwap(const port::Mem& mem, int type, uint32_t drawn, uint32_t own, bool head);
// the wound model is at most 0.815 of the part's own model along its longest side (HOTD1's torn-off limbs: 0.56..0.79)
bool modelTornShort(const StageData& sd, uint32_t wound, uint32_t own);

}   // namespace hotd::game
