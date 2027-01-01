// HOTD2 add-on: the background zombies (HOTD1 types 41-43, "petit"). HOTD2 part space -> HOTD1 petit part space, joint
// on joint (both origins, no shift, no scale), by the part's role: found by laying each HOTD2 part onto HOTD1's own petit
// part with every mirrored quarter turn (chest, head, forearm + hand and shin + foot are decided by their shape; upper
// arms and thighs are round and take their limb's turn). They must not be placed as on a HOTD1 humanoid body: its part
// spaces differ (the pack's prototype did that once and they looked broken). Port of petitpack.py's TURN. Our own code.
#pragma once

#include "addon/hotd2/part_fit.h"

namespace hotd::hotd2 {

// false: the role has no part of its own (hands and feet are joined to the forearm and the shin)
inline bool petitTurn(Role role, M3& out)
{
    static constexpr double kChestTurn[3][3] = {{0, 1, 0}, {0, 0, -1}, {1, 0, 0}};
    static constexpr double kHipsTurn[3][3] = {{0, -1, 0}, {0, 0, -1}, {-1, 0, 0}};
    static constexpr double kHeadTurn[3][3] = {{0, 0, 1}, {1, 0, 0}, {0, -1, 0}};
    static constexpr double kLimbTurn[3][3] = {{0, -1, 0}, {0, 0, 1}, {1, 0, 0}};
    const double(*m)[3] = nullptr;
    switch (role) {
    case kChest: m = kChestTurn; break;
    case kHips: m = kHipsTurn; break;
    case kHead: m = kHeadTurn; break;
    case kUpperArmL:
    case kUpperArmR:
    case kForearmL:
    case kForearmR:
    case kThighL:
    case kThighR:
    case kShinL:
    case kShinR: m = kLimbTurn; break;
    default: return false;
    }
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) out.m[i][j] = m[i][j];
    return true;
}

} // namespace hotd::hotd2
