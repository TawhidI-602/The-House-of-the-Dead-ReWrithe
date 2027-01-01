// Whose a blood effect, a loose piece or a pool is (play, with a pack's Creature Blood on): a body, wound, burst, drip,
// mark, pool or severed part belongs to the creature it came from, HOTD1's own or the pack's (game/body_blood.h packType /
// packModel; a HOTD1-look body of a Mixed pack is HOTD1's). The effects name no body: they go by the task that made their
// task, then the nearest creature. Read only: drawing alone.
#pragma once

#include <cstdint>
#include <map>

namespace hotd {
class CreatureAnimations;
}

namespace hotd::game {

struct DrawModel;
class Runtime;

class BloodOwners {
public:
    struct Owner {
        bool pack = false;    // the pack draws its creature (else HOTD1's)
        int type = -1;        // the creature type, -1 none (no body: the slugs, the frogs ..)
        uint32_t id = 0;      // the creature's body / task (Rainbow: each creature its own place in the cycle)
    };
    // once per drawn frame, before the items: every creature drawn now, by its body or task
    void frame(const Runtime& rt, const CreatureAnimations& anim);
    Owner of(const Runtime& rt, const DrawModel& dm, const CreatureAnimations& anim) const;
    // a blood burst, drip, chunk, splash, pool or foam model
    static bool effect(uint32_t model);

private:
    struct Creature {
        uint32_t serial = 0;
        Owner owner;
        float at[3] = {};
        uint64_t seen = 0;
    };
    std::map<uint32_t, Creature> creatures_;   // body / task -> the creature
    uint64_t frame_ = 0;
};

}   // namespace hotd::game
