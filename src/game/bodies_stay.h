// The Bodies Stay effect (user 2026-12-28, a player's wish: "prevents the zombies from disappearing ... until they are
// unloaded or when a wave of survival is done"): the dead stay where they fell instead of blinking out.
//
// DRAW ONLY, as the Ragdoll mod: it runs after the frame's logic and adds to the frame's draw list alone; the memory is
// only read, so the hits, the scores, replays and online games are the same with or without it.
//
// StayRule decides how long; three things hold bodies by it: this file's own (the game's death pose), the Ragdoll mod's
// and the HOTD2 Effects mod's (they sink and dissolve only when it lets them go).
#pragma once

#include <cstdint>
#include <map>
#include <string>

namespace hotd::game {

class Runtime;

struct BodiesStaySettings {
    bool on = false;
    int frames = 0;        // "How Long": 0 until its place is unloaded, else frames (30 s, 1 min)
};
BodiesStaySettings& bodiesStaySettings();
void bodiesStayConfigure(bool on, const std::map<std::string, std::string>& values);

// one kept body's hold: taken when it lies dead, asked once a frame
struct StayHold {
    int place = -1, scene = -1;   // -1: not taken yet
    int age = 0;
    bool over = false;            // its time is up: it fades out
};

class StayRule {
public:
    // the most bodies kept at once: past it the oldest fade out
    static constexpr int kMost = 30;
    // once a frame, before the bodies are drawn: another texture area or chapter: `place` changes (the bodies' own pictures
    // are gone: away at once); a cut-scene begins or a Survival round is done: `scene` changes (they fade out)
    void frame(int chapter, int area, bool cutScene, bool betweenRounds);
    enum Is { Stays, Fades, Gone };
    Is ask(StayHold& h, int frames, bool advance) const;

private:
    int chapter_ = -1, area_ = -1, place_ = 0, scene_ = 0;
    bool cut_ = false, between_ = false;
};

// this frame's rule from the game's state, then the plain bodies (Runtime::frame, after the Ragdoll mod's)
void bodiesStayRuleFrame(Runtime& rt);
void bodiesStayFrame(Runtime& rt);
const StayRule* bodiesStayRule(const Runtime& rt);   // null: the effect is off

} // namespace hotd::game
