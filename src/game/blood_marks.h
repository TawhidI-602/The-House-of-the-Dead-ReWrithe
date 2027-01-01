// Blood marks (user 2026-12-23: "the only blood he has is his scar on his eye ... for the rainbow mod could you make his
// boss eye scar also react to the rainbow"): parts of a creature that are its "blood" although the game does not draw
// them as blood. Rainbow Blood colors them (hue only: their shading is kept). Two kinds of marked surfaces:
//  - the game's own polygons: by model and polygon palette entry (the table in blood_marks.cpp);
//  - a mod model's: a glTF material with extras blood = "mark" (its blood-red texels; docs/modding/models.md).
// Draw only (DrawItem::markHue / markEntry; render/blood_mark_color.h).
#pragma once
#include <cstdint>

namespace hotd::game {

// the polygon palette entry that is the mark on the arcade's model, -1 none
int bloodMarkEntry(uint32_t model);
// DrawItem::markHue of anything drawn by a creature of this type (body +0xCC) in this body slot (0: none, the Gallery):
// -1 as painted (no mark on the type, Rainbow Blood off, or Creature Blood Off); 0..1 one color for its whole life
// (Own Color Each); 2..3 cycling with the body's offset, as the rest of the blood
float bloodMarkHue(int type, uint32_t body);

}   // namespace hotd::game
