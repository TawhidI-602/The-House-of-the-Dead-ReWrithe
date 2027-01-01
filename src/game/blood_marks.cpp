#include "game/blood_marks.h"

#include "game/cosmods.h"

namespace hotd::game {
namespace {
struct Mark { int type; uint32_t first, last; int entry; };
constexpr Mark kMarks[] = {
    // the boss Magician (type 76): the red scar over his left eye, 12 polygons in entry 924 on his head (boss4_kao 0x1C21)
    // and its expression frames (boss4kao1_ct01a .. boss4kao2_ct03a); the damaged heads (boss4_kao_dd, _dd2) have none.
    // The PC game's head has no red there (the scar is painted black on its page)
    {76, 0x1C21, 0x1C21, 924},
    {76, 0x1C8E, 0x1C9F, 924},
};
}   // namespace

int bloodMarkEntry(uint32_t model)
{
    for (const Mark& m : kMarks)
        if (model >= m.first && model <= m.last) return m.entry;
    return -1;
}

float bloodMarkHue(int type, uint32_t body)
{
    const RainbowBloodSettings& s = rainbowBloodSettings();
    if (!s.blood() || s.creature == 2) return -1.0f;
    bool marked = false;
    for (const Mark& m : kMarks) marked = marked || m.type == type;
    if (!marked) return -1.0f;
    if (s.creature == 0) {   // (Own Color Each)
        const uint32_t h = (body != 0 ? body : uint32_t(type + 1)) * 2654435761u;
        return 0.08f + 0.84f * float(h >> 16 & 0xFFFF) / 65536.0f;
    }
    return 2.0f + float((body * 2654435761u) >> 16 & 0xFFFF) / 65536.0f;   // (creatureBloodHue's offset)
}

}   // namespace hotd::game
