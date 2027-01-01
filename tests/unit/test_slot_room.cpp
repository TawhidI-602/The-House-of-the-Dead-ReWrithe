// v150final: SlotRoom (render/slot_room.h): the rigs' posed copies share one stretch of the vertex buffer
#include "check.h"

#include "render/slot_room.h"

using hotd::SlotRoom;

TEST(perf, slot_room_keeps_a_place_and_never_overlaps_in_a_picture)
{
    SlotRoom r;
    r.reset(300, 90);
    CHECK_EQ(r.take(1, 30, 1), 300);
    CHECK_EQ(r.take(2, 30, 1), 330);
    CHECK_EQ(r.take(1, 30, 2), 300);   // (the same place while it is asked for)
    CHECK_EQ(r.take(3, 30, 2), 360);   // (the free end first: 2 keeps its place)
    CHECK_EQ(r.take(4, 30, 2), 330);   // (full: 2, not asked for in this picture, gives way)
    CHECK_EQ(r.take(5, 30, 2), -1);    // (all three are this picture's)
    CHECK_EQ(r.take(5, 30, 3), 300);
}

TEST(perf, slot_room_takes_the_gap_that_fits)
{
    SlotRoom r;
    r.reset(0, 100);
    CHECK_EQ(r.take(1, 20, 1), 0);
    CHECK_EQ(r.take(2, 50, 1), 20);
    CHECK_EQ(r.take(3, 30, 1), 70);
    CHECK_EQ(r.take(1, 20, 2), 0);
    CHECK_EQ(r.take(4, 80, 2), 20);   // (2 and 3 gave way, 1 is of this picture)
    CHECK_EQ(r.take(4, 80, 3), 20);
    CHECK_EQ(r.take(5, 101, 9), -1);
}
