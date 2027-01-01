#include "game/cut_flinch.h"

#include "game/runtime.h"
#include "game/survival.h"
#include "port/zombie_chars.h"
#include "port/hurt_set.h"

#include <cstdlib>
#include <cstring>

namespace hotd::game {

cutflinch::Seen& cutflinch::seen()
{
    static Seen s;
    return s;
}

uint8_t Runtime::cut_flinch(uint32_t obj, int partClass)
{
    using G = port::A::G;
    if (survivalPatches_.empty() || partClass <= 0 || partClass > 15) return 0;   // (their tables are set: Survival, Horde)
    // (testing: HOTD_SURVIVAL_MUTANT=noflinch, as before)
    static const bool none = std::getenv("HOTD_SURVIVAL_MUTANT") && std::strstr(std::getenv("HOTD_SURVIVAL_MUTANT"), "noflinch");
    const int type = mem.at<int16_t>(obj + 0xCC);
    bool cut = false;
    for (const SurvivalCut& c : survivalCuts()) cut = cut || c.type == type;
    if (!cut) return 0;
    const int life = mem.at<int16_t>(obj + 0x70), damage = mem.at<int16_t>(G::hit_damage);
    if (life > damage) ++cutflinch::seen().hits;
    if (none) return 0;
    // (bit 28 alone is no hit: a walk's first turn has it too, and Disiprin's lasts till she is there: she never flinched)
    bool reacting = false;
    if ((mem.u32(obj + 0x58) >> 28) & 1) {
        const uint32_t row = mem.u32(G::enemy_hit_motions + uint32_t(type) * 4), list = row ? mem.u32(row + uint32_t(int32_t(mem.at<int16_t>(obj + 0x64))) * 4) : 0;
        for (uint32_t c = 0; list != 0 && c < 9; ++c) reacting = reacting || mem.u32(list + c * 4) == uint32_t(int32_t(mem.at<int16_t>(obj + 0xD0)));
    }
    if (type != kLubinType && (reacting || !cutflinch::due(life, damage))) return 0;
    if (life > damage) ++cutflinch::seen().flinches;
    return mem.at<uint8_t>(G::part_class_hit + uint32_t(partClass));   // (an agile one reacts to every hit: only which way)
}

// Syndy's blows sound as Gilmore's, the swing (his 0xA0131A; hers was the plain zombies') and the hit (0xA0123A): user 2026-12-30,
// "you are using the wrong sfx for when she swtings a hammer", of the numbered creatures "7, Gilmore"
bool Runtime::cut_heavy(uint32_t obj)
{
    static const char* const mutant = survivalEnv("MUTANT");   // (testing: syndyvoice)
    static const bool off = mutant && std::strstr(mutant, "syndyvoice");
    return !off && mem.at<int16_t>(obj + 0xCC) == 10 && cutCreature(10);
}

// the cry he has as a character (port/zombie_chars.h), where it is not his voice set's: Syndy's two (user 2026-12-28: "give syndy
// 24 and 47"; 12-29: the cut creatures "with their own hurt sfx we picked")
uint32_t Runtime::cut_cry(uint32_t obj)
{
    if (survivalPatches_.empty()) return 0;
    const int type = mem.at<int16_t>(obj + 0xCC);
    uint32_t own = 0;
    for (const SurvivalCut& c : survivalCuts())
        if (c.type == type)
            port::zp::each([&](const port::zp::Entry& e) { if (e.type == type) own = e.hurtCue; });
    return own != 0 ? port::hurt::cry(own, cutCries_++) : 0;
}

} // namespace hotd::game
