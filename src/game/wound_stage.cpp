#include "game/wound_stage.h"

#include "assets/assets.h"
#include "game/runtime.h"

#include <algorithm>

namespace hotd::game {

int woundStep(const port::Mem& mem, int type, uint32_t model, bool head)
{
    if (head && model == 1) return 3;
    constexpr uint32_t kClasses = 16, kSteps = 8;   // part_replacement [type][class][step] (arcade)
    if (type < 0 || model == 0 || !mem.mapped(A::G::part_replacement)) return 0;
    auto& m = const_cast<port::Mem&>(mem);
    for (uint32_t c = 0; c < kClasses; ++c)
        for (uint32_t s = 0; s < kSteps; ++s) {
            const uint32_t at = A::G::part_replacement + uint32_t(type) * 512 + c * 32 + s * 4;
            if (!mem.mapped(at)) return 0;
            const uint32_t id = m.u32(at);
            if (id == 0) break;
            if (id == model) return int(s) + 1;
        }
    return 0;
}

bool woundSwap(const port::Mem& mem, int type, uint32_t drawn, uint32_t own, bool head)
{
    return drawn != own && woundStep(mem, type, drawn, head) > 0;
}

bool modelTornShort(const StageData& sd, uint32_t wound, uint32_t own)
{
    const auto w = sd.models.find(wound), o = sd.models.find(own);
    if (w == sd.models.end() || o == sd.models.end()) return false;
    const auto longest = [](const Model& m) {
        float l = 0;
        for (int k = 0; k < 3; ++k) l = std::max(l, m.boundsMax[k] - m.boundsMin[k]);
        return l;
    };
    const float lw = longest(w->second), lo = longest(o->second);
    return lw > 0 && lo > 0 && lw < 0.815f * lo;   // (a 1-triangle placeholder of a destroyed head has no size: not short)
}

}   // namespace hotd::game
