// survival2 (2026-12-24): game/survival_room.h: a Survival arena has no walls (a stale room box threw the monkeys shot in
// the air far out of the arena)
#include "check.h"

#include "game/survival_room.h"
#include "port/globals.h"

using namespace hotd;

TEST(survival, the_arena_has_no_walls)
{
    using G = port::a::G;
    port::Mem mem;
    for (const uint32_t a : {G::room_x0, G::room_x1, G::room_z0, G::room_z1}) {
        if (!mem.mapped(a))
            mem.map(a, 4);
        mem.set32(a, 0);
    }
    game::survivalOpenRoom(mem);
    CHECK(mem.f32(G::room_x0) < -100000.0f);
    CHECK(mem.f32(G::room_x1) > 100000.0f);
    CHECK(mem.f32(G::room_z0) < -100000.0f);
    CHECK(mem.f32(G::room_z1) > 100000.0f);
}
