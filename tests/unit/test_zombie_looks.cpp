// zombielook (game/zombie_looks.h): Mixed gives each creature (task serial) the same look every time, about half each
#include "check.h"

#include "game/zombie_looks.h"

using namespace hotd::game::zombielooks;

TEST(zombie_looks, mixed_is_half_and_fixed_per_creature)
{
    int own = 0;
    for (uint32_t s = 0; s < 4000; ++s) {
        const bool a = isHotd1(Look::Mixed, s);
        CHECK_EQ(a, isHotd1(Look::Mixed, s));
        own += a;
        CHECK(isHotd1(Look::Hotd1, s));
        CHECK(!isHotd1(Look::Hotd2, s));
    }
    CHECK(own > 1800 && own < 2200);
    CHECK(parseLook("HOTD1") == Look::Hotd1);
    CHECK(parseLook("Mixed") == Look::Mixed);
    CHECK(parseLook("") == Look::Hotd2);
    CHECK(!activeLook(Config{}));
}

// a creature replaced whole part by part (Ebitan B: Kageo J) has no belly skin of HOTD1's; one that keeps HOTD1's look has it
TEST(zombie_looks, a_creature_replaced_whole_has_no_belly_of_hotd1)
{
    Config c;
    CHECK(!hidesBelly(c, 4, 7));
    c.types = {3, 4}, c.wholeTypes = {4};
    int hidden = 0;
    for (uint32_t s = 0; s < 400; ++s) {
        c.look = Look::Hotd2;
        CHECK(hidesBelly(c, 4, s) && !hidesBelly(c, 3, s));
        c.look = Look::Hotd1;
        CHECK(!hidesBelly(c, 4, s));
        c.look = Look::Mixed;
        CHECK_EQ(hidesBelly(c, 4, s), !isHotd1(Look::Mixed, s));
        hidden += hidesBelly(c, 4, s);
    }
    CHECK(hidden > 150 && hidden < 250);
}
