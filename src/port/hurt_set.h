// The players' hurt cries as sets (Game::seat_hurt; the Character Creator's Hurt Sound: preview and play read this).
#pragma once

#include <cstdint>

namespace hotd::port::hurt {

// seat_hurt's set values (other values: a mod character's three cries, or one arcade cue for every cry)
constexpr uint32_t kRogan = 1, kG = 2, kMan = 3, kWoman = 4, kOwn = 5;
constexpr uint32_t kSyndy = 6;   // the large creatures' hit cry and the Magician's, in turn (user 2026-12-28)
constexpr uint32_t kCreatures = 7;   // HOTD1's playable creatures: their hit cry and the large ones', in turn (user 2026-12-28)
constexpr uint32_t kSilent = 0xA0F3FFu;   // no cry (a code of the mod characters' range that none has)
// The women's two, cut from longer sounds of the game (user 2026-12-28; game/audio.cpp kCutCries): codes of ours, no mod
// character's either
constexpr uint32_t kWomanCry = 0xA0F3FBu;
constexpr uint32_t kCurien = 0xA0133Du;   // Dr. Curien: a man's (he has none of his own; user 2026-12-28)
constexpr uint32_t kMagicianCry = 0xA0145Cu, kLargeCreature = 0xA01321u, kCreature = 0xA01313u;   // (hit: his, the enemies' two)

// cry i of set h
constexpr uint32_t cry(uint32_t h, uint32_t i)
{
    if (h == kSilent || h == kCurien) return h;
    // Rogan / G: the two the arcade plays for a lost life (hud_player_notice_show 0x945D0). Their third cue (0xA01457 /
    // 0xA0145A) is a scene line (knocked flying, the Hangedman fight): no hurt sound (user 2026-12-25)
    if (h == kRogan) return 0xA01455u + i % 2;
    if (h == kG) return 0xA01458u + i % 2;
    // Man / Woman: a civilian killed by a creature (researcher_scream_penalty's tables 0xC6850 / 0xC6868: the men's
    // four places 133D 1335 133D 132C). The women's there are words ("No!", "Oh no!"), no hurt sounds (user 12-28): their
    // vowels alone
    constexpr uint32_t man[] = {0xA0133Du, 0xA01335u, 0xA0132Cu};
    if (h == kMan) return man[i % 3];
    if (h == kWoman) return kWomanCry + i % 2;
    if (h == kCreatures) return i % 2 ? kLargeCreature : kCreature;
    if (h == kSyndy) return i % 2 ? 0xA0145Cu : 0xA01321u;
    if (h >= 0xA0F000u && h < 0xA0F400u) return h + i % 3;   // rigchars (game/modchars.h)
    return h;
}

// the fall (user 2026-12-28): the big scream when the Hangedman throws the player down (Chapter 2) or knocks him flying, by
// the set or cue he is hurt with. cue: the seat's own (0xA01457 Rogan's / 0xA0145A G's). 0: no scream of its own (a mod's files)
constexpr uint32_t kSophieFall = 0xA0132Bu;   // (the Hangedman carries her off)
constexpr uint32_t fall(uint32_t h, uint32_t cue)
{
    switch (h) {
    case kRogan: return 0xA01457u;
    case kG: return 0xA0145Au;
    case kOwn:
    case kMan: return cue;   // (the men have no long cry without words)
    case kWoman: return 0xA01329u;
    case kSyndy:
    case kLargeCreature: return 0xA01322u;   // (the enemies' death voices)
    case kCreatures:
    case kCreature: return 0xA0131Fu;
    case kMagicianCry: return 0xA0145Bu;
    default: return h == kSilent || h == kCurien ? h : 0u;
    }
}

// a Creator seat's own cries (kOwn): the game's, but for the scene line its first lost-life cry
constexpr uint32_t own(uint32_t cue) { return cue == 0xA01457u || cue == 0xA0145Au ? cue - 2 : cue; }

} // namespace hotd::port::hurt
