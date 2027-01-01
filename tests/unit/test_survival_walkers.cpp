// The walkers (2026-12-24, survival_walkers.h): every one is drawn in a look of its own in every public arena, no type
// twice, the one-hit ones as a group
#include "check.h"

#include "game/survival.h"
#include "game/survival_looks.h"
#include "game/survival_walkers.h"

#include <set>

using namespace hotd::game;

TEST(survival, walkers_have_a_look_and_a_weight)
{
    std::set<int> seen;
    for (const int t : survivalWalkers()) {
        CHECK(seen.insert(t).second);
        CHECK(survivalWalkerWeight(t, -2, 8) > 0);
        CHECK(survivalWalkerWeight(t, 4, 2) > 0);
        CHECK_EQ(survivalGroup(t), (t >= 41 && t <= 43) || t == 46 ? 3 : 1);
        for (const char* arena : {"courtyard", "dining", "platform", "roof"}) {
            const int slot = survivalLookSlot(arena, t);
            CHECK(slot > 0);
            CHECK(survivalSlotLook(slot).area > 0);
            CHECK(survivalSlotLook(slot).rows != nullptr);
        }
    }
    CHECK_EQ(int(seen.size()), 28);
    for (const int t : {47, 71, 77}) {   // Harris: his own special round, never a normal one's; drawn in his own look
        CHECK(seen.count(t) == 0);
        CHECK(survivalSwinger(t));
        for (const char* arena : {"courtyard", "dining", "platform", "roof"})
            CHECK(survivalLookSlot(arena, t) > 0);
    }
    for (const char* arena : {"courtyard", "dining", "platform", "roof"})   // the falling Ebitans (type 4): their own look
        CHECK(survivalLookSlot(arena, 4) > 0);
    for (const SurvivalArena& a : survivalArenas())
        CHECK(a.types == survivalWalkers());
}
