// How long the dead stay (game/bodies_stay.h StayRule)
#include "check.h"

#include "game/bodies_stay.h"

using namespace hotd::game;

namespace {
StayRule at(int chapter, int area)
{
    StayRule r;
    r.frame(chapter, area, false, false);
    return r;
}
} // namespace

TEST(bodies_stay, until_you_leave)
{
    StayRule r = at(1, 3);
    StayHold h;
    for (int i = 0; i < 100000; ++i) r.frame(1, 3, false, false);
    CHECK_EQ(int(r.ask(h, 0, true)), int(StayRule::Stays));
    r.frame(1, 4, false, false);   // another texture area: its pictures are gone
    CHECK_EQ(int(r.ask(h, 0, true)), int(StayRule::Gone));
    StayHold later;
    CHECK_EQ(int(r.ask(later, 0, true)), int(StayRule::Stays));
    r.frame(2, 4, false, false);
    CHECK_EQ(int(r.ask(later, 0, true)), int(StayRule::Gone));
}

TEST(bodies_stay, a_cut_scene_or_a_round_done_fades_them)
{
    StayRule r = at(1, 3);
    StayHold h;
    r.ask(h, 0, true);
    r.frame(1, 3, true, false);
    CHECK_EQ(int(r.ask(h, 0, true)), int(StayRule::Fades));
    r.frame(1, 3, false, false);
    CHECK_EQ(int(r.ask(h, 0, true)), int(StayRule::Fades));   // (once let go, for good)
    StayHold in;                                               // died within a Survival break: stays through the next round
    r.frame(1, 3, false, true);
    r.ask(in, 0, true);
    r.frame(1, 3, false, true);
    r.frame(1, 3, false, false);
    CHECK_EQ(int(r.ask(in, 0, true)), int(StayRule::Stays));
    r.frame(1, 3, false, true);
    CHECK_EQ(int(r.ask(in, 0, true)), int(StayRule::Fades));
}

TEST(bodies_stay, its_time)
{
    StayRule r = at(1, 3);
    StayHold h;
    int n = 0;
    while (r.ask(h, 1800, true) == StayRule::Stays && n < 5000) ++n;
    CHECK_EQ(n, 1800);
    StayHold again;   // a rollback's re-run of a frame does not count
    for (int i = 0; i < 5000; ++i) CHECK_EQ(int(r.ask(again, 1800, false)), int(StayRule::Stays));
}

TEST(bodies_stay, settings)
{
    bodiesStayConfigure(true, {{"time", "30 s"}});
    CHECK(bodiesStaySettings().on && bodiesStaySettings().frames == 1800);
    bodiesStayConfigure(true, {{"time", "1 min"}});
    CHECK_EQ(bodiesStaySettings().frames, 3600);
    bodiesStayConfigure(true, {});
    CHECK_EQ(bodiesStaySettings().frames, 0);
    bodiesStayConfigure(false, {});
    CHECK(!bodiesStaySettings().on);
}
