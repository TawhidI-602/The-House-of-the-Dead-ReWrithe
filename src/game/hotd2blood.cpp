#include "game/hotd2blood.h"

#include "assets/mods.h"
#include "game/runtime.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace hotd::game {

namespace {

constexpr uint32_t kSpray = 7, kSprayEnd = 0x23, kChunk = 0x46B, kChunkEnd = 0x4A3;

// the active packs' spray / chunks say blood_effect = hotd2 (looked up again when the packs change; the highest mod's is the one drawn)
struct Given { bool spray = false, chunks = false; };
const Given& given()
{
    static uint64_t gen = ~0ull;
    static Given g;
    const TexturePacks& tp = texturePacks();
    if (tp.generation() != gen) {
        gen = tp.generation();
        g = {};
        bool spray = false, chunks = false;
        for (const ModPack& p : tp.active())
            for (const ModPack::ModelRepl& m : p.modelRepls) {
                if (m.id == kSpray && !spray) spray = true, g.spray = m.bloodEffectHotd2;
                if (m.id == kChunk && !chunks) chunks = true, g.chunks = m.bloodEffectHotd2;
            }
    }
    return g;
}

bool isSpray(uint32_t model) { return model >= kSpray && model <= kSprayEnd; }

} // namespace

bool packBlood(uint32_t model)
{
    return isSpray(model) ? given().spray : model >= kChunk && model <= kChunkEnd && given().chunks;
}

void packBloodDraw(const Runtime& rt, DrawModel& d)
{
    if (!packBlood(d.model)) return;
    if (isSpray(d.model)) d.blendAll = true;
    if (d.task == 0 || d.task >= 0xF0000000u) return;
    const float size = rt.bloodSizes.of(d.task, rt.mem.u32(d.task + 8), 1.0f);
    for (int k = 0; k < 9; ++k) d.m[k] *= size;
    // (testing: HOTD_TRACE_BLOOD=1: each spray / chunk draw: the size it was given, its own scale and its depth)
    static const bool trace = std::getenv("HOTD_TRACE_BLOOD") != nullptr;
    if (trace)
        std::printf("blood %llu model %X effect %u size %.4f scale %.4f at %.2f %.2f %.2f\n", (unsigned long long)rt.frameCount, d.model,
                    rt.mem.u32(d.task + 8), size, std::sqrt(d.m[0] * d.m[0] + d.m[1] * d.m[1] + d.m[2] * d.m[2]), d.m[9], d.m[10], d.m[11]);
}

} // namespace hotd::game
