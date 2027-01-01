// Character Creator, a pack's characters (user 12-23: "are hotd2 characters able to be customized the same way? if so i would like
// them to follow the same rules too but for hotd2 only respectively"): which of the On mods' [character]s (game/modchars.h) the
// Creator offers, and a character made of their heads, tops and bottoms. A character is offered when its mod.ini says so:
//   creator = male | female | creature [, own bottom] [, keep belt] [, colors]
// (own bottom: its top only goes with its own bottom; keep belt: rig_mix.h; colors: whole, no parts for others). Parts go together
// when their rigs share a skeleton (rig::sameSkeleton): a fat body's only with fat ones'. HOTD1's bodies never mix with these.
#pragma once

#include "assets/rig_mix.h"
#include "game/charmaker.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace hotd::game::packparts {

// a part's stable name, "<mod>/<its rig file's name>", and that name's number (a preset and the wire hold the number)
uint32_t idOf(const std::string& name);
std::string nameOf(int def);      // game/modchars.h list index -> its name
int find(uint32_t id);            // -> list index, -1: no On mod has it
std::string textOf(uint32_t id);  // for the preset's file: the name, else "#1a2b3c4d"
uint32_t idFromText(const std::string& text);   // (0: neither)

bool any();                                     // an On mod gives the Creator characters
std::vector<int> bodies(int group);             // charmaker::Group -> list indexes, the largest family first
int groupOf(int def);                           // -1: not offered
bool wholeOnly(int def);                        // colors only
bool sameFamily(int a, int b);
bool pairWorks(int top, int bottom);
std::vector<int> heads(int body);               // the family's, for a slot
std::vector<int> tops(int body, int bottom);
std::vector<int> bottoms(int body, int top);

// a preset with pack parts: every part here and of one family (false: the seat's normal character is drawn)
bool usable(const charmaker::Preset& p);
void parts(const charmaker::Preset& p, int def[rig::kMixSlots]);   // -1: missing
// its rig, made once and kept (null: not usable, or a file could not be read). Any thread
std::shared_ptr<const rig::MixedRig> mixed(const charmaker::Preset& p);
// the colors of a part of it (DrawItem::charMode ...), and the color a Tint shows without one chosen (-1: it has none)
void colors(const charmaker::Preset& p, const rig::MixedRig::Draw& d, uint8_t& mode, uint32_t& skin, uint32_t& other, uint8_t& kind, float& refSkin, float& refOther, int& third, float& refThird);
inline void colors(const charmaker::Preset& p, const rig::MixedRig::Draw& d, uint8_t& mode, uint32_t& skin, uint32_t& other, uint8_t& kind, float& refSkin, float& refOther)
{
    int third;
    float refThird;
    colors(p, d, mode, skin, other, kind, refSkin, refOther, third, refThird);
}
int ownColor(const charmaker::Preset& p, int tint);
bool magician(const charmaker::Preset& p);   // HOTD2's or the recap's Magician: his own list of colors (MixedRig::Draw::part)
bool sameRig(const charmaker::Preset& a, const charmaker::Preset& b);   // (the same parts and sizes; the colors and the name may differ)
void forget();   // the mods changed

uint32_t hurtOf(const charmaker::Preset& p);   // Game::seat_hurt for Auto: the head's own cries, else its voice

// this game's seats' presets with pack parts (main, at the game's start): the view loads their rigs (game/rigswap.cpp)
void setPicked(const std::vector<charmaker::Preset>& p);
const std::vector<charmaker::Preset>& picked();
int uses(int def);   // how many of them take a mesh of this character

// testing (packparts_audit.cpp, --creator-gaps): the openings at the neck and the waist of every pair; how many are over the limit
int auditGaps(const std::string& modsRoot, const std::string& regions, const std::string& tsv, int group, const std::string& motionPrefixes);

} // namespace hotd::game::packparts
