#include "game/hotd2splash.h"

#include "assets/assets.h"
#include "assets/mods.h"
#include "game/hotd2hits.h"
#include "game/runtime.h"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace hotd::game {

void hotd2splashAddModels(StageData& stage)
{
    for (int k = 0; k < kSplashFrames; ++k) {
        const uint32_t own = kSplashModel + uint32_t(k);
        const auto src = stage.models.find(kSplashFirst + uint32_t(k));
        if (src == stage.models.end() || stage.models.count(own))
            continue;
        Model m = src->second;   // (the game's own, its name too: an effect for Models: Mixed)
        m.key = own;
        stage.models.emplace(own, std::move(m));
    }
}

bool packWaterSplash()
{
    static uint64_t gen = ~0ull;
    static bool on = false;
    const TexturePacks& tp = texturePacks();
    if (tp.generation() != gen) {
        gen = tp.generation();
        on = false;
        for (const ModPack& p : tp.active())
            for (const ModPack::ModelRepl& m : p.modelRepls)
                on = on || (m.id >= kSplashModel && m.id < kSplashModel + uint32_t(kSplashFrames));
    }
    return on;
}

void packSplashDraw(const Runtime& rt, DrawModel& d)
{
    if (d.model < kSplashFirst || d.model > kSplashLast || d.task == 0 || d.task >= 0xF0000000u) return;
    const bool splash = packWaterSplash();
    if (!splash && !packWorldHits()) return;
    using F = A::F;
    const uint32_t routine = rt.mem.u32(d.task);
    const bool body = routine == F::kind160_splash_anim;
    if (!body && routine != F::frog_splash) return;
    const uint32_t frame = d.model - kSplashFirst;
    d.model = kSplashModel + frame;
    if (!splash) return;   // (the world hits' pack alone: the game's own splash)
    for (int k = 0; k < 9; ++k) d.m[k] *= splashSize(body);
    d.blendAll = true;
    static const bool trace = std::getenv("HOTD_TRACE_SPLASH") != nullptr;   // (testing: each draw)
    if (trace)
        std::printf("splash %llu %s frame %u at %.2f %.2f %.2f\n", (unsigned long long)rt.frameCount, body ? "body" : "leaper", frame,
                    d.m[9], d.m[10], d.m[11]);
}

} // namespace hotd::game
