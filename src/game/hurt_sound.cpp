#include "game/hurt_sound.h"

#include "game/packparts.h"
#include "port/hurt_set.h"

namespace hotd::game::hurtsound {

namespace cm = charmaker;
namespace hs = port::hurt;

// Auto with a usable pack head: the head's own
static bool byHead(const cm::Preset& p)
{
    return p.hurt == cm::kHurtAuto && packparts::usable(p) && packparts::find(p.pack[cm::kSlotHead]) >= 0;
}

static int hurtOfBody(const cm::Preset& p) { return p.hurt == cm::kHurtAuto ? cm::hurtAuto(p.body) : p.hurt; }

uint32_t seatHurt(const cm::Preset& p, uint32_t zombieA, uint32_t zombieB)
{
    if (byHead(p)) {
        const uint32_t h = packparts::hurtOf(p);
        return h ? h : hs::kOwn;
    }
    if (p.hurt == cm::kHurtAuto && p.special == cm::kMagician) return cm::hurtCode(p.hurt, p.bodyType(), 0, 0, 0);
    switch (hurtOfBody(p)) {
    case cm::kHurtRogan: return hs::kRogan;
    case cm::kHurtG: return hs::kG;
    case cm::kHurtZombieA: return zombieA;
    case cm::kHurtZombieB: return zombieB;
    case cm::kHurtWoman: return hs::kWoman;
    case cm::kHurtMan: return hs::kMan;
    default: return hs::kOwn;
    }
}

uint32_t preview(const cm::Preset& p, int n, uint32_t zombieA, uint32_t zombieB)
{
    uint32_t h = seatHurt(p, zombieA, zombieB);
    if (h == hs::kOwn)   // (by seat in play; the page shows player 1's, a G body G's)
        h = p.body == 13 || p.body == 15 ? hs::kG : hs::kRogan;
    return hs::cry(h, uint32_t(n));
}

} // namespace hotd::game::hurtsound
