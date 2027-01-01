// Character Select with a gamepad for every player (charsel_pads_test.h)
#include "game/charsel_pads_test.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace hotd::game {

namespace {

struct Test {
    int frame = 0, failed = 0, checks = 0;
    SDL_Joystick* joy[4] = {};
    SDL_JoystickID id[4] = {};
    int goal = 0, at = 0;    // the goal's number, its frame
    int wait = 0;            // frames till the next look
    int before[4] = {}, want = 0;
    bool pressed = false, started = false;
    int heldPad = -1;
    SDL_GamepadButton held = SDL_GAMEPAD_BUTTON_INVALID;

    void check(bool ok, const std::string& what)
    {
        ++checks, failed += !ok;
        std::printf("charsel pads: %s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    }
    void hold(int pad, SDL_GamepadButton b)   // one button held at a time (INVALID: none)
    {
        if (pad == heldPad && b == held)
            return;
        if (held != SDL_GAMEPAD_BUTTON_INVALID)
            SDL_SetJoystickVirtualButton(joy[heldPad], held, false);
        heldPad = pad, held = b;
        if (b != SDL_GAMEPAD_BUTTON_INVALID)
            SDL_SetJoystickVirtualButton(joy[pad], b, true);
        SDL_UpdateJoysticks();
    }
};
Test t;

} // namespace

bool charselPadsTest(Frontend& fe, Pads& pads, LaunchConfig& cfg, int players)
{
    // the players pick in an order that is not their seats' (everyone's own pad takes the turn); the last goal: Start
    static const int kOrder[4] = {2, 1, 3, 0};
    std::vector<int> order;
    for (int p : kOrder)
        if (p < players) order.push_back(p);
    const int f = t.frame++;
    if (f == 0) {
        for (int p = 0; p < players; ++p) {
            SDL_VirtualJoystickDesc d;
            SDL_INIT_INTERFACE(&d);
            d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
            d.naxes = SDL_GAMEPAD_AXIS_COUNT;
            d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
            d.vendor_id = 0x045E, d.product_id = 0x0B12, d.name = "Test Xbox pad (Character Select)";
            t.id[p] = SDL_AttachVirtualJoystick(&d);
            t.joy[p] = t.id[p] ? SDL_OpenJoystick(t.id[p]) : nullptr;
        }
        cfg.players = players;
        cfg.p1Input = cfg.p2Input = cfg.p3Input = cfg.p4Input = 2;
        pads.configure(cfg);
    }
    if (f < 20)
        return true;
    if (f == 20) {
        pads.refresh();
        bool all = true;
        for (int p = 0; p < players; ++p) all = all && t.joy[p] && pads.playerOf(t.id[p]) == p;
        t.check(all, "a pad for each of the " + std::to_string(players) + " players");
        fe.onCharSelectStart = [](bool) { t.started = true; };
        for (int p = 0; p < 4; ++p) fe.pcChars[p] = p + 1;
        fe.charSelectOpen(players);
        t.wait = 20;
        if (!all) return false;
    }
    if (t.wait > 0) {
        --t.wait;
        if (t.wait == 4) t.hold(t.heldPad, SDL_GAMEPAD_BUTTON_INVALID);   // (a press: let go, then a look)
        return true;
    }
    const bool start = t.goal == int(order.size());
    const int pad = start ? 0 : order[size_t(t.goal)];
    const bool remake = cfg.menuStyle == 1;
    if (t.at++ == 0) {
        std::copy(fe.pcChars, fe.pcChars + 4, t.before);
        if (players > 2 && fe.charSelectSeat() != pad) {   // (1-2 players: whoever presses, the lit seat picks)
            t.hold(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT), t.wait = 8;
            return true;
        }
    }
    const int seat = players > 2 ? pad : fe.charSelectSeat();
    if (t.pressed || t.at > 900) {   // the goal's end
        if (start) {
            t.check(t.started, "player 1's pad starts the game");
        } else {
            bool others = true;
            for (int q = 0; q < players; ++q) others = others && (q == pad || players <= 2 || fe.pcChars[q] == t.before[q]);
            const bool got = players > 2 ? fe.pcChars[pad] == t.want : std::count(fe.pcChars, fe.pcChars + players, t.want) > 0;
            t.check(fe.screen() == 16 && got && others, "player " + std::to_string(pad + 1) + "'s own pad picks character " + std::to_string(t.want) +
                        (t.pressed ? "" : " (the hand never got there)") + (others ? "" : " (another player's pick changed too)"));
        }
        t.hold(pad, SDL_GAMEPAD_BUTTON_INVALID);
        t.pressed = false, t.at = 0;
        if (!start) {
            ++t.goal;
            return true;
        }
        std::printf("charsel pads: %d players, %s menu: %d checks, %d failed\n", players, remake ? "Remake" : "Classic", t.checks, t.failed);
        std::fflush(stdout);
        for (int p = 0; p < players; ++p) {
            if (t.joy[p]) SDL_CloseJoystick(t.joy[p]);
            if (t.id[p]) SDL_DetachVirtualJoystick(t.id[p]);
        }
        return false;
    }
    int x = 0, y = 0;
    const int ch = fe.charSelectSpot(start ? -1 : 8 + 2 * seat, x, y);   // (the second row's)
    if (ch < 0)
        return true;
    if (!start) t.want = ch;
    const int dx = x - fe.handX(), dy = y - fe.handY(), near = remake ? 20 : 8;
    const SDL_GamepadButton go = std::abs(dy) > near ? (dy < 0 ? SDL_GAMEPAD_BUTTON_DPAD_UP : SDL_GAMEPAD_BUTTON_DPAD_DOWN)
                                 : std::abs(dx) > near ? (dx < 0 ? SDL_GAMEPAD_BUTTON_DPAD_LEFT : SDL_GAMEPAD_BUTTON_DPAD_RIGHT)
                                                       : SDL_GAMEPAD_BUTTON_SOUTH;
    if (go == SDL_GAMEPAD_BUTTON_SOUTH) {
        t.hold(pad, SDL_GAMEPAD_BUTTON_INVALID);
        t.hold(pad, go), t.pressed = true, t.wait = 60;
    } else if (remake) {
        t.hold(pad, go), t.wait = 8;   // a step a press
    } else {
        t.hold(pad, go);               // the hand goes while it is held
    }
    return true;
}

} // namespace hotd::game
