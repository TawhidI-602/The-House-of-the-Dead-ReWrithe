// A creature's shadow in its own shape, as HOTD1 makes them: each part drawn once more, black, laid flat on the floor by the
// game's shadow projection (part_draw 0x36240). HOTD1 draws plain copies of its creatures' parts for it, by the creature's
// type; the cut creatures (Survival, Horde) and the parts a mod replaces have none that fit: their own parts are drawn.
// A character a mod draws as one body: game/rigswap.cpp. Draws only (user 2026-12-29)
#pragma once

#include "game/runtime.h"

#include <cstdint>
#include <map>
#include <set>
#include <utility>

namespace hotd::game {

void blackShadow(DrawModel& d);             // solid black, as HOTD1's
void cutShadowModels(Runtime& rt);          // the set-up: the cut creatures' shadows are their own parts (undone with Survival's tables)
void cutShadowFrame(Runtime& rt);           // a frame's end: .. in black

// the parts a mod replaces: their shadow draws take the part's own model
class PartShadows {
public:
    void frame(const Runtime& rt);          // the active mods' models, the models drawn this frame
    bool any() const { return !models_[0].empty() || !models_[1].empty(); }
    uint32_t modelFor(const DrawModel& shadow, bool pc) const;   // 0: the game's own
private:
    int seen_ = -1;
    std::set<uint32_t> models_[2];          // arcade, PC
    std::map<std::pair<uint32_t, uint32_t>, uint32_t> drawn_;   // body, part -> its model
};

} // namespace hotd::game
