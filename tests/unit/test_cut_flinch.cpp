// cutflinch (game/cut_flinch.h): which hits make a cut creature flinch. Every chest hit (50) does; leg hits (20) not each one;
// never the hit that kills (its death motion plays); from kTough life up the pause is longer
#include "check.h"

#include "game/cut_flinch.h"

using namespace hotd;
namespace cf = hotd::game::cutflinch;

TEST(cutflinch, due)
{
    const auto count = [](int life, int damage) {
        int n = 0;
        for (; life > 0; life -= damage) n += cf::due(life, damage);
        return n;
    };
    CHECK(count(160, 50) == 3);    // 110, 60, 10, dead
    CHECK(count(200, 20) == 3);    // ten leg hits
    CHECK(!cf::due(50, 50));
    CHECK(!cf::due(30, 100));
    CHECK(!cf::due(160, 0));
    CHECK(count(1000, 50) == 3 + 7 + 3);   // half of the hits over 400 life, each below
}
