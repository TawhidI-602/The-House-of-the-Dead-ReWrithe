#include "game/syndy_fall.h"

#include "game/draw_space.h"
#include "game/ragdoll.h"
#include "game/runtime.h"
#include "game/syndy_legs.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>

namespace hotd::game {

namespace {
constexpr int kSyndy = 10;
constexpr uint32_t kChest = 0x14D2, kHead = 0x14CA, kHips = 0x14CF, kHammerHand = 0x14D4;
// each limb from the body out: the part at the shoulder or hip, the next, the end (a foot with its toes)
struct Limb { uint32_t part[4]; bool leg; };
constexpr Limb kLimbs[] = {{{0x14CD, 0x14D7, 0x14D3, 0}, false}, {{0x14CE, 0x14D8, 0x14D4, 0}, false}, {{0x14D0, 0x14CB, 0x14C8, 0x14D5}, true}, {{0x14D1, 0x14CC, 0x14C9, 0x14D6}, true}};
constexpr float kSettle = 14.0f;                 // frames until she is held to the floor
constexpr float kHammerFrom = 6.0f, kHammerTo = 42.0f;   // .. and the hammer goes down
constexpr float kDownMost = 8.0f, kUpMost = 4.0f;
constexpr float kLieIn = 0.6f, kLimbIn = 0.2f;   // a lying body is pressed into the ground a little, as the other zombies' are
constexpr float kRestFrom = 40.0f, kRestTo = 75.0f;   // frames in which her arms and legs come to rest
constexpr float kLiesUnder = 0.4f, kStandsOver = 2.6f;   // her trunk's lowest over her thighs' and shins': lying, on her feet or knees
// the hammer in the hand's own axes: where she grips it, the middle of its head, how thick that is
constexpr float kGrip[3] = {0.53f, 0.0f, 0.0f}, kMallet[3] = {2.7f, 0.0f, -6.95f}, kHeadHalf = 0.95f;


struct Part { uint32_t model; std::vector<std::array<float, 3>> points; };
// the outermost points of each part's model, in its own axes (the hammer left out)
const std::vector<Part>& parts()
{
    static const std::vector<Part> k = {
        {0x14C8, {{{-0.18f, -0.47f, -0.24f}}, {{-0.18f, -0.47f, 0.03f}}, {{-0.13f, 0.35f, -0.29f}}, {{-0.13f, 0.35f, 0.16f}}, {{0.37f, -0.55f, -0.45f}}, {{0.62f, -0.75f, -0.19f}}, {{0.67f, -0.53f, 0.28f}}, {{1.63f, 0.73f, -0.54f}}, {{1.34f, 0.78f, 0.47f}}, {{1.34f, 0.78f, -0.54f}}, {{1.07f, 0.83f, 0.29f}}, {{1.65f, -0.40f, -0.10f}}, {{1.66f, -0.17f, 0.07f}}, {{1.63f, 0.73f, 0.47f}}}},
        {0x14C9, {{{-0.18f, -0.47f, -0.09f}}, {{-0.18f, -0.47f, 0.18f}}, {{-0.13f, 0.36f, -0.22f}}, {{-0.13f, 0.36f, 0.23f}}, {{0.67f, -0.52f, -0.34f}}, {{0.62f, -0.74f, 0.13f}}, {{0.37f, -0.54f, 0.39f}}, {{1.34f, 0.79f, -0.53f}}, {{1.34f, 0.79f, 0.48f}}, {{1.07f, 0.84f, -0.35f}}, {{1.65f, -0.40f, -0.04f}}, {{1.63f, 0.74f, -0.53f}}, {{1.66f, -0.16f, 0.12f}}, {{1.63f, 0.74f, 0.48f}}}},
        {0x14CA, {{{-0.37f, -0.33f, -1.47f}}, {{-0.59f, -0.43f, -0.53f}}, {{-0.24f, -0.38f, 0.04f}}, {{-0.48f, 0.12f, -1.52f}}, {{-0.74f, 0.17f, -1.08f}}, {{-0.36f, 0.14f, 0.04f}}, {{-0.60f, 0.43f, -0.53f}}, {{-0.24f, 0.38f, 0.04f}}, {{-0.02f, -0.51f, -1.50f}}, {{-0.01f, -0.76f, -0.70f}}, {{0.17f, -0.58f, 0.12f}}, {{-0.02f, -0.18f, -1.64f}}, {{1.07f, 0.11f, 0.42f}}, {{-0.02f, 0.51f, -1.50f}}, {{-0.02f, 0.76f, -0.93f}}, {{0.17f, 0.58f, 0.12f}}, {{1.14f, -0.71f, -0.90f}}, {{1.17f, -0.70f, -0.56f}}, {{0.86f, -0.11f, -1.53f}}, {{1.42f, -0.25f, -0.55f}}, {{1.14f, 0.72f, -0.90f}}, {{1.17f, 0.70f, -0.56f}}}},
        {0x14CB, {{{-0.17f, -0.32f, -0.55f}}, {{-0.10f, -0.53f, -0.08f}}, {{-0.17f, -0.32f, 0.39f}}, {{-0.34f, 0.17f, -0.55f}}, {{-0.45f, 0.47f, -0.08f}}, {{-0.35f, 0.19f, 0.36f}}, {{1.72f, -0.60f, -0.73f}}, {{1.50f, -0.90f, -0.08f}}, {{1.47f, -0.60f, 0.69f}}, {{1.84f, 0.22f, -0.73f}}, {{2.01f, 0.62f, 0.01f}}, {{1.59f, 0.22f, 0.69f}}, {{5.25f, -0.26f, -0.35f}}, {{5.25f, -0.41f, -0.08f}}, {{5.25f, -0.26f, 0.18f}}, {{5.25f, 0.15f, 0.18f}}, {{5.25f, 0.13f, -0.35f}}, {{5.25f, 0.33f, -0.08f}}}},
        {0x14CC, {{{-0.17f, -0.32f, -0.45f}}, {{-0.10f, -0.53f, 0.02f}}, {{-0.17f, -0.32f, 0.49f}}, {{-0.35f, 0.19f, -0.42f}}, {{-0.45f, 0.47f, 0.02f}}, {{-0.34f, 0.17f, 0.49f}}, {{1.47f, -0.59f, -0.75f}}, {{1.50f, -0.90f, 0.02f}}, {{1.72f, -0.59f, 0.68f}}, {{1.59f, 0.22f, -0.75f}}, {{1.84f, 0.22f, 0.68f}}, {{2.01f, 0.62f, -0.07f}}, {{5.25f, -0.26f, -0.24f}}, {{5.25f, -0.41f, 0.02f}}, {{5.25f, -0.26f, 0.29f}}, {{5.25f, 0.15f, -0.24f}}, {{5.25f, 0.33f, 0.02f}}, {{5.25f, 0.14f, 0.29f}}}},
        {0x14CD, {{{0.01f, -0.56f, -0.21f}}, {{-0.20f, -0.38f, 0.09f}}, {{0.40f, -0.78f, 0.40f}}, {{-0.30f, -0.03f, -0.19f}}, {{-0.30f, -0.03f, 0.15f}}, {{-0.10f, -0.08f, 0.35f}}, {{-0.17f, 0.26f, -0.16f}}, {{-0.17f, 0.26f, 0.11f}}, {{0.03f, 0.36f, 0.23f}}, {{0.66f, -0.82f, -0.27f}}, {{0.96f, -0.14f, -0.39f}}, {{0.16f, -0.13f, 0.56f}}, {{0.72f, 0.46f, -0.28f}}, {{0.47f, 0.46f, 0.35f}}, {{2.91f, -0.42f, -0.19f}}, {{2.91f, -0.42f, 0.27f}}, {{2.94f, -0.02f, -0.24f}}, {{2.94f, -0.02f, 0.38f}}, {{2.63f, 0.33f, -0.19f}}}},
        {0x14CE, {{{0.39f, -0.78f, -0.37f}}, {{-0.20f, -0.37f, 0.18f}}, {{0.01f, -0.56f, 0.25f}}, {{-0.10f, -0.08f, -0.32f}}, {{-0.30f, -0.03f, 0.22f}}, {{0.04f, 0.36f, -0.20f}}, {{-0.16f, 0.26f, 0.20f}}, {{0.65f, -0.83f, 0.31f}}, {{0.16f, -0.14f, -0.52f}}, {{0.96f, -0.15f, 0.42f}}, {{0.48f, 0.45f, -0.31f}}, {{0.73f, 0.45f, 0.31f}}, {{2.90f, -0.46f, -0.23f}}, {{2.90f, -0.46f, 0.22f}}, {{2.94f, -0.07f, -0.34f}}, {{2.94f, -0.07f, 0.28f}}, {{2.63f, 0.29f, -0.20f}}}},
        {0x14CF, {{{-0.13f, -0.24f, -0.72f}}, {{-0.13f, -0.44f, 0.46f}}, {{-0.13f, -0.24f, 0.72f}}, {{-0.13f, 0.07f, -0.84f}}, {{-0.13f, 0.07f, 0.84f}}, {{-0.13f, 0.53f, -0.70f}}, {{-0.13f, 0.60f, -0.28f}}, {{-0.13f, 0.53f, 0.70f}}, {{1.48f, -0.68f, -1.27f}}, {{1.38f, -1.21f, 0.73f}}, {{1.48f, -0.68f, 1.27f}}, {{1.54f, 0.06f, -1.48f}}, {{1.54f, 0.06f, 1.48f}}, {{1.64f, 0.66f, -1.29f}}, {{1.33f, 0.82f, -0.59f}}, {{1.64f, 0.66f, 1.29f}}, {{2.24f, -0.86f, -0.62f}}, {{2.24f, -0.86f, 0.62f}}, {{2.01f, 0.06f, -1.33f}}, {{2.77f, 0.06f, -0.28f}}, {{2.01f, 0.06f, 1.33f}}, {{2.03f, 0.48f, -1.19f}}, {{2.68f, 0.52f, -0.28f}}, {{2.03f, 0.48f, 1.19f}}}},
        {0x14D0, {{{-0.43f, -1.10f, -0.02f}}, {{-1.55f, -0.50f, 0.65f}}, {{-0.42f, 0.76f, -0.02f}}, {{-1.54f, 0.21f, 0.65f}}, {{1.55f, -0.68f, -0.85f}}, {{1.11f, -1.26f, 0.05f}}, {{1.22f, -0.69f, 0.78f}}, {{0.52f, 0.46f, -0.89f}}, {{1.23f, 0.27f, 0.78f}}, {{1.73f, 0.78f, 0.10f}}, {{3.69f, -0.22f, -0.45f}}, {{3.59f, -0.53f, 0.05f}}, {{3.69f, -0.29f, 0.39f}}, {{3.85f, 0.32f, -0.45f}}, {{3.90f, 0.49f, 0.05f}}, {{3.83f, 0.23f, 0.39f}}}},
        {0x14D1, {{{-1.55f, -0.50f, -0.70f}}, {{-0.43f, -1.10f, -0.03f}}, {{-1.55f, 0.21f, -0.70f}}, {{-0.42f, 0.76f, -0.03f}}, {{1.22f, -0.69f, -0.84f}}, {{1.11f, -1.26f, -0.10f}}, {{1.55f, -0.68f, 0.80f}}, {{1.23f, 0.27f, -0.84f}}, {{0.52f, 0.46f, 0.84f}}, {{1.73f, 0.78f, -0.15f}}, {{3.69f, -0.28f, -0.45f}}, {{3.59f, -0.52f, -0.10f}}, {{3.69f, -0.22f, 0.40f}}, {{3.83f, 0.23f, -0.45f}}, {{3.90f, 0.49f, -0.10f}}, {{3.85f, 0.32f, 0.40f}}}},
        {0x14D2, {{{1.21f, -1.47f, -1.19f}}, {{0.00f, -0.75f, 0.30f}}, {{1.21f, -1.47f, 1.19f}}, {{-0.01f, 0.02f, -1.03f}}, {{-0.01f, 0.57f, 0.32f}}, {{-0.01f, 0.02f, 1.03f}}, {{-0.01f, 0.41f, -0.81f}}, {{-0.01f, 0.41f, 0.81f}}, {{1.53f, -1.73f, -1.06f}}, {{1.54f, -1.83f, -0.58f}}, {{1.53f, -1.73f, 1.06f}}, {{1.43f, 0.02f, -1.56f}}, {{1.43f, 0.02f, 1.56f}}, {{1.53f, 0.73f, -1.21f}}, {{1.67f, 1.03f, -0.47f}}, {{1.53f, 0.73f, 1.21f}}, {{4.08f, -0.48f, -0.22f}}, {{4.08f, -0.48f, 0.22f}}, {{4.09f, -0.12f, -0.40f}}, {{4.09f, -0.12f, 0.40f}}, {{3.92f, 0.32f, -0.25f}}, {{3.92f, 0.32f, 0.25f}}}},
        {0x14D3, {{{-0.15f, -0.20f, -0.25f}}, {{-0.15f, -0.27f, 0.01f}}, {{-0.15f, -0.02f, 0.28f}}, {{-0.15f, 0.17f, -0.23f}}, {{0.33f, 0.31f, 0.50f}}, {{0.24f, -0.24f, -0.38f}}, {{0.80f, -0.36f, 0.25f}}, {{0.60f, -0.33f, 0.44f}}, {{0.72f, -0.18f, -0.41f}}, {{1.15f, 0.29f, 0.76f}}, {{1.05f, 0.40f, -0.32f}}, {{1.17f, 0.63f, 0.16f}}, {{1.07f, -0.09f, -0.36f}}, {{1.23f, -0.21f, 0.25f}}, {{1.62f, 0.33f, 0.28f}}}},
        {0x14D4, {{{-0.11f, -0.34f, -0.19f}}, {{-0.11f, -0.34f, 0.25f}}, {{-0.15f, -0.07f, -0.23f}}, {{-0.15f, -0.07f, 0.29f}}, {{0.57f, -0.58f, -0.47f}}, {{0.55f, -0.58f, 0.41f}}, {{0.57f, -0.08f, -0.57f}}, {{0.55f, -0.08f, 0.50f}}, {{0.57f, 0.42f, -0.44f}}, {{0.55f, 0.42f, 0.45f}}, {{0.99f, -0.45f, -0.44f}}, {{0.95f, -0.45f, 0.41f}}, {{1.18f, -0.08f, -0.49f}}, {{1.13f, -0.08f, 0.46f}}, {{0.98f, 0.37f, -0.39f}}, {{0.93f, 0.37f, 0.43f}}}},
        {0x14D5, {{{-0.50f, 0.09f, -0.34f}}, {{-0.50f, 0.09f, 0.36f}}, {{-0.33f, 0.50f, -0.30f}}, {{-0.33f, 0.50f, 0.31f}}, {{0.07f, -0.02f, -0.47f}}, {{0.07f, -0.02f, 0.54f}}, {{-0.22f, 0.04f, 0.54f}}, {{0.08f, 0.48f, -0.38f}}, {{0.08f, 0.72f, -0.13f}}, {{0.08f, 0.48f, 0.43f}}}},
        {0x14D6, {{{-0.50f, 0.09f, -0.36f}}, {{-0.50f, 0.09f, 0.34f}}, {{-0.33f, 0.50f, -0.31f}}, {{-0.33f, 0.50f, 0.30f}}, {{0.07f, -0.02f, -0.54f}}, {{0.07f, -0.02f, 0.47f}}, {{-0.22f, 0.04f, -0.54f}}, {{-0.22f, 0.04f, 0.47f}}, {{0.08f, 0.48f, -0.43f}}, {{0.08f, 0.72f, 0.13f}}, {{0.08f, 0.48f, 0.38f}}}},
        {0x14D7, {{{-0.36f, -0.43f, -0.08f}}, {{-0.37f, -0.43f, 0.18f}}, {{-0.19f, -0.02f, 0.41f}}, {{-0.18f, -0.02f, -0.24f}}, {{0.82f, -0.61f, -0.15f}}, {{0.82f, -0.61f, 0.27f}}, {{1.04f, -0.04f, -0.35f}}, {{1.04f, -0.04f, 0.57f}}, {{1.05f, 0.27f, -0.22f}}, {{1.10f, 0.27f, 0.44f}}, {{3.18f, -0.30f, -0.14f}}, {{3.18f, -0.30f, 0.12f}}, {{3.19f, 0.15f, -0.15f}}, {{3.18f, -0.08f, 0.26f}}}},
        {0x14D8, {{{-0.37f, -0.47f, -0.15f}}, {{-0.36f, -0.47f, 0.12f}}, {{-0.19f, -0.07f, -0.37f}}, {{-0.18f, -0.07f, 0.28f}}, {{0.81f, -0.66f, -0.23f}}, {{0.81f, -0.66f, 0.18f}}, {{1.03f, -0.09f, -0.53f}}, {{1.03f, -0.09f, 0.38f}}, {{1.10f, 0.23f, -0.40f}}, {{1.05f, 0.23f, 0.26f}}, {{3.18f, -0.35f, -0.08f}}, {{3.18f, -0.35f, 0.18f}}, {{3.18f, -0.13f, -0.23f}}, {{3.19f, 0.09f, 0.19f}}}},
    };
    return k;
}

float ease(float t) { t = std::clamp(t, 0.0f, 1.0f); return t * t * (3 - 2 * t); }
float dot(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
void unit(float* a)
{
    const float n = std::sqrt(std::max(dot(a, a), 1e-12f));
    for (int i = 0; i < 3; ++i) a[i] /= n;
}
void at(const float* m, const float* p, float* o)
{
    for (int i = 0; i < 3; ++i) o[i] = m[i] * p[0] + m[3 + i] * p[1] + m[6 + i] * p[2] + m[9 + i];
}

struct Matrix { float m[12]; };
struct Fall {
    float floor = 0, frame = 0;
    bool floorKnown = false;
    std::map<uint32_t, Matrix> was, now;   // her parts by model, in the world: as the game draws them, as they are drawn
};

// a turn about `pivot`: the unit axis n, its angle
void turnAbout(float* m, const float* pivot, const float* n, float angle)
{
    const float c = std::cos(angle), s = std::sin(angle);
    const auto turn = [&](float* v) {
        const float k = dot(n, v) * (1 - c), x[3] = {n[1] * v[2] - n[2] * v[1], n[2] * v[0] - n[0] * v[2], n[0] * v[1] - n[1] * v[0]};
        for (int i = 0; i < 3; ++i) v[i] = v[i] * c + x[i] * s + n[i] * k;
    };
    float t[3] = {m[9] - pivot[0], m[10] - pivot[1], m[11] - pivot[2]};
    turn(m), turn(m + 3), turn(m + 6), turn(t);
    for (int i = 0; i < 3; ++i) m[9 + i] = pivot[i] + t[i];
}

// the lowest point of a part; false: not drawn
bool lowest(const Fall& f, uint32_t model, float* o)
{
    const auto it = f.now.find(model);
    if (it == f.now.end()) return false;
    o[1] = 1e9f;
    for (const Part& p : parts())
        if (p.model == model)
            for (const auto& q : p.points) {
                float w[3];
                at(it->second.m, q.data(), w);
                if (w[1] < o[1]) std::copy(w, w + 3, o);
            }
    return o[1] < 1e8f;
}

// a limb out of the floor: the parts from `first` on turned up about their joint, no more than they are in it
void raiseLimb(Fall& f, const Limb& l, int first, bool whole, float w)
{
    const auto joint = f.now.find(l.part[first]);
    if (joint == f.now.end()) return;
    const float pivot[3] = {joint->second.m[9], joint->second.m[10], joint->second.m[11]};
    for (int step = 0; step < 12; ++step) {
        float worst[3] = {0, 1e9f, 0};
        for (int k = first; k < (whole ? 4 : first + 1); ++k) {   // (whole: all from that joint on, else its part by itself)
            float o[3];
            if (l.part[k] && lowest(f, l.part[k], o) && o[1] < worst[1]) std::copy(o, o + 3, worst);
        }
        const float in = (f.floor - (l.leg ? kLieIn : kLimbIn) - worst[1]) * w;
        if (in < 0.03f) return;
        float r[3] = {worst[0] - pivot[0], 0, worst[2] - pivot[2]}, reach = std::sqrt(dot(r, r));
        if (reach < 0.5f) {   // (straight under its joint: out, away from her)
            const float* c = f.now[kChest].m + 9;
            r[0] = pivot[0] - c[0], r[2] = pivot[2] - c[2], reach = std::max(std::sqrt(dot(r, r)), 0.01f);
            for (float& v : r) v *= 0.5f / reach;
            reach = 0.5f;
        }
        const float n[3] = {-r[2] / reach, 0, r[0] / reach};   // (r x up)
        const float angle = std::min(in / reach, 0.2f) * (l.leg ? ease((reach - 1.0f) / 2.0f) : 1.0f);   // (a knee itself in the ground: no turn)
        for (int k = first; k < 4; ++k)
            if (const auto p = f.now.find(l.part[k]); p != f.now.end()) turnAbout(p->second.m, pivot, n, angle);
        w = 1.0f;
    }
}

// a limb held in the air let down on the floor about the joint at `first`, `w` of the way
void restLimb(Fall& f, const Limb& l, int first, float w)
{
    const auto joint = f.now.find(l.part[first]), end = f.now.find(l.part[2]);
    if (joint == f.now.end() || end == f.now.end()) return;
    const float pivot[3] = {joint->second.m[9], joint->second.m[10], joint->second.m[11]};
    const float r[3] = {end->second.m[9] - pivot[0], 0, end->second.m[11] - pivot[2]}, reach = std::sqrt(dot(r, r));
    if (reach < 1.0f) return;   // (straight over its joint: it stays; from there the more the farther out it is)
    w *= ease((reach - 1.0f) / 4.0f);
    const float n[3] = {-r[2] / reach, 0, r[0] / reach};
    Fall trial = f;
    float down = 0;
    for (int step = 0; step < 16 && down < 1.1f; ++step) {
        float low = 1e9f, o[3];
        for (int k = l.leg ? first + 1 : first; k < 4; ++k)   // (a thigh's own end by the hip does not come nearer: it held the leg up one frame, not the next)
            if (l.part[k] && lowest(trial, l.part[k], o)) low = std::min(low, o[1]);
        const float gap = low - (f.floor - kLimbIn);
        if (gap < 0.05f) break;
        const float angle = std::min(gap / reach, 0.12f);
        for (int k = first; k < 4; ++k)
            if (const auto p = trial.now.find(l.part[k]); p != trial.now.end()) turnAbout(p->second.m, pivot, n, -angle);
        down += angle;
    }
    for (int k = first; k < 4; ++k)
        if (const auto p = f.now.find(l.part[k]); p != f.now.end()) turnAbout(p->second.m, pivot, n, -down * w);
}

// the hand (world space) turned about its grip until the hammer lies: its head on the floor, pointing away from her
void layHammer(float* m, const float* chest, float floor, float w)
{
    float grip[3], head[3], a[3], out[3];
    at(m, kGrip, grip), at(m, kMallet, head);
    for (int i = 0; i < 3; ++i) a[i] = head[i] - grip[i];
    const float length = std::sqrt(dot(a, a));
    unit(a);
    float side[3] = {grip[0] - chest[0], 0, grip[2] - chest[2]};
    unit(side);
    const float along[3] = {a[0], 0, a[2]};
    for (int i = 0; i < 3; ++i) out[i] = side[i] * 1.2f + along[i];
    out[1] = 0;
    if (dot(out, out) < 0.05f) std::copy(side, side + 3, out);
    unit(out);
    const float down = std::clamp((grip[1] - floor - kHeadHalf) / length, -0.3f, 1.0f), flat = std::sqrt(std::max(0.0f, 1 - down * down));
    const float want[3] = {out[0] * flat, -down, out[2] * flat};
    // the turn from a to want, `w` of it, about their common normal
    float n[3] = {a[1] * want[2] - a[2] * want[1], a[2] * want[0] - a[0] * want[2], a[0] * want[1] - a[1] * want[0]};
    const float angle = std::atan2(std::sqrt(dot(n, n)), dot(a, want)) * w;
    if (dot(n, n) < 1e-8f) n[0] = 0, n[1] = 1, n[2] = 0;
    unit(n);
    turnAbout(m, grip, n, angle);
}
} // namespace

namespace {
SyndyFallSeen gSeen;
// a foot's ups in a fall on her back (syndy_legs.h): one lift as she lands, a second is the spasm
struct FootUps {
    float turn = 0;   // the lowest since it went down, the highest since it went up
    bool up = false;
    int count = 0;
    float last = 0;
    void see(float h)
    {
        constexpr float kLeast = 0.4f;
        if (up ? h > turn : h < turn) turn = h;
        else if (up && h < turn - kLeast) up = false, turn = h;
        else if (!up && h > turn + kLeast) up = true, turn = h, ++count;
    }
};
void footUps(uint32_t body, int motion, float frame, const float height[2])
{
    struct Seen { float frame = 1e9f; FootUps foot[2]; };
    static std::map<uint32_t, Seen> seen;
    Seen& s = seen[body];
    const bool fresh = frame <= s.frame && !(frame == s.frame);
    for (int k = 0; k < 2; ++k) {
        if (!fresh && frame == s.frame + 1) gSeen.jump = std::max(gSeen.jump, std::fabs(height[k] - s.foot[k].last));
        if (fresh || !legCalm(motion) || frame < float(legCalm(motion)->from)) s.foot[k] = {height[k]};
        else s.foot[k].see(height[k]), gSeen.kicks = std::max(gSeen.kicks, s.foot[k].count);
        s.foot[k].last = height[k];
    }
    s.frame = frame;
}
}
const SyndyFallSeen& syndyFallSeen() { return gSeen; }

void syndyFallFrame(Runtime& rt)
{
    static const char* const mutant = survivalEnv("MUTANT");   // (testing: syndyfloat, the falls as the game has them)
    static const bool off = mutant && std::strstr(mutant, "syndyfloat");
    std::map<uint32_t, Fall> falls;
    for (const DrawModel& d : rt.drawList) {
        if (d.body == 0 || !rt.mem.mapped(d.body + 0xF4) || rt.mem.at<int16_t>(d.body + 0xCC) != kSyndy) continue;
        if (!falls.count(d.body)) {
            if (!creatureDying(rt, d.body)) continue;
            falls[d.body].frame = float(rt.mem.at<int16_t>(d.body + 0xF4));
        }
        Fall& f = falls[d.body];
        if (d.shadow) {
            if (!f.floorKnown) f.floor = d.shadowFloor, f.floorKnown = true;
            continue;
        }
        Matrix m;
        std::copy(d.m, d.m + 12, m.m);
        matToWorld(rt.camera, m.m);
        f.was.emplace(d.model, m);
    }
    static const bool trace = std::getenv("HOTD_SYNDY_FALL_TRACE") != nullptr;   // (testing: how far off the floor she is drawn)
    for (auto& [body, f] : falls) {
        const auto chest = f.was.find(kChest);
        if (!f.floorKnown || chest == f.was.end()) continue;
        f.now = f.was;
        const float settle = off ? 0.0f : ease(f.frame / kSettle), lay = off ? 0.0f : ease((f.frame - kHammerFrom) / (kHammerTo - kHammerFrom));
        // the floor under her: on her legs by all but her arms, lying by her trunk alone
        float legs = 1e9f, knees = 1e9f, trunk = 1e9f, o[3];   // (knees: her thighs and shins)
        for (const Part& p : parts()) {
            const bool body3 = p.model == kChest || p.model == kHead || p.model == kHips;
            bool arm = false;
            for (const Limb& l : kLimbs)
                for (const uint32_t q : l.part) arm = arm || (!l.leg && q == p.model);
            if (arm || !lowest(f, p.model, o)) continue;
            legs = std::min(legs, o[1]);
            for (const Limb& l : kLimbs)
                if (l.leg && (p.model == l.part[0] || p.model == l.part[1])) knees = std::min(knees, o[1]);
            if (body3) trunk = std::min(trunk, o[1]);
        }
        // (by her trunk against her knees, not its height, and no lower than her knees let her: as she fell back off her knees
        // she was pulled down before her back was, her folded legs went into the floor and jumped out of it from frame to
        // frame: user 2026-12-29, "1 and 2 has her legs spasm")
        const float up = ease((trunk - knees - kLiesUnder) / (kStandsOver - kLiesUnder));
        const float low = up * legs + (1 - up) * (std::min(trunk, knees) + kLieIn), move = std::clamp(f.floor - low, -kDownMost, kUpMost) * settle;
        for (auto& [model, m] : f.now) m.m[10] += move;
        if (!off)
            for (const Limb& l : kLimbs) {   // (a leg from the knee down only: a thigh's turn throws the foot about)
                if (!l.leg) raiseLimb(f, l, 0, false, settle);
                raiseLimb(f, l, 1, true, settle);
                if (!l.leg) raiseLimb(f, l, 0, true, settle);
            }
        if (const float rest = off ? 0.0f : (1 - up) * ease((f.frame - kRestFrom) / (kRestTo - kRestFrom)); rest > 0)
            for (const Limb& l : kLimbs) {
                restLimb(f, l, 0, rest);
                if (!l.leg) restLimb(f, l, 1, rest);
            }
        if (const auto h = f.now.find(kHammerHand); h != f.now.end() && lay > 0) layHammer(h->second.m, f.now[kChest].m + 9, f.floor, lay);
        float in = 1e9f;
        for (const Part& p : parts())
            if (lowest(f, p.model, o)) in = std::min(in, o[1]);
        if (f.frame > kSettle) {
            gSeen.in = std::max(gSeen.in, f.floor - kLieIn - in);
            if (up <= 0.0f) gSeen.over = std::max(gSeen.over, std::fabs(trunk + move + kLieIn - f.floor)), ++gSeen.frames;
        }
        if (const auto a = f.now.find(0x14C8), b = f.now.find(0x14C9); a != f.now.end() && b != f.now.end()) {
            const float feet[2] = {a->second.m[10] - f.floor, b->second.m[10] - f.floor};
            footUps(body, rt.mem.at<int16_t>(body + 0xD0), f.frame, feet);
            if (trace) std::printf("syndyfeet %llu %.2f %.2f\n", (unsigned long long)rt.frameCount, feet[0], feet[1]);
        }
        if (trace)
            std::printf("syndyfall %llu body %X motion %d frame %.0f trunk %.2f -> %.2f lowest %.2f\n", (unsigned long long)rt.frameCount, body,
                        int(rt.mem.at<int16_t>(body + 0xD0)), f.frame, trunk - f.floor, trunk + move - f.floor, in - f.floor);
        // the draws: each part's, and its shadow's, moved as the part was
        std::map<uint32_t, uint32_t> modelOf;   // body part -> its model
        for (const DrawModel& d : rt.drawList)
            if (d.body == body && !d.shadow) modelOf.emplace(d.part, d.model);
        const auto follow = [&](float* m, uint32_t model) {
            matToWorld(rt.camera, m);
            const auto a = f.was.find(model);
            if (a == f.was.end()) {
                m[10] += move;
            } else {
                const float *p = a->second.m, *q = f.now[model].m;
                const float k = 1.0f / std::max(dot(p, p), 1e-9f);   // (its size: the axes are as long as each other)
                float out[12];
                for (int c = 0; c < 4; ++c) {
                    const float v[3] = {m[3 * c] - (c == 3 ? p[9] : 0), m[3 * c + 1] - (c == 3 ? p[10] : 0), m[3 * c + 2] - (c == 3 ? p[11] : 0)};
                    const float l[3] = {dot(p, v) * k, dot(p + 3, v) * k, dot(p + 6, v) * k};
                    for (int i = 0; i < 3; ++i) out[3 * c + i] = q[i] * l[0] + q[3 + i] * l[1] + q[6 + i] * l[2] + (c == 3 ? q[9 + i] : 0);
                }
                std::copy(out, out + 12, m);
            }
            matToCamera(rt.camera, m);
        };
        for (DrawModel& d : rt.drawList)
            if (d.body == body) follow(d.m, d.shadow ? modelOf[d.part] : d.model);
        for (Runtime::SkinDraw& s : rt.skinDraws)
            if (s.body == body) follow(s.a, kChest), follow(s.b, kHips);
    }
}

} // namespace hotd::game
