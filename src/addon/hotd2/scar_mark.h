// HOTD2 add-on: the Magician's eye scar as blood (Rainbow Blood colors it): an overlay of the scar's texels alone, a
// step out from his head (the face picture has other red, the mouth). Port of the prototype's packmark.py.
#pragma once

#include "addon/hotd2/character_model.h"
#include "addon/hotd2/part_glb.h"

namespace hotd::hotd2 {

// for PartExtra::overlay on the head's atlas
bool magicianScar(const Image& atlas, const std::vector<float>& pos, const std::vector<float>& nrm,
                  const std::vector<float>& uv, PartOverlay& out);
// the recap Magician's HOTD2 rig draws the same scar as a picture of its own (his texture 8): its material is marked
void markRecapScar(CharacterModel& model);

} // namespace hotd::hotd2
