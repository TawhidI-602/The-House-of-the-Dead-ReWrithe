// A body's own blood color (mod.ini `blood = red`, on a [mod] member or a [character] card; docs/modding/mod-ini.md):
// what its painted wounds, sprays and pool take while the blood color is at its default. A color the player picked
// (the pack's Optional or Custom, the game's Blood Color, Rainbow Blood) wins. Which bodies: said by the mods, never
// by a list here.
#pragma once

#include "assets/mods.h"

#include <functional>
#include <string>
#include <vector>

namespace hotd {
class CreatureAnimations;
}

namespace hotd::game {

namespace charmaker {
struct Preset;
}

namespace bodyblood {

// the On mods' bodies (when the mods are applied); rigTypesOf: game/rigswap.h. bloodPack: the pack whose Creature Blood is
// picked ("": none): its members' rigs, models and cards are that pack's creatures
void setMods(const std::vector<ModPack>& on, const std::function<std::vector<int>(const std::string&)>& rigTypesOf,
             const std::string& bloodPack = {});
// whether the player chose a Blood Color in Options (main, with the view's blood setting)
void setOptionPicked(bool picked);
// red is the wounds as HOTD1 painted them (kPainted, a dark red; kPaintedRed: that red as a color, where one is needed)
constexpr int kPainted = -2, kPaintedRed = 0x6E1010;
// HOTD1's own Blood Color as 0xRRGGBB (-1: red): what a HOTD1 creature keeps with a pack on (user 2026-12-25)
void setHotd1Color(int rgb);
// the default applies now (no color picked, no Rainbow Blood)
bool applies();
// 0xRRGGBB, or -1: as every other body. All three -1 while applies() is false
int ofCard(const std::string& name);             // a [character] by its card name
int ofType(int type, const CreatureAnimations& anim);    // a HOTD1 creature type a member replaces
int ofPreset(const charmaker::Preset& p);        // a custom character on its own Default: by its top; a HOTD1 creature with a pack on: HOTD1's color

// Play (user 2026-12-25: "seperating the blood color for hotd1 (base) and anything that is not hotd1"): whether that pack
// draws this creature type (a rig replaces it, or a model of its skeleton) / this model
bool packType(int type, const CreatureAnimations& anim);
bool packModel(uint32_t model);
bool packCard(const std::string& name);          // a [character] card of that pack
// the color of one of the pack's creatures: the body's own `blood =` at the pack's Default, else the pack's pick;
// kRainbow: the pick is Rainbow. -1: no pick (as every other body)
constexpr int kRainbow = -3;
int ofPack(int type, const CreatureAnimations& anim);
// what a creature type is drawn with beyond the frame's color: -1 the frame's (Options > Blood Color: HOTD1's creatures,
// and a HOTD1-look one of a replaced type), 0xRRGGBB or kRainbow a pack's creature
int drawn(int type, bool hotd1Look, const CreatureAnimations& anim);

}   // namespace bodyblood
}   // namespace hotd::game
