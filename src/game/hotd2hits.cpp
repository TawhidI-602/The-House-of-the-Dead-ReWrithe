#include "game/hotd2hits.h"

#include "assets/mods.h"
#include "game/runtime.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace hotd::game {

namespace {

// HOTD1's hit effects' frames: the wall flash / prop mark, the sparks, the water splash
constexpr uint32_t kSparksEnd = 0xA0;   // the Chariot's armor sparks' last frame: a pack has none for it
constexpr bool isHitModel(uint32_t m) { return (m >= 0x74 && m <= kSparksEnd) || (m >= 0x414 && m <= 0x428); }

} // namespace

// the highest mod that replaces `id` says world_hits = hotd2 for it
static bool hitsOf(uint32_t id, uint64_t& gen, bool& on)
{
    const TexturePacks& tp = texturePacks();
    if (tp.generation() != gen) {
        gen = tp.generation();
        on = false;
        for (const ModPack& p : tp.active()) {   // (the highest mod's generic flash is the one drawn)
            const auto it = std::find_if(p.modelRepls.begin(), p.modelRepls.end(), [id](const ModPack::ModelRepl& m) { return m.id == id; });
            if (it != p.modelRepls.end()) {
                on = it->worldHitsHotd2;
                break;
            }
        }
    }
    return on;
}

bool packWorldHits()
{
    static uint64_t gen = ~0ull;
    static bool on = false;
    return hitsOf(0x74, gen, on);
}

bool packWaterHits()
{
    static uint64_t gen = ~0ull;
    static bool on = false;
    return hitsOf(0x414, gen, on);
}

float hitNearSize(float depth)
{
    return depth < 15.0f ? std::max(depth * 0.0667f, 0.25f) : 1.0f;
}

uint32_t bounceSpark(uint32_t model, int step)
{
    if (model < 0x8A || model >= kSparksEnd) return model;
    // HOTD1's own first drawn frame: 0x8B, or 0x8D two at a time (ten draws for HOTD2's fifteen frames)
    const uint32_t frame = step == 2 ? (model < 0x8D ? 0 : (model - 0x8D) / 2 * 3 / 2) : model < 0x8B ? 0 : model - 0x8B;
    return 0x75 + std::min(frame, 15u);   // (0x84: a pack has nothing there, as after HOTD2's last)
}

void packWorldHitDraw(const Runtime& rt, DrawModel& d)
{
    if (!isHitModel(d.model) || d.task == 0 || d.task >= 0xF0000000u || !(d.model >= 0x414 ? packWaterHits() : packWorldHits())) return;
    using F = A::F;
    const uint32_t routine = rt.mem.u32(d.task);
    float own = 1.0f;   // HOTD1's own scale in this draw (the pack's models are at HOTD2's size)
    if (routine == F::shot_flash)
        own = rt.mem.f32(d.task + 0x33C);
    else if (routine == F::part_spark_anim)
        own = 0.8f;
    else if (routine != F::prop_bullet_impact_mark && routine != F::impact_effect)   // (the Chariot's armor, twice as large: they were drawn
        own = std::sqrt(d.m[0] * d.m[0] + d.m[1] * d.m[1] + d.m[2] * d.m[2]);        // so, black round them: user 2026-12-30, "huge black and red sparks")
    if (d.model == kSparksEnd) own = 1e6f;   // (nothing to see)
    // what bounces off a creature (armor, the Magician, a weapon, the iron ball) is not HOTD2's hit on a metal wall (effect 2, which burns
    // out dark red) but its effect 3 / 53 / 82, the additive one a pack has at 0x74 on (user 2026-12-31: "black and red sparks")
    if (routine == F::part_spark_anim || routine == F::impact_effect || routine == F::chariot_spark_anim || routine == F::hit_spark)
        d.model = bounceSpark(d.model, routine == F::part_spark_anim ? 2 : 1);
    const float size = hitNearSize(std::fabs(d.m[11])) / (own > 0.0f ? own : 1.0f);
    for (int k = 0; k < 9; ++k) d.m[k] *= size;
    if (routine == F::shot_flash && d.model >= 0x414) {   // water: facing the eye, as HOTD2 turns its splash (Hit_RecordImpact 0x405260)
        const float s = std::sqrt(d.m[0] * d.m[0] + d.m[1] * d.m[1] + d.m[2] * d.m[2]);
        for (int k = 0; k < 9; ++k) d.m[k] = k % 4 == 0 ? s : 0.0f;
    }
    d.blendAll = true;
    // (testing: HOTD_TRACE_HITS=1: each draw)
    static const bool trace = std::getenv("HOTD_TRACE_HITS") != nullptr;
    if (trace)
        std::printf("hit %llu model %X own %.3f scale %.4f at %.2f %.2f %.2f\n", (unsigned long long)rt.frameCount, d.model, own,
                    std::sqrt(d.m[0] * d.m[0] + d.m[1] * d.m[1] + d.m[2] * d.m[2]), d.m[9], d.m[10], d.m[11]);
}

void Runtime::shot_flash_spawn(float x, float y, float z, int player, int code)
{
    if (code == 5 ? packWaterHits() : packWorldHits()) hitCue_ = code == 3 ? kHitCueMetal : code == 5 ? kHitCueWater : kHitCueOther;
    port::Game<A>::shot_flash_spawn(x, y, z, player, code);
    hitCue_ = 0;
}

void Runtime::impact_effect_spawn(float x, float y, float z, int surface)
{
    if (packWorldHits() && (surface == 3 || surface == 10)) hitCue_ = kHitCueOther;   // (HOTD2's effect 53: its sound too)
    port::Game<A>::impact_effect_spawn(x, y, z, surface);
    hitCue_ = 0;
}

} // namespace hotd::game
