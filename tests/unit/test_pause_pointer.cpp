// v150final: the pause menu with the mouse left resting on one of its lines: Return takes the line the arrows chose (the
// resting pointer's was taken: Continue chosen, the mouse on Exit: the game ended); a click still takes the pointer's
#include "check.h"

#include "game/pause.h"
#include "game/runtime.h"

#include <vector>

using namespace hotd::game;

namespace {
struct Paused {
    hotd::port::Mem mem;
    std::vector<uint32_t> copro = std::vector<uint32_t>(0x8000);
    hotd::port::Tgp tgp{copro.data(), copro.size()};
    Runtime rt{mem, tgp};
    Pause p;
    int exits = 0;
    Paused()
    {
        p.onExit = [this] { ++exits; };
        p.enter();
    }
    void frame(PauseInput in) { p.frame(rt, in); }
};
PauseInput resting(int line)
{
    PauseInput in;
    in.hover = line;
    return in;
}
} // namespace

TEST(fixes, pause_return_takes_the_arrows_line_not_the_resting_pointers)
{
    Paused g;
    PauseInput move = resting(1);
    move.pointerMoved = true;
    g.frame(move);   // the mouse comes to Exit and stays there
    CHECK_EQ(g.p.selection(), 1);
    PauseInput up = resting(1);
    up.up = true;
    g.frame(up);
    CHECK_EQ(g.p.selection(), 0);   // Continue
    PauseInput enter = resting(1);
    enter.activate = true;
    g.frame(enter);
    CHECK_EQ(g.exits, 0);
    CHECK(!g.p.paused());
}

TEST(fixes, pause_a_click_takes_the_pointers_line)
{
    Paused g;
    PauseInput click = resting(1);
    click.activate = click.click = true;
    g.frame(click);
    CHECK_EQ(g.exits, 1);
}
