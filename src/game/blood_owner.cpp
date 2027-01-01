#include "game/blood_owner.h"

#include "assets/arcade_anim.h"
#include "game/body_blood.h"
#include "game/hotd2fx.h"
#include "game/runtime.h"

#include <cstdio>
#include <cstdlib>

namespace hotd::game {

bool BloodOwners::effect(uint32_t m)
{
    return (m >= 7 && m <= 0x23) || (m >= 0x1AF && m <= 0x1BF) || (m >= 0x46B && m <= 0x4A3) || (m >= 0x58A && m <= 0x5A6) || m == kBloodPoolModel || m == kPoolFoamModel;
}

void BloodOwners::frame(const Runtime& rt, const CreatureAnimations& anim)
{
    ++frame_;
    for (const DrawModel& d : rt.drawList) {
        if (d.shadow || effect(d.model) || d.bloodType >= 0 || d.bloodPack >= 0) continue;
        const uint32_t key = d.body != 0 ? d.body : d.task;
        if (key == 0 || key >= 0xF0000000u || !rt.mem.mapped(key) || !rt.mem.mapped(key + 0xCE)) continue;
        const uint32_t serial = rt.mem.u32(key + 8);
        Creature& c = creatures_[key];
        const bool fresh = c.serial != serial || c.seen != frame_;
        if (d.body != 0) {
            const int type = rt.mem.at<int16_t>(d.body + 0xCC);
            c.owner = {!d.hotd1Look && bodyblood::packType(type, anim), type, key};
        } else if (fresh || c.owner.type < 0) {   // (no body: by its models, any one of them the pack's)
            const bool pack = !d.hotd1Look && bodyblood::packModel(d.model);
            c.owner = {pack || (!fresh && c.owner.pack), -1, key};
        }
        c.serial = serial, c.seen = frame_;
        for (int k = 0; k < 3; ++k) c.at[k] = d.m[9 + k];
    }
    if (creatures_.size() > 1024)   // (the long gone)
        for (auto it = creatures_.begin(); it != creatures_.end();)
            it = frame_ - it->second.seen > 3600 ? creatures_.erase(it) : std::next(it);
}

BloodOwners::Owner BloodOwners::of(const Runtime& rt, const DrawModel& d, const CreatureAnimations& anim) const
{
    const bool fx = effect(d.model);
    // a corpse's kept parts, its bursts and its pool (game/hotd2fx.h): their creature's type and look are kept with them
    if (d.bloodType >= 0)
        return {d.bloodPack != 0 && !d.hotd1Look && bodyblood::packType(d.bloodType, anim), d.bloodType, d.body != 0 ? d.body : d.task};
    if (d.bloodPack >= 0) return {d.bloodPack == 1, -1, d.task};
    if (d.body != 0 && rt.mem.mapped(d.body + 0xCC)) {
        const int type = rt.mem.at<int16_t>(d.body + 0xCC);
        return {!d.hotd1Look && bodyblood::packType(type, anim), type, d.body};
    }
    static const bool trace = std::getenv("HOTD_BLOOD_OWNER_TRACE") != nullptr;   // testing: how each effect was told
    // the creature that made its task (+0x18, its serial +0x1C), or that one's maker ..
    uint32_t t = d.task;
    for (int depth = 0; depth < 3 && t != 0 && t < 0xF0000000u && rt.mem.mapped(t) && rt.mem.mapped(t + 0x1C); ++depth) {
        const uint32_t maker = rt.mem.u32(t + 0x18);
        if (const auto it = creatures_.find(maker);
            it != creatures_.end() && it->second.serial == rt.mem.u32(t + 0x1C) && (fx || it->second.owner.type >= 0)) {
            if (trace && fx) std::printf("blood owner: model %X by maker %d type %d pack %d\n", d.model, depth, it->second.owner.type, int(it->second.owner.pack));
            return it->second.owner;
        }
        t = maker;
    }
    if (!fx) return {!d.hotd1Look && bodyblood::packModel(d.model), -1, d.task};
    float best = 30.0f * 30.0f;   // the one it is on (the nearest creature)
    Owner o{false, -1, d.task};
    for (const auto& [key, c] : creatures_) {
        if (c.seen != frame_ || (c.owner.type < 0 && !c.owner.pack)) continue;   // (not a prop, the world)
        float q = 0;
        for (int k = 0; k < 3; ++k) q += (c.at[k] - d.m[9 + k]) * (c.at[k] - d.m[9 + k]);
        if (q < best) best = q, o = c.owner;
    }
    if (trace) std::printf("blood owner: model %X by %s type %d pack %d\n", d.model, best < 900.0f ? "nearest" : "none", o.type, int(o.pack));
    return o;
}

}   // namespace hotd::game
