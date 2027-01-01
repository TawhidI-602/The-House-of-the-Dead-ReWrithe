// The cut creatures react to a shot (user 2026-12-29: "all of them but debu don't react to when getting shot at"). The game
// plays a hit motion only when a part takes its next wound model; most of the cut ones have none. A hit of theirs that made
// no wound takes the hit class of the part's own (part_class_hit), so the head, the chest, an arm or a leg flinches
#pragma once

#include <cstdint>

namespace hotd::game::cutflinch {

// a walker's flinches: with the first hit of each kStep of life lost, so weak hits do not hold it in place for good
constexpr int kStep = 50, kTough = 400, kToughStep = 100;   // (over kTough life, the late rounds': each kToughStep)
inline bool due(int life, int damage)
{
    const int step = life > kTough ? kToughStep : kStep;
    return damage > 0 && life - damage > 0 && (life - 1) / step != (life - damage - 1) / step;
}

// the check's (survival_check.cpp), since the start: the hits that left a cut creature alive, those it answered with a flinch
struct Seen { int hits = 0, flinches = 0; };
Seen& seen();

} // namespace hotd::game::cutflinch
