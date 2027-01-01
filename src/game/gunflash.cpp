#include "game/gunflash.h"
#include "assets/mods.h"
#include "game/runtime.h"

#include <algorithm>

namespace hotd::game {

bool packGunFlash()
{
    static uint64_t gen = ~0ull;
    static bool on = false;
    const TexturePacks& tp = texturePacks();
    if (tp.generation() != gen) {
        gen = tp.generation();
        on = false;
        bool seen = false;
        for (const ModPack& p : tp.active())   // (the highest mod's flash is the one drawn)
            for (const ModPack::ModelRepl& m : p.modelRepls)
                if (m.id == 0x2D && !seen) seen = true, on = m.gunFlashHotd2;
    }
    return on;
}

void gunFlashFrame(Runtime& rt)
{
    if (!packGunFlash()) return;
    std::erase_if(rt.drawList, [&](const DrawModel& d) {
        return (d.model == 0x660 || d.model == 0x661) && d.task != 0 && d.task < 0xF0000000u && rt.shotBalls.ofAHit(d.task, rt.mem.u32(d.task + 8));
    });
}

} // namespace hotd::game
