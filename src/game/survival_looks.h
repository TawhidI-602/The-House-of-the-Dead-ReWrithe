// Survival Mode: the look of each walker type (draw only): the texture area and colour rows its parts are drawn in, so
// any mix of types is right (docs/survival.md "Walkers")
#pragma once
#include "game/gallery.h"

#include <string_view>

namespace hotd::game {

// the look as a slot (1..), for the renderer's colour table of that look; 0: the type has none (drawn as the scene is)
int survivalLookSlot(std::string_view arena, int type);
GalleryLook survivalSlotLook(int slot);

} // namespace hotd::game
