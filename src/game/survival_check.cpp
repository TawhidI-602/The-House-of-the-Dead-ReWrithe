// The special rounds' checker (game/survival_check.h): testing only, it reads the game and never writes it
#include "game/survival_check.h"

#include "game/lang.h"
#include "game/runtime.h"
#include "game/stage_walls.h"
#include "game/survival.h"
#include "game/survival_walkers.h"
#include "game/weapons.h"
#include "game/cut_fall.h"
#include "game/cut_flinch.h"
#include "game/cut_gore.h"
#include "game/syndy_arms.h"
#include "game/syndy_fall.h"

#include <algorithm>
#include <cmath>
#include <array>
#include <map>
#include <cstdio>
#include <string>
#include <vector>

namespace hotd::game {

using F = A::F;

SurvivalPicture survivalPicture(const Runtime& rt, uint32_t task)
{
    SurvivalPicture p;
    for (const DrawModel& d : rt.drawList) {
        if (d.task != task || d.shadow)
            continue;
        ++p.all;
        const float* v = rt.camera;
        const float c[3] = {d.m[9] - v[9], d.m[10] - v[10], d.m[11] - v[11]};
        for (int k = 0; k < 3; ++k)
            p.mid[k] += v[3 * k] * c[0] + v[3 * k + 1] * c[1] + v[3 * k + 2] * c[2];
        if (d.m[11] <= 1.0f)
            continue;
        const float x = d.m[9] * rt.focal / d.m[11], y = d.m[10] * rt.focal / d.m[11];
        p.lo = std::min(p.lo, y), p.hi = std::max(p.hi, y), p.wide = std::max(p.wide, std::abs(x));
        p.left = std::min(p.left, x), p.right = std::max(p.right, x);
        p.in += std::abs(x) <= 248.0f && std::abs(y) <= 192.0f ? 1 : 0;
    }
    for (int k = 0; k < 3 && p.all; ++k)
        p.mid[k] /= float(p.all);
    return p;
}

namespace {

// each kind by the creature types it is made of: the round's name is judged against what really came, not against
// the director's own idea of it
struct Kind {
    const char* key;
    const char* banner;
    int types[3];
};
constexpr Kind kKinds[] = {
    {"dogs", "DOG ROUND", {0, 8, -1}},        {"slugs", "SLUG ROUND", {6, -1, -1}},   {"monkeys", "LITTLE CREATURES ROUND", {1, 38, -1}},
    {"bats", "BAT ROUND", {68, -1, -1}},      {"axes", "AXE ROUND", {29, -1, -1}},    {"harris", "HARRIS ROUND", {47, 71, 77}},
    {"falling", "FALLING EBITAN ROUND", {4, -1, -1}},
};

const Kind* kindOf(int type)
{
    for (const Kind& k : kKinds)
        for (const int t : k.types)
            if (t == type)
                return &k;
    return nullptr;
}

constexpr int kStuckFrames = 3600;    // this long (60 s) with no creature made, hit or killed: the round has stalled
constexpr int kHoldSwing = 1500;    // Harris is not shot before the round's first throw, this long at most
constexpr int kHoldFall = 300;      // a falling one is not shot before it has hung, let go and landed
constexpr float kAir = 6.0f;           // a walker this far over the floor is in the air
constexpr int kPlaceFrames = 120;     // Harris standing at his place this long without swinging has lost his turn to it

// the distance from point p to the triangle at t (its three corners)
float toTriangle(const float p[3], const float* t)
{
    auto sub = [](const float* a, const float* b, float* o) { o[0] = a[0] - b[0], o[1] = a[1] - b[1], o[2] = a[2] - b[2]; };
    auto dot = [](const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    float ab[3], ac[3], ap[3], q[3];
    sub(t + 3, t, ab), sub(t + 6, t, ac), sub(p, t, ap);
    const float d00 = dot(ab, ab), d01 = dot(ab, ac), d11 = dot(ac, ac), d20 = dot(ap, ab), d21 = dot(ap, ac);
    const float den = d00 * d11 - d01 * d01;
    float v = den != 0 ? (d11 * d20 - d01 * d21) / den : 0, u = den != 0 ? (d00 * d21 - d01 * d20) / den : 0;
    if (v >= 0 && u >= 0 && v + u <= 1) {
        for (int i = 0; i < 3; ++i)
            q[i] = p[i] - (t[i] + v * ab[i] + u * ac[i]);
        return std::sqrt(dot(q, q));
    }
    float best = 1e9f;
    for (int e = 0; e < 3; ++e) {
        const float* a = t + 3 * e;
        const float* b = t + 3 * ((e + 1) % 3);
        float d[3], w[3];
        sub(b, a, d), sub(p, a, w);
        const float dd = dot(d, d), k = dd > 0 ? std::clamp(dot(w, d) / dd, 0.0f, 1.0f) : 0.0f;
        for (int i = 0; i < 3; ++i)
            q[i] = w[i] - k * d[i];
        best = std::min(best, std::sqrt(dot(q, q)));
    }
    return best;
}

// how far the stage is from a hanging creature's drawn parts (their origins, taken back from the camera's space to the
// world's; the meshes reach a little past them): the nearest triangle of the room (near), the least room between a part
// and whatever is over the creature there (above; under 0: the part is through it) and the highest part over the floor
void roomAround(const Runtime& rt, uint32_t task, float& near, float& above, float& top)
{
    static StageWalls stage;
    const RagdollWalls* walls = stage.get(rt);
    const float* v = rt.camera;
    for (const DrawModel& d : rt.drawList) {
        if (!walls || d.task != task || d.shadow)
            continue;
        const float c[3] = {d.m[9] - v[9], d.m[10] - v[10], d.m[11] - v[11]};
        const float p[3] = {v[0] * c[0] + v[1] * c[1] + v[2] * c[2], v[3] * c[0] + v[4] * c[1] + v[5] * c[2],
                            v[6] * c[0] + v[7] * c[1] + v[8] * c[2]};
        const float origin = rt.mem.at<port::a::Enemy>(task).pos[1];
        top = std::max(top, p[1] - rt.mem.f32(A::G::floor_y));
        for (const int k : walls->active) {   // (the room now drawn)
            const RagdollWalls::Obj& o = walls->objs[size_t(k)];
            if (p[0] < o.lo[0] - 40 || p[0] > o.hi[0] + 40 || p[2] < o.lo[2] - 40 || p[2] > o.hi[2] + 40)
                continue;
            for (const std::vector<float>* list : {&o.tris, &o.floors})
                for (size_t i = 0; i + 12 <= list->size(); i += 12) {
                    const float* t = &(*list)[i];
                    near = std::min(near, toTriangle(p, t));
                    // straight up from p: inside the triangle seen from above, at its height there
                    const float x1 = t[3] - t[0], z1 = t[5] - t[2], x2 = t[6] - t[0], z2 = t[8] - t[2], den = x1 * z2 - x2 * z1;
                    if (std::abs(den) < 1e-4f)
                        continue;
                    const float a = ((p[0] - t[0]) * z2 - x2 * (p[2] - t[2])) / den, b = (x1 * (p[2] - t[2]) - (p[0] - t[0]) * z1) / den;
                    if (a < 0 || b < 0 || a + b > 1)
                        continue;
                    const float y = t[1] + a * (t[4] - t[1]) + b * (t[7] - t[1]);
                    if (y > origin)
                        above = std::min(above, y - p[1]);
                }
        }
    }
}

// how each kind comes (user 2026-12-24: far ahead, in view, with time to answer), checked when the shooter holds fire:
// the nearest one as it appears (units), the widest off the arena's middle way (degrees), the least share of its frames on
// the picture (%), the least frames from the first one to the first life lost
struct Arrive {
    const char* key;
    float nearest, widest, shown;
    int warn;
};
constexpr Arrive kArrive[] = {
    {"dogs", 120, 35, 45, 200},  {"slugs", 75, 35, 85, 160}, {"monkeys", 90, 60, 40, 130}, {"bats", 120, 25, 80, 110},
    {"axes", 85, 35, 60, 110},   {"harris", 90, 60, 80, 300}, {"falling", 15, 35, 80, 55},
};   // (falling: 300 until 2026-12-27, when they hung first; the user: they fall at once, about 1 s to answer)
// the falling ones come from overhead, as the story's (user 2026-12-25; Chapter 2 events 2 / 14: they appear 25-39 units
// away, the camera 50-80 degrees up as they let go; under the dining hall's ceiling less steep)
constexpr float kFallFarthest = 40.0f, kFallLeastPitch = 40.0f;
constexpr float kFallUp = 45.0f, kFallFloor = 5.0f;   // (the camera counts as up from here; "at the floor" under this)
constexpr long long kFallGapLeast = 60;   // (between two groups)
constexpr int kFallAtOnce = 3;      // (they fall in twos and threes: user 2026-12-27, before then one at a time)
constexpr int kFallStill = 5;       // (a falling one is seen this many frames at most before it falls)
constexpr float kAxeTurn = 5.0f;     // (the axe round's camera: degrees it may turn once settled)
constexpr float kMurrerTurn = 25.0f;   // (the slug round's, over the Murrers' leaps: 19 at most measured; 54 with no look point)
constexpr float kReach = 32.0f;      // (a little creature this near the camera can bite: they bite within 25)
constexpr int kSeenBefore = 45, kOffReach = 30;   // (.. it was on the picture 3/4 s before that; beside while there: 1/2 s at most)
constexpr float kBesideAngle = 30.0f;   // (degrees off the camera's heading: the picture reaches 27)

struct Watch {
    bool on = false;
    int wave = 0;
    std::string banner;
    const Kind* kind = nullptr;
    bool mixed = false;
    int refillsBefore = 0;
    long long state = 0;              // the creatures made and every live one's hit points (a change: progress)
    uint64_t movedAt = 0;
    int quiet = 0;                    // the longest time without progress
    int atPlace = 0, worstPlace = 0, threw = 0;
    int hitFrames = 0, offFrames = 0, goneFrames = 0;   // frames a creature could hit / with parts off / wholly off
    int seatsAtClear = 0, fullAtClear = 0;
    float near = 1e9f, above = 1e9f, top = 0;   // a hanging one and the room around it (roomAround)
    std::map<uint32_t, int> place;   // task serial: frames at its place, still walking
    std::map<uint32_t, bool> swung;
    bool anyThrow = false;            // a ball has been thrown this round (the shooter waits for the first)
    // how they come: each one's distance from the camera and its angle off the view's middle as it appears, the share of
    // the frames a live one is in the picture, the frames from the round's first one to the first life lost
    std::map<uint32_t, bool> seen;
    float nearest = 1e9f, widest = 0;
    float farthest = 0, pitch = 90.0f;   // (the falling ones: the least the camera looked up as one let go)
    long long alive = 0, shown = 0;
    uint64_t firstAt = 0;
    long long warn = -1;
    int toughest = 0;                 // (the falling ones: the most hit points one had)
    std::map<uint32_t, int> still;       // the falling ones: frames each was seen without falling
    std::map<uint32_t, uint64_t> seenAt; // .. and the frame it was first seen
    int stillMost = 0;
    int underText = 0;                   // .. and seen while the round's name shows
    long long toHit = -1;                // the fewest frames from first seen to its hit
    // the axe throwers (user 2026-12-27): their hit points as first seen; the hits that took any; the camera's heading
    // once it has settled and the most it turned from there
    std::map<uint32_t, int> thrower;
    int hurt = 0;
    float axeApart = 1e9f;   // two standing throwers, the nearest they ever were
    float yaw = 1000.0f, turned = 0;
    // the little creatures (user 2026-12-27: none may hit from beside a player): each one's frames on the picture; the
    // fewest one had as it first came within reach, and the frames one stood within reach off the picture
    std::map<uint32_t, std::pair<int, bool>> little;   // task serial: frames on the picture, has come within reach
    int seenBefore = 100000, offReach = 0;
    int lives[4] = {};
    int liveAtClear = 0;                 // creatures still coming as the round was called cleared
    // the falling ones (user 2026-12-25, "like in story"): frames with two hanging ones' boxes over each other, with four
    // coming down, with a live one seen at the floor; the camera's least height once up; the least time between one gone
    // and the next letting go
    int most = 0;                        // .. the most coming down at once
    int over = 0, together = 0, floored = 0, hung = 0;
    float leastUp = 90.0f;
    bool up = false;
    int coming = 0;
    uint64_t goneAt = 0;
    long long gap = -1;
} w;

// LEFT only goes down in a round (every frame of it): the frames it went up. Online a rollback runs frames again (and
// takes back a predicted kill): those are not judged, only each new frame against the one before it
struct Left {
    int wave = 0, last = 0, up = 0;
    uint64_t frame = 0;
    void see(const SurvivalMode& s, uint64_t now)
    {
        if (wave != s.wave)
            wave = s.wave, up = 0, frame = now;
        else if (now > frame && s.left > last)
            ++up;
        frame = std::max(frame, now);
        last = s.left;
    }
} leftSeen;


// a normal round: every creature comes on foot: frames in which one is in the air (its place over the floor)
struct Walk {
    int wave = 0, frames = 0, air = 0;
    float high = 0;
} walk;
double gSyndyToes = 0;               // .. and her toes before her ankles, summed over its frames (user 2026-12-27: "her feet is borken")
int gSyndyFrames = 0;
int gSyndyFalls = 0, gSyndyOther = 0;   // frames of the five falls she has (user 2026-12-28: all of Disiprin's), of another (560-567)
constexpr float kSyndyOver = 0.5f, kSyndyIn = 0.5f;   // .. lying, her trunk no farther off the floor, no part of her deeper in it
constexpr float kSyndyJump = 1.2f;   // .. a foot's way in one frame of a fall, at most (the motions': 1.1)
constexpr double kSyndyToes = 0.4;
float gSyndyStands = 1e9f;           // waiting: how straight her legs were, the least (syndyStands; user 2026-12-30: "i dont remember syndy squatting")
constexpr float kSyndyStands = 0.97f;   // (hers 0.995, Cyril's stance 0.946)
float gSyndyFace = 1e9f;             // .. and the nearest an elbow or hand came to her head (syndyFaceClear)
constexpr float kSyndyFace = 4.0f;    // (5.8; with the hammer coming off her shoulder first, across her face: 2.7)
float gSyndyThigh = 1e9f;            // .. ready to swing: the nearest a forearm or hand came to a thigh (syndyThighClear)
constexpr float kSyndyThigh = 1.8f;    // (2.2; his stance on her: 1.0, the forearm in it)
float gSyndySlides = -1;               // .. and how far she slid in a frame of her pose (user 2026-12-30: "moving around like a png in the world when shes idle")
constexpr float kSyndySlides = 0.01f;   // (0; by his steps 0.06)
int gSyndyHammer = 0, gSyndyAxe = 0;    // frames of Gilmore's hammer blows (user, the same day) and of Cyril's axe blows
float gSyndyClear = 1e9f;            // Syndy walking: the nearest an elbow or hand came to her spine (syndy_arms.h)
constexpr float kSyndyClear = 1.5f;   // (Cyril's arms: 1.0, inside her)

// a creature's shadow moves as it does (user 2026-12-29: "stay logical and faithful like hotd1 while in motion"): each part's
// shadow draw (laid on the floor by the view) has that part's own place and turn in this frame, on the floor under it
struct ShadowSeen { int parts = 0; float apart = 0; int bare = 0, frames = 0; } gShadow;
void shadowsFollow(const Runtime& rt, uint32_t body)
{
    std::map<uint32_t, const DrawModel*> part;
    int shadows = 0, first = -1;
    float sunk[3] = {};
    const bool dead = rt.mem.at<port::a::Enemy>(body).life <= 0;
    for (const DrawModel& d : rt.drawList)
        if (d.body == body && !d.shadow && d.part != 0) part.emplace(d.part, &d);
    for (const DrawModel& d : rt.drawList) {
        if (d.body != body || !d.shadow) continue;
        ++shadows;
        const auto p = part.find(d.part);
        if (p == part.end()) continue;
        ++gShadow.parts;
        if (first < 0) first = 0, std::copy_n(p->second->m + 9, 3, sunk), sunk[0] -= d.m[9], sunk[1] -= d.m[10], sunk[2] -= d.m[11];
        for (int i = 0; i < 12; ++i)   // (a dead body the HOTD2 Effects let into the ground: all of it by as much)
            gShadow.apart = std::max(gShadow.apart, std::fabs(d.m[i] - p->second->m[i] + (dead && i >= 9 ? sunk[i - 9] : 0.0f)));
    }
    if (!part.empty()) ++gShadow.frames, gShadow.bare += shadows == 0 ? 1 : 0;
}

// Syndy in front of the player: once, when she has struck for a while (nobody shoots in that run)
void syndyStrikes()
{
    static bool said = false;
    if (said || gSyndyHammer + gSyndyAxe < 400) return;
    said = true;
    const bool stands = gSyndyStands >= kSyndyStands && gSyndyStands < 1e8f;
    std::printf("SURVIVAL SYNDY HAMMER: %s stands=%.3f face=%.2f thigh=%.2f hammer=%d axe=%d\n", stands && gSyndyFace >= kSyndyFace && gSyndyThigh >= kSyndyThigh && gSyndyThigh < 1e8f && gSyndyAxe == 0 ? "ok" : "FAIL", gSyndyStands, gSyndyFace, gSyndyThigh, gSyndyHammer, gSyndyAxe);
    std::fflush(stdout);
}

// Lubin shot: he falls where he stands (a room box the arena has not threw him to the world's middle: survival_room.h). Once, at his
// third fall
void lubinFalls(const Runtime& rt, uint32_t body)
{
    constexpr float kNear = 300.0f;   // (he comes from 116; the middle of the courtyard's world: 1167)
    static float far = 0;
    static int falls = 0, before = 0;
    const int motion = rt.mem.at<int16_t>(body + 0xD0);
    const port::a::Enemy& e = rt.mem.at<port::a::Enemy>(body);
    far = std::max(far, std::hypot(e.pos[0] - rt.mem.f32(A::G::camera_pos), e.pos[2] - rt.mem.f32(A::G::camera_pos + 8)));
    if (motion == 416 && before == 440 && ++falls == 3) {
        std::printf("SURVIVAL LUBIN: %s far=%.0f\n", far <= kNear ? "ok" : "FAIL", far);
        std::fflush(stdout);
    }
    before = motion;
}

void walkCheck(const SurvivalMode& s, const Runtime& rt)
{
    if (s.phase == SurvivalMode::Wave) {
        if (walk.wave != s.wave)
            walk.wave = s.wave;
        for (const SurvivalMode::Mine& m : s.mine) {
            if (m.serial == 0 || rt.mem.u32(m.task + 8) != m.serial)
                continue;
            const port::a::Enemy& e = rt.mem.at<port::a::Enemy>(m.task);
            if (const int mo = rt.mem.at<int16_t>(m.task + 0xD0); m.type == 10 && mo >= 560 && mo <= 567)
                ++(mo == 560 || mo == 561 || (mo >= 563 && mo <= 565) ? gSyndyFalls : gSyndyOther);
            if (const int mo = rt.mem.at<int16_t>(m.task + 0xD0); m.type == 10) {
                gSyndyHammer += mo == 576 || mo == 586, gSyndyAxe += mo >= 606 && mo <= 613;
                if (const float s = syndyStands(rt, m.task); s >= 0.0f) gSyndyStands = std::min(gSyndyStands, s);
                if (const float s = syndyFaceClear(rt, m.task); s >= 0.0f) gSyndyFace = std::min(gSyndyFace, s);
                if (const float s = syndyThighClear(rt, m.task); s >= 0.0f) gSyndyThigh = std::min(gSyndyThigh, s);
                if (const float s = syndySlides(rt, m.task); s >= 0.0f) {   // (once, when she has posed for a while)
                    static int posed = 0;
                    gSyndySlides = std::max(gSyndySlides, s);
                    if (++posed == 60) std::printf("SURVIVAL SYNDY SLIDE: %s slide=%.3f\n", gSyndySlides <= kSyndySlides ? "ok" : "FAIL", gSyndySlides), std::fflush(stdout);
                }
                syndyStrikes();
                static bool armless = false;   // (both arms lost and waiting, then the first attack she begins: once)
                static uint32_t waits = 0;
                const port::a::Enemy& y = rt.mem.at<port::a::Enemy>(m.task);
                if (y.life > 0 && (y.parts_lost & 6) == 6 && uint16_t(y.state) == 6) waits = m.serial;
                // one arm gone as an attack begins: the one with the mallet: she tackles; the other: she swings
                static bool told[2] = {};
                static std::map<uint32_t, int> waited;   // (what was gone as she last waited: the attack is chosen after it)
                if (uint16_t(y.state) == 6) waited[m.serial] = y.parts_lost & 6;
                if (const int lost = y.parts_lost & 6; (lost == 2 || lost == 4) && waited[m.serial] == lost && y.life > 0 && uint16_t(y.state) == 8 && y.frame == 5 && !told[lost == 4]) {
                    told[lost == 4] = true;
                    std::printf("SURVIVAL SYNDY %s: %s motion=%d\n", lost == 4 ? "NO MALLET" : "ONE HAND", (mo == 512) == (lost == 4) ? "ok" : "FAIL", mo);
                    std::fflush(stdout);
                }
                if (!armless && waits == m.serial && y.life > 0 && (uint16_t(y.state) == 7 || uint16_t(y.state) == 8) && y.frame > 10) {
                    armless = true;
                    std::printf("SURVIVAL SYNDY ARMLESS: %s motion=%d\n", mo == 512 || mo == 483 || mo == 585 ? "ok" : "FAIL", mo);
                    std::fflush(stdout);
                }
            }
            if (m.type == 39) lubinFalls(rt, m.task);
            shadowsFollow(rt, m.task);   // (falling too)
            if (e.life <= 0)
                continue;
            // (not its attack once it is at the player: an Ebitan's own bite is a short hop from 23 units, state 8)
            if (e.routine == F::enemy_main && e.state == 8 &&
                std::hypot(e.pos[0] - rt.mem.f32(A::G::camera_pos), e.pos[2] - rt.mem.f32(A::G::camera_pos + 8)) < 30.0f)
                continue;
            float toes = 0;
            if (const float c = syndyArmsClear(rt, m.task, toes); c >= 0.0f)
                gSyndyClear = std::min(gSyndyClear, c), gSyndyToes += toes < 0.0f ? 0.0f : toes, gSyndyFrames += toes < 0.0f ? 0 : 1;
            // (by the drawn parts: a leap is in the motion, the creature's own place stays on the floor)
            float h = 1e9f;
            const float* v = rt.camera;
            for (const DrawModel& d : rt.drawList) {
                if (d.task != m.task || d.shadow)
                    continue;
                const float c[3] = {d.m[9] - v[9], d.m[10] - v[10], d.m[11] - v[11]};
                h = std::min(h, v[3] * c[0] + v[4] * c[1] + v[5] * c[2] - rt.mem.f32(A::G::floor_y));
            }
            if (h > 1e8f)
                continue;
            ++walk.frames;
            walk.high = std::max(walk.high, h);
            walk.air += h > kAir ? 1 : 0;
        }
        return;
    }
    if (walk.wave == 0 || s.phase != SurvivalMode::Break)
        return;
    std::printf("SURVIVAL CHECK: %s kind=normal round=%d frames=%d airborne=%d high=%.1f leftup=%d\n",
                walk.air == 0 && walk.frames > 0 && leftSeen.up == 0 ? "ok" : "FAIL", walk.wave, walk.frames, walk.air,
                walk.high, leftSeen.up);
    std::printf("SURVIVAL SHADOWS: %s parts=%d apart=%.3f bare=%d/%d\n", gShadow.apart <= 0.5f && gShadow.bare == 0 && gShadow.parts > 0 ? "ok" : "FAIL", gShadow.parts, gShadow.apart, gShadow.bare, gShadow.frames);
    if (const cutflinch::Seen& f = cutflinch::seen(); f.hits > 0 || cutFallSeen().frames > 0)
        std::printf("SURVIVAL CUT: %s hits=%d flinches=%d over=%.2f falling=%d off=%X hang=%d\n", cutArmsHang() == 0 && f.flinches * 4 >= f.hits - 8 && cutFallSeen().over <= 0.1f ? "ok" : "FAIL",
                    f.hits, f.flinches, cutFallSeen().over, cutFallSeen().frames, unsigned(cutGoreSeen()), cutArmsHang());
    const SyndyFallSeen& fell = syndyFallSeen();
    if (gSyndyClear < 1e8f)
        std::printf("SURVIVAL SYNDY: %s arms=%.2f toes=%.2f falls=%d/%d over=%.2f in=%.2f lying=%d kicks=%d jump=%.2f slide=%.3f\n", fell.jump <= kSyndyJump && fell.kicks <= 1 && fell.over <= kSyndyOver && fell.in <= kSyndyIn && fell.frames > 0 && gSyndyClear >= kSyndyClear && gSyndyFalls > 0 && gSyndyOther == 0 && gSyndyToes >= kSyndyToes * gSyndyFrames && gSyndySlides <= kSyndySlides ? "ok" : "FAIL", gSyndyClear, gSyndyToes / std::max(1, gSyndyFrames), gSyndyFalls, gSyndyOther, fell.over, fell.in, fell.frames, fell.kicks, fell.jump, gSyndySlides);
    std::fflush(stdout);
    walk.wave = 0;   // (the counts stay: the last round's line covers the whole game)
}

// one live creature this frame: as it appears, where; then whether any of it is on the picture
void arrival(const SurvivalMode& s, const Runtime& rt, const SurvivalMode::Mine& m)
{
    const port::a::Enemy& e = rt.mem.at<port::a::Enemy>(m.task);
    const SurvivalPicture p = survivalPicture(rt, m.task);
    if (p.all == 0)
        return;
    ++w.alive;
    w.shown += p.in > 0 ? 1 : 0;
    if (w.seen[m.serial])
        return;
    w.seen[m.serial] = true;
    if (!w.firstAt)
        w.firstAt = rt.frameCount;
    const float dx = e.pos[0] - rt.mem.f32(A::G::camera_pos), dz = e.pos[2] - rt.mem.f32(A::G::camera_pos + 8);
    w.nearest = std::min(w.nearest, std::sqrt(dx * dx + dz * dz));
    w.farthest = std::max(w.farthest, std::sqrt(dx * dx + dz * dz));
    // the angle off the arena's middle way (from the camera toward its spawn places: the view the player starts with)
    float fx = 0, fz = 0;
    for (const SurvivalMode::Point& q : s.points)
        fx += q.pos[0] - rt.mem.f32(A::G::camera_pos), fz += q.pos[2] - rt.mem.f32(A::G::camera_pos + 8);
    w.widest = std::max(w.widest, std::abs(std::atan2(fx * dz - fz * dx, fx * dx + fz * dz)) * 57.29578f);
}

// the first life any seat loses in the round
void livesCheck(const Runtime& rt)
{
    for (int p = 0; p < rt.seat_count() && p < 4; ++p) {
        const port::a::Player& pl = rt.mem.at<port::a::Player>(rt.player_rec(p));
        const int now = pl.state == 5 ? int(pl.lives) : 0;
        if (w.warn < 0 && w.firstAt && pl.state == 5 && now < w.lives[p])
            w.warn = (long long)(rt.frameCount - w.firstAt);
        w.lives[p] = now;
    }
}

// the little creatures' round this frame: one that can bite has been on the picture long enough to be answered
void littleCheck(const SurvivalMode& s, const Runtime& rt)
{
    for (const SurvivalMode::Mine& m : s.mine) {
        if (m.serial == 0 || (m.type != 1 && m.type != 38) || rt.mem.u32(m.task + 8) != m.serial)
            continue;
        const port::a::Enemy& e = rt.mem.at<port::a::Enemy>(m.task);
        if (e.life <= 0)
            continue;
        const SurvivalPicture p = survivalPicture(rt, m.task);
        if (p.all == 0)
            continue;
        std::pair<int, bool>& c = w.little[m.serial];
        const float dx = e.pos[0] - rt.mem.f32(A::G::camera_pos), dz = e.pos[2] - rt.mem.f32(A::G::camera_pos + 8);
        if (dx * dx + dz * dz <= kReach * kReach) {
            // (beside: off the picture sideways; at point-blank the story's own leap goes over and under it)
            const float side = std::remainder((std::atan2(dx, dz) - std::atan2(rt.camera[2], rt.camera[8])) * 57.29578f, 360.0f);
            w.offReach += std::abs(side) > kBesideAngle ? 1 : 0;
            if (!c.second)
                w.seenBefore = std::min(w.seenBefore, c.first);
            c.second = true;
        }
        c.first += p.in > 0 ? 1 : 0;
    }
}

// the axe and slug rounds this frame: the camera's turn; and no thrower loses a hit point; the camera, settled 150 frames after the first one came,
// keeps its heading while they stand and walk off
void axeCheck(const SurvivalMode& s, const Runtime& rt)
{
    bool any = false;
    for (const SurvivalMode::Mine& m : s.mine) {
        if (m.serial == 0 || (m.type != 29 && m.type != 6) || rt.mem.u32(m.task + 8) != m.serial)
            continue;
        any = true;
        const int life = rt.mem.at<port::a::Enemy>(m.task).life;
        const auto it = w.thrower.emplace(m.serial, life).first;
        w.hurt += m.type == 29 && life < it->second ? 1 : 0;
        it->second = life;
    }
    // how near two of them come (each standing: throwing, not on its way in or off)
    static std::map<uint32_t, std::array<float, 2>> before;
    std::vector<std::array<float, 2>> still;
    for (const SurvivalMode::Mine& m : s.mine) {
        if (m.serial == 0 || m.type != 29 || rt.mem.u32(m.task + 8) != m.serial)
            continue;
        const auto& e = rt.mem.at<port::a::Enemy>(m.task);
        const std::array<float, 2> at{e.pos[0], e.pos[2]};
        if (const auto b = before.find(m.serial); b != before.end() && std::hypot(b->second[0] - at[0], b->second[1] - at[1]) < 0.02f)
            still.push_back(at);
        before[m.serial] = at;
    }
    for (size_t i = 0; i < still.size(); ++i)
        for (size_t j = 0; j < i; ++j)
            w.axeApart = std::min(w.axeApart, std::hypot(still[i][0] - still[j][0], still[i][1] - still[j][1]));
    if (!any || !w.firstAt || rt.frameCount < w.firstAt + 150)
        return;
    const float yaw = std::atan2(rt.camera[2], rt.camera[8]) * 57.29578f;
    if (w.yaw > 999.0f)
        w.yaw = yaw;
    w.turned = std::max(w.turned, std::abs(std::remainder(yaw - w.yaw, 360.0f)));
}

// the falling round's picture this frame (docs/survival.md "Falling Ebitans"): at most three come down, those hanging are
// apart, none is seen at the floor, the camera stays up and there is 1 s or more between one gone and the next
void fallCheck(const SurvivalMode& s, const Runtime& rt)
{
    const float pitch = std::asin(std::clamp(rt.camera[5], -1.0f, 1.0f)) * 57.29578f;
    std::vector<SurvivalPicture> hanging;
    int coming = 0, live = 0;
    for (const SurvivalMode::Mine& m : s.mine) {
        if (m.serial == 0 || m.type != 4 || rt.mem.u32(m.task + 8) != m.serial)
            continue;
        const port::a::Enemy& e = rt.mem.at<port::a::Enemy>(m.task);
        if (e.routine != F::kind135_ebitb_frame || e.life <= 0)
            continue;
        const SurvivalPicture p = survivalPicture(rt, m.task);
        w.toughest = std::max(w.toughest, int(e.life));
        if (p.in > 0) {
            w.seenAt.emplace(m.serial, rt.frameCount);
            w.underText += s.bannerFrames > 0 ? 1 : 0;
            if (int32_t(rt.mem.u32(m.task + 0x50)) > 0)
                w.stillMost = std::max(w.stillMost, ++w.still[m.serial]);
        }
        if (int32_t(e.flags) < 0 && w.seenAt.count(m.serial) && w.seenAt[m.serial] != 0) {
            const long long n = (long long)(rt.frameCount - w.seenAt[m.serial]);
            w.toHit = w.toHit < 0 ? n : std::min(w.toHit, n);
            w.seenAt[m.serial] = 0;
        }
        w.floored += p.in > 0 && p.mid[1] - rt.mem.f32(A::G::floor_y) < kFallFloor ? 1 : 0;
        if (int32_t(e.flags) < 0)
            continue;
        ++live;
        if (int32_t(rt.mem.u32(m.task + 0x50)) <= 0)
            ++coming;
        else if (p.in > 0)
            hanging.push_back(p);
    }
    w.up = w.up || pitch >= kFallUp;
    if (!w.up)   // (also with none live: between two the camera stays up, and their gap is measured)
        return;
    w.leastUp = std::min(w.leastUp, pitch);
    w.hung = std::max(w.hung, int(hanging.size()));
    bool over = false;
    for (size_t i = 0; i < hanging.size(); ++i)
        for (size_t k = i + 1; k < hanging.size(); ++k)
            over = over || (hanging[i].left < hanging[k].right && hanging[k].left < hanging[i].right &&
                            hanging[i].lo < hanging[k].hi && hanging[k].lo < hanging[i].hi);
    w.over += over ? 1 : 0;
    w.together += coming > kFallAtOnce ? 1 : 0;
    w.most = std::max(w.most, coming);
    if (coming == 0 && w.coming > 0)
        w.goneAt = rt.frameCount;
    if (coming > 0 && w.coming == 0 && w.goneAt != 0) {
        const long long gap = (long long)(rt.frameCount - w.goneAt);
        w.gap = w.gap < 0 ? gap : std::min(w.gap, gap);
    }
    w.coming = coming;
}

// the Magician's Hand (user 2026-12-28: "the magician's hand does not do the splash damage when shooting the floor" on the
// balcony terrace): once a run, the lower half of the picture in a grid: each ray that meets the floor in front of the
// camera within the bolt's range must end there or nearer, as the Hand's own aim does (Game::weapon_floor_ray)
void handCheck(const Runtime& crt)
{
    static bool done = false;
    if (done)
        return;
    done = true;
    Runtime& rt = const_cast<Runtime&>(crt);
    const float* m = rt.camera;
    float eye[3];
    for (int j = 0; j < 3; ++j) eye[j] = -(m[3 * j] * m[9] + m[3 * j + 1] * m[10] + m[3 * j + 2] * m[11]);
    int rays = 0, stage = 0, met = 0;
    for (int y = -170; y <= -50; y += 20)
        for (int x = -200; x <= 200; x += 50) {
            const float n = std::sqrt(float(x * x + y * y) + 496.0f * 496.0f), c[3] = {float(x) / n, float(y) / n, 496.0f / n};
            float d[3];
            for (int j = 0; j < 3; ++j) d[j] = m[3 * j] * c[0] + m[3 * j + 1] * c[1] + m[3 * j + 2] * c[2];
            const float flat = d[1] < 0 ? (eye[1] - rt.mem.f32(A::G::floor_y)) / -d[1] : 1e9f;
            if (flat > 280.0f) continue;
            ++rays;
            float t = 0;
            const bool st = rt.weapon_world_ray(eye, d, 300.0f, t);
            stage += st && t < flat + 12.0f ? 1 : 0;
            if (std::getenv("HOTD_BLAST_TRACE"))
                std::printf("HANDRAY %d %d flat=%.0f stage=%.0f\n", x, y, flat, st ? t : -1.0f);
            met += rt.weapon_floor_ray(eye, d, 300.0f, t) && t < flat + 12.0f ? 1 : 0;
        }
    std::printf("SURVIVAL HAND: %s rays=%d floor=%d stage=%d\n", rays > 0 && met == rays ? "ok" : "FAIL", rays, met, stage);
}

} // namespace

void survivalCheckFrame(
const SurvivalMode& s, const Runtime& rt)
{
    if (s.phase == SurvivalMode::Wave)
        handCheck(rt), leftSeen.see(s, rt.frameCount);
    if (!s.specialRound() && (s.phase == SurvivalMode::Wave || walk.wave != 0))
        walkCheck(s, rt);
    if (s.phase == SurvivalMode::Wave && s.specialRound()) {
        if (!w.on || w.wave != s.wave) {
            w = Watch{};
            w.on = true, w.wave = s.wave, w.banner = s.banner;
            w.refillsBefore = s.refills;
        }
        livesCheck(rt);
        littleCheck(s, rt);
        axeCheck(s, rt);
        fallCheck(s, rt);
        long long state = (long long)(s.spawned) * 1000000;
        for (const SurvivalMode::Mine& m : s.mine)
            if (m.serial != 0 && rt.mem.u32(m.task + 8) == m.serial)
                state += std::max(0, int(rt.mem.at<port::a::Enemy>(m.task).life));
        if (state != w.state || w.movedAt == 0)
            w.state = state, w.movedAt = rt.frameCount;
        w.quiet = std::max(w.quiet, int(rt.frameCount - w.movedAt));
        for (const SurvivalMode::Mine& m : s.mine) {
            if (m.serial == 0 || rt.mem.u32(m.task + 8) != m.serial)
                continue;
            const port::a::Enemy& e = rt.mem.at<port::a::Enemy>(m.task);
            const Kind* k = kindOf(m.type);
            w.mixed = w.mixed || !k || (w.kind && k != w.kind);
            w.kind = w.kind ? w.kind : k;
            if (e.life <= 0)
                continue;
            arrival(s, rt, m);
            bool canHit = false;
            if (survivalSwinger(m.type)) {
                const bool swinging = e.routine == F::iron_ball_swing_wait || e.routine == F::iron_ball_attack || e.routine == F::iron_ball_pull_back;
                if (swinging && !w.swung[m.serial])
                    w.swung[m.serial] = true, ++w.threw;
                const bool there = e.routine == F::kind32_walk && std::abs(m.aim[0] - m.hold[0]) + std::abs(m.aim[1] - m.hold[1]) < 1.0f;
                int& n = w.place[m.serial];
                n = there ? n + 1 : 0;
                w.worstPlace = std::max(w.worstPlace, n);
                canHit = e.routine == F::iron_ball_attack;
                w.anyThrow = w.anyThrow || canHit;
            }
            // (a falling one from 20 frames before it lets go: its delay at +0x50)
            if (m.type == 4 && e.routine == F::kind135_ebitb_frame) {
                canHit = int32_t(rt.mem.u32(m.task + 0x50)) <= 20;
                if (int32_t(rt.mem.u32(m.task + 0x50)) == 0)
                    w.pitch = std::min(w.pitch, std::asin(std::clamp(rt.camera[5], -1.0f, 1.0f)) * 57.29578f);
                if (int32_t(rt.mem.u32(m.task + 0x50)) > 0 && rt.frameCount % 8 == 0)   // (still hanging)
                    roomAround(rt, m.task, w.near, w.above, w.top);
            }
            if (!canHit)
                continue;
            const SurvivalPicture p = survivalPicture(rt, m.task);
            if (p.all == 0)
                continue;
            ++w.hitFrames;
            w.offFrames += p.in < p.all ? 1 : 0;
            w.goneFrames += p.in == 0 ? 1 : 0;
        }
        return;
    }
    if (!w.on || s.phase != SurvivalMode::Break)
        return;
    w.on = false;
    std::string bad;
    auto fail = [&](const std::string& why) { bad += " [" + why + "]"; };
    const SurvivalMode::WaveStat st = s.stats.empty() ? SurvivalMode::WaveStat{} : s.stats.back();
    const char* key = w.kind ? w.kind->key : "none";
    if (!w.kind || w.mixed)
        fail("creatures not of one special kind");
    else if (w.banner.find(lang::tr(w.kind->banner)) == std::string::npos)
        fail("banner \"" + w.banner + "\" is not " + w.kind->banner);
    if (const char* want = survivalEnv("SPECIAL_KIND"); want && w.kind && int(w.kind - kKinds) != std::atoi(want) % SurvivalMode::kKinds)
        fail("another kind than asked for");
    const bool monkeys = w.kind && std::string(key) == "monkeys";   // (user 2026-12-24: 6 to 8 of them; every other kind 10-15)
    if (s.waveTotal < (monkeys ? 6 : 10) || s.waveTotal > (monkeys ? 8 : 15) || st.count != s.waveTotal || s.spawned != s.waveTotal)
        fail("count " + std::to_string(s.waveTotal) + ", made " + std::to_string(s.spawned));
    if (s.retiredN != 0 || s.dogStalled != 0 || w.quiet >= kStuckFrames)
        fail("stalled: sent away " + std::to_string(s.retiredN) + ", ended " + std::to_string(s.dogStalled) + ", no progress for " + std::to_string(w.quiet) + " frames");
    if (w.seatsAtClear < 1 || w.fullAtClear != w.seatsAtClear || s.refills - w.refillsBefore != w.seatsAtClear)
        fail("max ammo: " + std::to_string(s.refills - w.refillsBefore) + " given, " + std::to_string(w.fullAtClear) + " full of " +
             std::to_string(w.seatsAtClear) + " seats");
    if (w.kind && std::string(key) == "harris" && (w.threw == 0 || w.worstPlace > kPlaceFrames))
        fail("Harris swinging: " + std::to_string(w.threw) + " did, one stood " + std::to_string(w.worstPlace) + " frames at his place");
    if (w.kind && (std::string(key) == "harris" || std::string(key) == "falling") && (w.hitFrames == 0 || w.goneFrames != 0))
        fail("off the picture while able to hit: " + std::to_string(w.goneFrames) + " wholly of " + std::to_string(w.hitFrames) + " frames");
    if (w.liveAtClear != 0)
        fail("cleared with " + std::to_string(w.liveAtClear) + " still coming");
    if (w.above < 0.0f)
        fail("a hanging one is " + std::to_string(int(-w.above + 0.99f)) + " through what is over it");
    if (const char* nf = survivalEnv("CHECK_NOFIRE"); nf && w.kind) {
        const Arrive& a = kArrive[w.kind - kKinds];
        const double shown = w.alive ? 100.0 * double(w.shown) / double(w.alive) : 0.0;
        if (w.nearest < a.nearest)
            fail("one appeared " + std::to_string(int(w.nearest)) + " units away");
        if (w.widest > a.widest)
            fail("one appeared " + std::to_string(int(w.widest)) + " degrees to the side");
        // (the dining hall's lanes: the table and the aisles' far ends hide them a while: 55 % there for every kind but those above it)
        const bool lanes = !survivalArenas()[size_t(s.arena)].lanes.empty();
        if (shown < double(lanes ? std::min(a.shown, 45.0f) : a.shown))
            fail("on the picture " + std::to_string(int(shown)) + " % of the frames");
        if (w.warn >= 0 && w.warn < a.warn)
            fail("a life lost " + std::to_string(w.warn) + " frames after the first one came");
        if (std::string(key) == "falling" && (w.farthest > kFallFarthest || w.pitch < kFallLeastPitch))
            fail("not from overhead: " + std::to_string(int(w.farthest)) + " units away, the camera " + std::to_string(int(w.pitch)) + " degrees up");
    }
    if (monkeys) {
        if (w.seenBefore < kSeenBefore || w.offReach > kOffReach)
            fail("one could bite from beside a player: on the picture " + std::to_string(w.seenBefore) + " frames before, " +
                 std::to_string(w.offReach) + " frames within reach beside the view");
        std::printf("SURVIVAL LITTLE: reached=%d seenbefore=%d offreach=%d\n", int(std::count_if(w.little.begin(), w.little.end(), [](const auto& c) { return c.second.second; })), w.seenBefore, w.offReach);
    }
    if (w.kind && std::string(key) == "slugs")
    {
        if (w.turned > kMurrerTurn)
            fail("the camera turned " + std::to_string(int(w.turned)) + " degrees from the Murrers");
        std::printf("SURVIVAL SLUGS: turned=%.1f\n", w.turned);
    }
    if (w.kind && std::string(key) == "axes") {
        if (w.hurt != 0)
            fail("an axe thrower was hurt " + std::to_string(w.hurt) + " times");
        if (w.turned > kAxeTurn)
            fail("the camera turned " + std::to_string(int(w.turned)) + " degrees");
        std::printf("SURVIVAL AXES: hurt=%d turned=%.1f\n", w.hurt, w.turned);
        std::printf("SURVIVAL AXES APART: %.1f\n", w.axeApart < 1e9f ? w.axeApart : -1.0f);   // (-1: never two standing)
    }
    if (w.kind && std::string(key) == "falling") {
        if (!w.up || w.leastUp < kFallUp)
            fail("the camera came down to " + std::to_string(int(w.leastUp)) + " degrees");
        if (w.toughest > SurvivalMode::kFallLife)
            fail("a falling one with " + std::to_string(w.toughest) + " hit points, the story's is 60");
        if (w.underText != 0)
            fail("one seen under the round's name " + std::to_string(w.underText) + " frames");
        if (w.stillMost > kFallStill)
            fail("one seen " + std::to_string(w.stillMost) + " frames without falling");
        if (w.over != 0)
            fail("hanging ones over each other " + std::to_string(w.over) + " frames");
        if (w.together != 0)
            fail("over three coming down " + std::to_string(w.together) + " frames");
        if (w.most < 2)
            fail("they came one at a time");
        if (w.floored != 0)
            fail("one seen at the floor " + std::to_string(w.floored) + " frames");
        if (w.gap >= 0 && w.gap < kFallGapLeast)
            fail("only " + std::to_string(w.gap) + " frames between two groups");
        std::printf("SURVIVAL FALL: text=%d still=%d tohit=%lld hp=%d up=%.0f hung=%d over=%d most=%d together=%d floored=%d gap=%lld\n", w.underText, w.stillMost, w.toHit, w.toughest, w.leastUp, w.hung, w.over, w.most, w.together, w.floored, w.gap);
    }
    if (leftSeen.up != 0)
        fail("LEFT went up " + std::to_string(leftSeen.up) + " times");
    std::printf("SURVIVAL ARRIVAL: kind=%s nearest=%.0f widest=%.1f shown=%.1f warn=%lld farthest=%.0f pitch=%.0f\n", key, w.nearest, w.widest,
                w.alive ? 100.0 * double(w.shown) / double(w.alive) : 0.0, w.warn, w.farthest, w.pitch);
    std::printf("SURVIVAL CHECK: %s kind=%s count=%d quiet=%d threw=%d place=%d hitframes=%d partoff=%d whollyoff=%d seats=%d near=%.1f above=%.1f top=%.1f%s\n",
                bad.empty() ? "ok" : "FAIL", key, s.waveTotal, w.quiet, w.threw, w.worstPlace, w.hitFrames, w.offFrames, w.goneFrames,
                w.seatsAtClear, w.near, w.above, w.top, bad.c_str());
    std::fflush(stdout);
}

bool survivalCheckHold(const SurvivalMode& s, const Runtime& rt)
{
    if (!w.on || s.phase != SurvivalMode::Wave)
        return false;
    static const bool noFire = survivalEnv("CHECK_NOFIRE") != nullptr;   // (testing: how long the first one gives)
    if (noFire && w.warn < 0)
        return true;
    for (const SurvivalMode::Mine& m : s.mine) {
        if (m.serial == 0 || rt.mem.u32(m.task + 8) != m.serial || rt.mem.at<port::a::Enemy>(m.task).life <= 0)
            continue;
        const int age = int(rt.frameCount - m.born);
        if ((survivalSwinger(m.type) && !w.anyThrow && age < kHoldSwing) || (m.type == 4 && age < kHoldFall))
            return true;
    }
    return false;
}

void survivalCheckCleared(const SurvivalMode& s, const Runtime& rt)
{
    if (!w.on)
        return;
    w.seatsAtClear = w.fullAtClear = 0;
    for (const SurvivalMode::Mine& m : s.mine)   // (user 2026-12-27: one came down in the shop, the camera on it)
        w.liveAtClear += m.serial != 0 && rt.mem.u32(m.task + 8) == m.serial && rt.mem.at<port::a::Enemy>(m.task).life > 0 &&
                                 int32_t(rt.mem.at<port::a::Enemy>(m.task).flags) >= 0 &&
                                 ((rt.mem.at<port::a::Enemy>(m.task).flags & 1) != 0 || rt.frameCount - m.born < 60)   // (not a bat that has bitten and flies off)
                             ? 1 : 0;
    for (int p = 0; p < rt.seat_count() && p < 4; ++p) {
        const port::a::Player& pl = rt.mem.at<port::a::Player>(rt.player_rec(p));
        if (pl.state != 5)
            continue;
        ++w.seatsAtClear;
        w.fullAtClear += int(pl.rounds) == rt.weapons.magazine(p, rt.weapons.seat[p].cur) ? 1 : 0;
    }
}

} // namespace hotd::game
