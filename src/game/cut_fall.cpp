#include "game/cut_fall.h"

#include "game/draw_space.h"
#include "game/ragdoll.h"
#include "game/runtime.h"
#include "game/survival.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <vector>

namespace hotd::game {

namespace {
constexpr int kDisiprin = 52;
constexpr float kSunk = 0.4f;   // as deep in the floor as the zombies' knees and feet are in the same falls

struct Part { uint32_t model; std::vector<std::array<float, 3>> points; };
// the outermost points of its head, trunk and legs, in each part's own axes
const std::vector<Part> kParts = {
    {0xA91, {{{4.09f, -0.12f, -0.40f}}, {{0.38f, 0.42f, 0.44f}}, {{1.67f, 1.03f, -0.47f}}, {{1.54f, -1.83f, -0.58f}}, {{1.43f, 0.02f, 1.56f}}, {{1.43f, 0.02f, -1.56f}}, {{3.92f, 0.32f, 0.25f}}, {{3.92f, 0.32f, -0.25f}}, {{4.08f, -0.48f, 0.22f}}, {{4.08f, -0.48f, -0.22f}}, {{0.76f, 0.55f, 1.06f}}, {{0.76f, 0.55f, -1.06f}}, {{1.21f, -1.47f, 1.19f}}, {{1.21f, -1.47f, -1.19f}}}},
    {0xA89, {{{1.89f, 0.00f, 1.08f}}, {{-0.74f, -0.00f, -1.08f}}, {{-0.02f, 0.70f, -0.93f}}, {{-0.01f, -0.70f, -0.93f}}, {{1.70f, 0.00f, 1.37f}}, {{-0.02f, 0.00f, -1.64f}}, {{0.73f, 0.37f, -1.42f}}, {{0.73f, -0.37f, -1.42f}}, {{-0.24f, 0.35f, 0.04f}}, {{-0.37f, 0.30f, -1.47f}}, {{-0.24f, -0.35f, 0.04f}}, {{-0.37f, -0.30f, -1.47f}}}},
    {0xA8E, {{{2.77f, 0.06f, 0.28f}}, {{0.18f, -0.49f, -0.46f}}, {{1.33f, 0.82f, -0.59f}}, {{1.38f, -1.21f, 0.73f}}, {{1.54f, 0.06f, 1.48f}}, {{1.54f, 0.06f, -1.48f}}, {{2.03f, 0.48f, 1.19f}}, {{2.03f, 0.48f, -1.19f}}, {{2.24f, -0.86f, 0.62f}}, {{2.24f, -0.86f, -0.62f}}, {{0.45f, 0.54f, 0.75f}}, {{0.45f, 0.54f, -0.75f}}, {{0.64f, -0.99f, 0.66f}}, {{0.64f, -0.99f, -0.66f}}}},
    {0xA90, {{{3.90f, 0.49f, 0.01f}}, {{-0.48f, -0.34f, -0.53f}}, {{1.35f, 0.78f, -0.03f}}, {{0.98f, -1.18f, 0.02f}}, {{0.52f, 0.36f, 0.83f}}, {{0.85f, 0.27f, -0.79f}}, {{3.85f, 0.32f, 0.51f}}, {{3.83f, 0.23f, -0.33f}}, {{3.69f, -0.22f, 0.51f}}, {{3.69f, -0.28f, -0.33f}}, {{-0.46f, 0.52f, 0.20f}}, {{-0.48f, 0.12f, -0.53f}}, {{-0.47f, -0.75f, 0.20f}}}},
    {0xA8B, {{{5.25f, 0.15f, -0.19f}}, {{-0.51f, 0.19f, -0.31f}}, {{2.01f, 0.62f, -0.01f}}, {{1.50f, -0.90f, 0.06f}}, {{1.72f, -0.59f, 0.61f}}, {{1.59f, 0.22f, -0.58f}}, {{5.25f, 0.14f, 0.34f}}, {{5.25f, -0.26f, 0.34f}}, {{5.25f, -0.26f, -0.19f}}, {{-0.50f, 0.17f, 0.47f}}, {{-0.48f, -0.32f, 0.43f}}, {{-0.48f, -0.32f, -0.32f}}}},
    {0xA88, {{{1.84f, 0.65f, -0.48f}}, {{-0.18f, -0.47f, 0.24f}}, {{1.25f, 0.76f, 0.40f}}, {{0.62f, -0.74f, 0.18f}}, {{1.55f, 0.71f, 0.53f}}, {{1.55f, 0.71f, -0.48f}}, {{1.84f, 0.65f, 0.53f}}, {{1.84f, -0.40f, 0.09f}}, {{1.84f, -0.40f, 0.02f}}, {{-0.13f, 0.36f, 0.29f}}, {{-0.13f, 0.36f, -0.17f}}, {{-0.18f, -0.47f, -0.04f}}}},
    {0xA95, {{{0.08f, 0.37f, 0.38f}}, {{-0.50f, 0.09f, -0.36f}}, {{0.08f, 0.61f, 0.13f}}, {{0.07f, -0.02f, 0.47f}}, {{-0.22f, 0.04f, 0.47f}}, {{-0.22f, 0.04f, -0.54f}}, {{0.08f, 0.37f, -0.43f}}, {{0.07f, -0.02f, -0.54f}}, {{-0.33f, 0.39f, 0.30f}}, {{-0.33f, 0.39f, -0.31f}}, {{-0.50f, 0.09f, 0.34f}}}},
    {0xA8F, {{{3.90f, 0.49f, -0.01f}}, {{-0.48f, -0.34f, 0.53f}}, {{1.35f, 0.78f, 0.03f}}, {{0.98f, -1.18f, -0.02f}}, {{0.84f, -0.69f, 0.78f}}, {{0.52f, 0.36f, -0.83f}}, {{3.83f, 0.23f, 0.33f}}, {{3.85f, 0.32f, -0.51f}}, {{3.69f, -0.29f, 0.33f}}, {{3.69f, -0.22f, -0.51f}}, {{-0.48f, 0.12f, 0.53f}}, {{-0.46f, 0.52f, -0.20f}}, {{-0.47f, -0.75f, -0.20f}}}},
    {0xA8A, {{{5.25f, 0.15f, 0.18f}}, {{-0.51f, 0.19f, 0.31f}}, {{2.01f, 0.62f, 0.01f}}, {{1.50f, -0.90f, -0.07f}}, {{1.47f, -0.60f, 0.58f}}, {{1.84f, 0.22f, -0.61f}}, {{5.25f, 0.13f, -0.35f}}, {{5.25f, -0.26f, 0.18f}}, {{5.25f, -0.26f, -0.35f}}, {{-0.50f, 0.17f, -0.47f}}, {{-0.48f, -0.32f, 0.31f}}, {{-0.48f, -0.32f, -0.44f}}}},
    {0xA87, {{{1.84f, 0.64f, 0.47f}}, {{-0.18f, -0.47f, -0.24f}}, {{1.25f, 0.75f, 0.29f}}, {{0.62f, -0.75f, -0.19f}}, {{1.55f, 0.70f, 0.47f}}, {{1.84f, 0.64f, -0.54f}}, {{1.84f, -0.40f, -0.02f}}, {{1.84f, -0.40f, -0.10f}}, {{-0.13f, 0.35f, 0.16f}}, {{-0.13f, 0.35f, -0.29f}}, {{-0.18f, -0.47f, 0.03f}}}},
    {0xA94, {{{0.08f, 0.37f, 0.43f}}, {{-0.50f, 0.09f, -0.34f}}, {{0.08f, 0.61f, 0.11f}}, {{0.07f, -0.02f, -0.47f}}, {{-0.22f, 0.04f, 0.54f}}, {{0.08f, 0.37f, -0.38f}}, {{0.07f, -0.02f, 0.54f}}, {{-0.33f, 0.39f, 0.31f}}, {{-0.33f, 0.39f, -0.30f}}, {{-0.50f, 0.09f, 0.36f}}}},
};

struct Body { float floor = 0, low = 1e9f; bool floorKnown = false; };
CutFallSeen gSeen;
} // namespace

const CutFallSeen& cutFallSeen() { return gSeen; }

void cutFallFrame(Runtime& rt)
{
    static const char* const mutant = survivalEnv("MUTANT");   // (testing: disipfloat, the falls as the game has them)
    static const bool off = mutant && std::strstr(mutant, "disipfloat");
    std::map<uint32_t, Body> falls;
    for (const DrawModel& d : rt.drawList) {
        if (d.body == 0 || !rt.mem.mapped(d.body + 0xF4) || rt.mem.at<int16_t>(d.body + 0xCC) != kDisiprin) continue;
        if (!falls.count(d.body) && !creatureDying(rt, d.body)) continue;
        Body& b = falls[d.body];
        if (d.shadow) {
            if (!b.floorKnown) b.floor = d.shadowFloor, b.floorKnown = true;
            continue;
        }
        float m[12];
        std::copy(d.m, d.m + 12, m);
        matToWorld(rt.camera, m);
        for (const Part& p : kParts)
            if (p.model == d.model)
                for (const auto& q : p.points) b.low = std::min(b.low, m[1] * q[0] + m[4] * q[1] + m[7] * q[2] + m[10]);
    }
    for (const auto& [body, b] : falls) {
        if (!b.floorKnown || b.low > 1e8f) continue;
        const float down = off ? 0.0f : std::max(0.0f, b.low - (b.floor - kSunk));
        gSeen.over = std::max(gSeen.over, b.low - down - b.floor), ++gSeen.frames;
        if (down <= 0.0f) continue;
        const auto lower = [&](float* m) { matToWorld(rt.camera, m), m[10] -= down, matToCamera(rt.camera, m); };
        for (DrawModel& d : rt.drawList)
            if (d.body == body) lower(d.m);
        for (Runtime::SkinDraw& s : rt.skinDraws)
            if (s.body == body) lower(s.a), lower(s.b);
    }
}

} // namespace hotd::game
