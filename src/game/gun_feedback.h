#pragma once
// By vdlex0 (GitHub #115, MIT), played with two RS3 Reapers on a PC by mindcycle11.
// Light gun feedback over a serial (COM) port: recoil, slide lock, the ammo LEDs and rumble of a Retro Shooter RS3 Reaper
// (GitHub #115). Off by default: Options > Controls > Light Gun Feedback; launcher.ini gunfeedback= (0 off, 1 RS3 Reaper),
// guncom1= / guncom2= (a COM port's number for player 1 / 2; 0: found by itself).
//
// What the gun does follows the game, not its trigger: a round fired (Game::shotsFired: player_shoot's own line, so no
// kick for an empty click, a pull off the screen or one that skips a scene), the rounds left, the reload, a life lost.
// Each gun has a thread of its own that alone writes to its port: the game never waits on a gun. A Reaper plugged in or
// pulled out while the game runs is taken on / let go. Windows only so far (elsewhere: nothing is opened).
#include <cstdint>
#include <memory>
#include <string>

namespace hotd::game {

class Runtime;
struct LaunchConfig;

namespace gunfb {
enum Event : unsigned { Shot = 1, Empty = 2, Reload = 4, Hit = 8 };

// What one gun is sent next: a pure function of the events and the time (tests/unit/gun_feedback_test.cpp). The gun's
// limits, from its manual: 83 ms between commands, the slide's lock 110 ms after a shot at the earliest.
struct Plan {
    static constexpr double kGapMs = 84, kLockMs = 115;
    unsigned pending = 0;
    int led = 1;                       // the pending shot's command: 1-4 rounds left, 5 the last one
    double lastSent = -1e9, lastShot = -1e9;
    void post(unsigned events, int ledNow);
    // the command due at `now` (ms), or null; wait = the ms until it is worth asking again (-1: until something happens)
    const char* next(double now, double& wait);
};
// The side LEDs' step for a shot that leaves `left` rounds of a magazine of `size`
int ledStep(int left, int size);

// A player's game state from one frame to the next, turned into events
struct Watch {
    bool seen = false;
    uint32_t shots = 0;
    int rounds = 0, lives = 0;
    unsigned step(uint32_t shotsNow, int roundsNow, int livesNow, int size, bool playing, int& led);
};

// The Reaper's player number (1-4) in a USB hardware ID or a device path; 0: not a Reaper
int reaperNumber(const std::string& usb);
} // namespace gunfb

class GunFeedback {
public:
    static constexpr int kPlayers = 2;
    GunFeedback();
    ~GunFeedback();                    // the slides go home and the guns are their own again
    GunFeedback(const GunFeedback&) = delete;
    GunFeedback& operator=(const GunFeedback&) = delete;
    void configure(const LaunchConfig& c);   // on / off and the ports, at once
    // once per loop. playing: a game is on (no menu, attract, viewer); gamePlayer: each local seat's player in the game
    // (online); device: each seat's light gun (its device path; empty: not known)
    void frame(const Runtime& rt, bool playing, const int gamePlayer[kPlayers], const std::string device[kPlayers]);
    void idle() { for (gunfb::Watch& w : watch_) w.seen = false; }   // no game on this screen
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    gunfb::Watch watch_[kPlayers];
};

} // namespace hotd::game
