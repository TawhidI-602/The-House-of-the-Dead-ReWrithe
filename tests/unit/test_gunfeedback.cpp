// GitHub #115 (game/gun_feedback.h): what a light gun is sent for what the game did: the events of a player's frames, the
// commands' order and spacing (the RS3 Reaper's limits), the LEDs' steps and which gun is a Reaper.
#include "check.h"

#include "game/gun_feedback.h"

#include <cstring>

using namespace hotd::game::gunfb;

TEST(gunfeedback, events)
{
    Watch w;
    int led = 0;
    CHECK_EQ(w.step(0, 6, 3, 6, false, led), 0u);         // a menu
    CHECK_EQ(w.step(0, 6, 3, 6, true, led), unsigned(Reload));   // the play begins
    const int want[6] = {1, 1, 2, 3, 4, 5};
    for (int i = 0; i < 6; ++i) {
        CHECK_EQ(w.step(uint32_t(i + 1), 5 - i, 3, 6, true, led), i == 5 ? unsigned(Shot | Empty) : unsigned(Shot));
        CHECK_EQ(led, want[i]);
        CHECK_EQ(w.step(uint32_t(i + 1), 5 - i, 3, 6, true, led), 0u);   // the next frame: nothing again
    }
    CHECK_EQ(w.step(6, 0, 3, 6, true, led), 0u);          // an empty click
    CHECK_EQ(w.step(6, 6, 3, 6, true, led), unsigned(Reload));
    CHECK_EQ(w.step(6, 6, 2, 6, true, led), unsigned(Hit));
    CHECK_EQ(w.step(7, 6, 2, 6, true, led), unsigned(Shot));   // Infinite Ammo
    CHECK_EQ(led, 1);
    CHECK_EQ(w.step(8, 5, 1, 6, true, led), unsigned(Shot | Hit));
    CHECK_EQ(w.step(8, 5, 0, 6, false, led), 0u);         // out of play: a continue's lives and rounds are no events
    CHECK_EQ(w.step(0, 6, 3, 6, true, led), unsigned(Reload));   // a new game (its counters from 0)
    CHECK_EQ(ledStep(19, 20), 1);
    CHECK_EQ(ledStep(1, 20), 4);
    CHECK_EQ(ledStep(0, 1), 5);
}

TEST(gunfeedback, timing)
{
    Plan p;
    double wait = 0, last = -1e9, shot = -1e9, lock = 0;
    int kicks = 0, rumbles = 0, homes = 0;
    for (int t = 0; t < 3000; ++t) {
        if (t < 2000 && t % 50 == 0) p.post(t == 1950 ? Shot | Empty : unsigned(Shot), t == 1950 ? 5 : 2);   // 20 shots a second
        if (t == 1000) p.post(Hit, 0);
        if (t == 2600) p.post(Reload, 0);
        const char* c = p.next(t, wait);
        if (!c) continue;
        CHECK(t - last >= Plan::kGapMs);
        last = t;
        if (c[1] == '0') { CHECK(t - shot >= 110); lock = t; }
        else if (c[1] == '6') { CHECK_EQ(t, 2600); ++homes; }
        else if (c[1] == 'Z') ++rumbles;
        else { shot = t; ++kicks; }
    }
    CHECK(kicks >= 20 && kicks <= 25);                    // as many as the gun can
    CHECK(lock > 1950);
    CHECK_EQ(rumbles, 1);
    CHECK_EQ(homes, 1);
    Plan q;                                               // reloaded before the slide locked: it never does
    q.post(Shot | Empty, 5);
    CHECK(!std::strcmp(q.next(0, wait), "Z5"));
    q.post(Reload, 0);
    CHECK(q.next(50, wait) == nullptr);
    CHECK(!std::strcmp(q.next(90, wait), "Z6"));
    CHECK(q.next(500, wait) == nullptr);
    CHECK(wait < 0);
}

TEST(gunfeedback, devices)
{
    CHECK_EQ(reaperNumber("USB\\VID_0483&PID_5750&REV_0200&MI_01"), 1);
    CHECK_EQ(reaperNumber("\\\\?\\hid#vid_0483&pid_5751&mi_00&col01#9&0&0000#{0}"), 2);
    CHECK_EQ(reaperNumber("USB\\VID_0483&PID_5740&REV_0200"), 0);
    CHECK_EQ(reaperNumber("USB\\VID_0483&PID_575"), 0);
    CHECK_EQ(reaperNumber("-"), 0);
}
