// The Gallery's damage steps on a HOTD2 body (user 2026-12-28: "the damage does not work in the hotd2 gallery"): the
// steps of the HOTD1 body it stands on, told to the rig as the game's drawn parts tell it in play (rigswap.cpp)
#include "game/gallery.h"
#include "game/wound_stage.h"

#include <algorithm>

namespace hotd::game {

bool Gallery::rigWounds(const StageData& sd, const Skeleton& sk, const rig::GameRig& g, rig::GamePose& pose) const
{
    if (!rigModel_.anyVariant || !dmg_.any || noDamage_ || portraitOn_ || std::all_of(std::begin(dmgStep_), std::end(dmgStep_), [](int s) { return s == 0; }))
        return false;
    std::vector<uint32_t> model;
    std::vector<bool> gone;
    damageModels(sk, model, gone);
    for (size_t n = 0; n < sk.nodes.size() && n < g.roleOfNode.size(); ++n) {
        const int role = g.roleOfNode[n];
        const uint32_t own = sk.nodes[n].model;
        if (!own || role == rig::kNoRole) continue;
        if (gone[n]) pose.gone[size_t(role)] = true;
        else if (const int step = model[n] == own ? 0 : damageStepOf(entryNow().type, sk.nodes[n].joint); step > 0) {
            pose.wounded[size_t(role)] = true;
            pose.woundStep[size_t(role)] = uint8_t(step);
            pose.woundShort[size_t(role)] = modelTornShort(sd, model[n], own);
        }
    }
    return true;
}

} // namespace hotd::game
