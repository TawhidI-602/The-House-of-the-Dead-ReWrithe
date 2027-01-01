// Horde Mode (game/horde.h): which creature comes next. User 2027-01-01: "give horde mode more variety of creatures (not
// just the same creature spawning over in one section) since we have all 7 cut creatures now". Of the kinds a place can
// send, one of those that came longest ago: with n kinds none comes again within the next n / 2. No game state here.
#pragma once

#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace hotd::game {

struct MixKind {
    int16_t type = 0, action = 0, life = 0;
    float speed = 1.0f;     // its walk speed over the copied creature's
};

class HordeMix {
public:
    static constexpr int kBig = 200;    // hit points: one of such a kind at a time
    void saw(int type);                 // one came (the script's own too)
    // the place in `kinds` of the next one (-1: none); alive: the types in play
    int pick(const std::vector<MixKind>& kinds, const std::vector<int>& alive, const std::function<uint32_t()>& random) const;

private:
    std::vector<std::pair<int, uint32_t>> last_;   // type, its turn
    uint32_t turn_ = 0;
    uint32_t turnOf(int type) const;
};

} // namespace hotd::game
