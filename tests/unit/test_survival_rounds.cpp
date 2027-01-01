// survival2 (2026-12-24): the special rounds' draw (SurvivalMode::nextKind): every kind comes, never the same twice in a
// row, the same seed the same rounds
#include "check.h"

#include "game/survival.h"

using hotd::game::SurvivalMode;

TEST(survival, special_rounds_never_the_same_twice)
{
    for (uint32_t seed = 1; seed <= 50; ++seed) {
        uint32_t a = seed, b = seed;
        int last = -1, lastB = -1;
        unsigned seen = 0;
        for (int i = 0; i < 200; ++i) {
            const int k = SurvivalMode::nextKind(a, last, SurvivalMode::kKinds);
            lastB = SurvivalMode::nextKind(b, lastB, SurvivalMode::kKinds);
            CHECK_EQ(k, lastB);
            CHECK(k >= 0 && k < SurvivalMode::kKinds);
            CHECK(k != last);
            seen |= 1u << k;
            last = k;
        }
        CHECK_EQ(seen, (1u << SurvivalMode::kKinds) - 1u);
    }
}

// user 2026-12-24: a special round has 10 to 15 enemies, whatever the round and the number of players
TEST(survival, special_rounds_have_10_to_15)
{
    using hotd::game::SurvivalMode;
    CHECK(SurvivalMode::specialCount(1, 1) == 10);
    CHECK(SurvivalMode::specialCount(1, 4) == 13);
    CHECK(SurvivalMode::specialCount(6, 1) == 15);
    for (int players = 1; players <= 4; ++players)
        for (int nth = 1; nth <= 40; ++nth) {
            const int n = SurvivalMode::specialCount(nth, players);
            CHECK(n >= 10 && n <= 15 && n <= SurvivalMode::specialCount(nth + 1, players));
        }
}
