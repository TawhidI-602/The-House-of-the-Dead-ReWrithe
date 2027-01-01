// HOTD2 add-on: HOTD2's civilians at HOTD1's civilians' height (the prototype's civfit.py). Our own code.
#pragma once

#include "addon/hotd2/character_model.h"

#include <string>

namespace hotd::hotd2 {

// HOTD1's civilians carry their head 3.8 over the chest's joint; HOTD2's rigs keep their own and stand that much taller.
// The chest, the arms and the head (and its joint) move down to it; the head is made smaller (0.8 at least) so that its
// top is `top` over the chest's joint. The legs stay. False: the model has no chest, head or upper arms (err).
bool fitCivilian(CharacterModel& model, double top, std::string& err);

} // namespace hotd::hotd2
