// HOTD2 add-on: a HOTD2 model's triangles as a part that can be fitted (part_fit.h): wound to agree with the normals,
// the empty ones left out. The triangles point into the model, which must outlive them.
#pragma once

#include "addon/hotd2/character.h"
#include "addon/hotd2/part_fit.h"

#include <memory>

namespace hotd::hotd2 {

std::vector<PartTri> partTriangles(const Model& model);

// model `index` of pol file `pol` on the cartridge; null: not there or unreadable
std::shared_ptr<Model> loadModel(const CharacterBuilder& builder, const std::string& pol, int index);

} // namespace hotd::hotd2
