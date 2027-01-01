// Survival's special round of the falling Ebitans (Ebitan B, type 4): the story's own kind 135 (kind135_ebitb_drop
// 0x606D0, Chapter 2's: it hangs overhead, lets go and hits a player at head height), spawned over the floor before the
// camera, which Survival turns up to them (docs/survival.md "Falling Ebitans")
#include "game/survival.h"

#include "game/runtime.h"
#include "game/stage_walls.h"
#include "game/survival_check.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <iterator>
#include <cstdio>
#include <cstring>

namespace hotd::game {

using G = A::G;
using F = A::F;

namespace {
// (user 2026-12-25: "they fall above you", "like in story": the story's (Chapter 2 events 2 / 14) hang three apart overhead,
// the camera 50-80 degrees up; one lets go, comes down onto the camera, fills the picture and hits; docs/survival.md)
constexpr float kFallPitch = 50.0f;      // (degrees up, the whole round: the roof's clouds still show)
constexpr float kFallAway = 75.0f;       // (a starting body's middle this far along its sight line, nearer under a ceiling)
constexpr float kFallBeside = 38.0f;     // (.. and never farther from the camera than this over the floor: from overhead)
constexpr float kFallEye = 15.0f;        // (the drawn eye is this far over the camera's place: the floor is at its y - 15)
constexpr float kFallReachOut = 12.0f;   // (.. and the falling one's middle this far out when it hits: it fills the picture)
// the hanging places on the picture (the arcade's screen at its focal length: x right, y up), taken 0 first
constexpr float kFallPlace[5][2] = {{0, 75}, {-168, -5}, {168, -5}, {-88, -125}, {88, -125}};
// (.. under a low ceiling the bodies are near and large: three in a triangle, one over the other two)
constexpr float kFallTightPlace[3][2] = {{0, 90}, {-160, -60}, {160, -60}};
constexpr float kFallFocal = 496.0f;
constexpr float kFallDrop = -0.7f;       // (the story's first speed down; its gravity is kind135_ebitb_frame's)
constexpr int kFallSee = 57;             // (.. slower only where it would be at the camera in fewer frames than this, 1 s)
constexpr int kFallSeeFirst = 85;        // (.. the first such round, met with only the pistol: 1.5 s; user 2026-12-28: "this was hard")
constexpr uint32_t kFallEyeSize = 0x400; // (the look point held with no body: a record the camera reads at +0x2D4)
// where the drawn body's middle is off the creature's own place, by the frames since it let go (the fall's motion turns it
// over: measured), in its own heading (the way to the camera as it was made): {frames, along it, up, to its side}
constexpr float kFallBody[][4] = {{0, 0, 21, 3}, {10, 7, 21.5f, 4.5f}, {20, 12, 18.5f, 3.5f}, {30, 15, 14, 1.5f}, {40, 17, 11, 0}, {50, 19.5f, 7.5f, -1.5f},
                                  {60, 21.5f, 2.5f, -4}, {70, 22, -3, -5}, {80, 21, -9, -5}};
constexpr float kFallTall = 27.0f;       // (a hanging one reaches this far over its own place)
constexpr float kFallRoom = 3.0f;        // (.. and keeps this far under what is over it: its meshes reach past their places)
constexpr float kFallReach = 9.0f;       // (.. looked for this far around its place: its parts reach that far aside)
constexpr float kFallLeast = 14.0f;      // (never hung lower over the floor than this)
constexpr float kFallOver = 30.0f;       // (a surface higher over the floor than this is over it: not the floor or a table)
constexpr float kFallHighest = 70.0f;    // (nor ever higher than this)
constexpr float kFallTight = 35.0f;      // (a ceiling keeping them under this: bodies seen bigger, three at most)
constexpr float kFallSqueeze = 5.0f;      // (.. and there they hang this much higher than hangHeight's, still clear of it)
constexpr int16_t kFallTurn = 3;
constexpr int kFallApart = 20;            // (frames between two of a group: all in the air at once, each with its own second)

// the frames from the round's last group gone to the next one: shorter in later rounds and with more players
int fallGapFor(int rounds, int players) { return std::max(45, std::max(60, 90 - 15 * (rounds - 1)) - 5 * (players - 1)); }

// how high over the floor it may hang at (x, z): kFallHeight, or less where the room's ceiling or a beam is lower (the
// dining hall's and the platform's). By the arcade world's triangles (game/stage_walls.h): alike on every PC
float hangHeight(const Runtime& rt, float x, float floor, float z)
{
    static StageWalls stage;
    const RagdollWalls* walls = stage.get(rt);
    float lowest = kFallHighest + kFallTall + kFallRoom;
    for (const int k : walls ? walls->active : std::vector<int>{}) {
        const RagdollWalls::Obj& o = walls->objs[size_t(k)];
        if (x < o.lo[0] - kFallReach || x > o.hi[0] + kFallReach || z < o.lo[2] - kFallReach || z > o.hi[2] + kFallReach)
            continue;
        for (const std::vector<float>* list : {&o.tris, &o.floors})
            for (size_t i = 0; i + 12 <= list->size(); i += 12) {
                const float* t = &(*list)[i];
                const float x1 = t[3] - t[0], z1 = t[5] - t[2], x2 = t[6] - t[0], z2 = t[8] - t[2], den = x1 * z2 - x2 * z1;
                if (std::abs(den) < 1e-4f)
                    continue;
                for (int s = 0; s < 9; ++s) {   // (its place and eight points around it)
                    const float px = x + kFallReach * float(s % 3 - 1), pz = z + kFallReach * float(s / 3 - 1);
                    const float a = ((px - t[0]) * z2 - x2 * (pz - t[2])) / den, b = (x1 * (pz - t[2]) - (px - t[0]) * z1) / den;
                    if (a < 0 || b < 0 || a + b > 1)
                        continue;
                    const float y = t[1] + a * (t[4] - t[1]) + b * (t[7] - t[1]) - floor;
                    if (y > kFallOver && y < lowest)
                        lowest = y;
                }
            }
    }
    return std::clamp(lowest - kFallTall - kFallRoom, kFallLeast, kFallHighest);
}
// the round's view: up by kFallPitch toward the spawn places' middle (f: that way, level)
struct FallView {
    float eye[3], f[2], look[3];
    // the unit sight line to the picture's (x, y)
    void ray(float x, float y, float d[3]) const
    {
        const float c = std::cos(kFallPitch / 57.29578f), s = std::sin(kFallPitch / 57.29578f), sx = x / kFallFocal, sy = y / kFallFocal;
        d[0] = f[0] * c - f[1] * sx - f[0] * s * sy, d[1] = s + c * sy, d[2] = f[1] * c + f[0] * sx - f[1] * s * sy;
        const float n = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        for (int k = 0; k < 3; ++k)
            d[k] /= n;
    }
};

FallView fallView(const Runtime& rt, const std::vector<SurvivalMode::Point>& points)
{
    FallView v;
    for (int k = 0; k < 3; ++k)
        v.eye[k] = rt.mem.f32(G::camera_pos + 4 * uint32_t(k));
    v.eye[1] += kFallEye;
    float mx = 0, mz = 0;
    for (const SurvivalMode::Point& q : points)
        mx += q.pos[0] / float(points.size()), mz += q.pos[2] / float(points.size());
    const float n = std::max(1.0f, std::sqrt((mx - v.eye[0]) * (mx - v.eye[0]) + (mz - v.eye[2]) * (mz - v.eye[2])));
    v.f[0] = (mx - v.eye[0]) / n, v.f[1] = (mz - v.eye[2]) / n;
    float d[3];
    v.ray(0, 0, d);
    for (int k = 0; k < 3; ++k)
        v.look[k] = v.eye[k] + 100.0f * d[k];
    return v;
}

// a ceiling keeping them low (the dining hall's), over the middle of the view
bool lowCeiling(const Runtime& rt, const FallView& v)
{
    const float floor = rt.mem.f32(G::floor_y);
    float d[3];
    v.ray(0, 0, d);
    return hangHeight(rt, v.eye[0] + kFallAway * d[0], floor, v.eye[2] + kFallAway * d[2]) < kFallTight;
}

// where a body hangs at place i: its middle (the creature's own place is kFallBody's first row under it)
void hangingBody(const Runtime& rt, const FallView& v, int i, float body[3])
{
    const float floor = rt.mem.f32(G::floor_y);
    const float(*at)[2] = lowCeiling(rt, v) ? kFallTightPlace : kFallPlace;
    float d[3];
    v.ray(at[i][0], at[i][1], d);
    float away = std::min(kFallAway, kFallBeside / std::sqrt(d[0] * d[0] + d[2] * d[2]));
    float room = hangHeight(rt, v.eye[0] + away * d[0], floor, v.eye[2] + away * d[2]);
    if (room < kFallTight)
        room += kFallSqueeze;
    const float most = floor + room + kFallBody[0][2];
    away = std::min(away, (most - v.eye[1]) / d[1]);
    for (int k = 0; k < 3; ++k)
        body[k] = v.eye[k] + away * d[k];
}

// its own place off its body's middle at t frames of the fall: h the way it faces (level), kFallBody's row
void bodyToPlace(const float body[3], const float h[2], float t, float pos[3])
{
    auto off = [t](int k) {
        size_t i = 0;
        while (i + 2 < std::size(kFallBody) && t >= kFallBody[i + 1][0])
            ++i;
        const float u = std::clamp((t - kFallBody[i][0]) / (kFallBody[i + 1][0] - kFallBody[i][0]), 0.0f, 1.0f);
        return std::lerp(kFallBody[i][k], kFallBody[i + 1][k], u);
    };
    pos[0] = body[0] - h[0] * off(1) + h[1] * off(3);
    pos[1] = body[1] - off(2);
    pos[2] = body[2] - h[1] * off(1) - h[0] * off(3);
}

// the way a creature hanging with that body faces: toward the camera
void heading(const FallView& v, const float body[3], float h[2])
{
    const float x = v.eye[0] - body[0], z = v.eye[2] - body[2], n = std::max(1.0f, std::sqrt(x * x + z * z));
    h[0] = x / n, h[1] = z / n;
}

// the first speed down: the story's, or the fastest one that leaves kFallSee frames until it hits, by the fall itself
// (kind135_ebitb_frame: 0.001 a frame faster; holdFallers: the height it hits at). Its body turns over as it comes: under a
// low ceiling its own place may even rise a little while the drawn body comes down
float fallSpeed(const float start[3], const float end[3], const float h[2], int see)
{
    const auto frames = [&](float v) {
        float p[3], hit[3];
        bodyToPlace(start, h, 0, p);
        for (int n = 1; n < 400; ++n) {
            v += 0.001f, p[1] -= v;
            bodyToPlace(end, h, float(n), hit);
            if (p[1] <= hit[1])
                return n;
        }
        return 400;
    };
    float lo = -0.5f, hi = -kFallDrop;
    if (frames(hi) >= see)
        return hi;
    for (int i = 0; i < 20; ++i) {
        const float mid = 0.5f * (lo + hi);
        (frames(mid) >= see ? lo : hi) = mid;
    }
    return lo;
}
} // namespace

// the camera's look point of an attack place's holder (+0x2D4: the game's standard creatures keep it, these kinds do
// not). It looks only at the holders of places 0-3, else at the stop's own point: with those free, `task` takes place 2
void SurvivalMode::cameraOn(Runtime& rt, uint32_t task, const float p[3])
{
    for (int i = 0; i < 3; ++i)
        rt.mem.set32(task + 0x2D4 + 4 * uint32_t(i), std::bit_cast<uint32_t>(p[i]));
    const int slot = rt.mem.at<int8_t>(task + 0x2E7);
    bool front = false;
    for (uint32_t i = 0; i < 4; ++i)
        front = front || rt.mem.at<uint8_t>(G::attack_slots + i * 20) != 0;
    // (a front place of its own can have been given back, after a hit say: then, too, it takes place 2, else the camera
    // looked away for good and Harris, held off the picture, could never be shot)
    if (!front && slot >= 0) {
        rt.mem.at<uint8_t>(G::attack_slots + uint32_t(slot) * 20) = 0;
        rt.mem.at<uint8_t>(G::attack_slots + 2 * 20) = 1;
        rt.mem.set32(G::attack_slots + 2 * 20 + 4, task);
        rt.mem.at<int8_t>(task + 0x2E7) = 2;
    }
}

void SurvivalMode::spawnFaller(Runtime& rt)
{
    const FallView v = fallView(rt, points);
    int place = -1, ties = 0;
    const int most = fallPlaces(rt);
    for (int i = 0; i < most; ++i) {
        bool taken = false;
        for (const Mine& m : mine)
            taken = taken || (fallerLives(rt, m) && m.place == i);
        if (!taken && rand(++ties) == 0)
            place = i;
    }
    if (place < 0)
        return;
    float body[3];
    hangingBody(rt, v, place, body);
    float h[2], pos[3];
    heading(v, body, h);
    bodyToPlace(body, h, 0, pos);
    const int32_t ang[3] = {0, int32_t(std::lround(-std::atan2(h[0], h[1]) / 6.2831853 * 65536.0)) & 0xFFFF, 0};
    const Point& p = points[size_t(rand(int(points.size())))];
    // (testing: HOTD_SURVIVAL_MUTANT=falltough, the hit points check's mutant)
    static const bool tough = survivalEnv("MUTANT") && !std::strcmp(survivalEnv("MUTANT"), "falltough");
    const int life = tough ? 2 * kFallLife : kFallLife;
    const uint32_t t = rt.survival_spawn(135, p.flags & ~(1u << 19), pos, ang, 4, 0, life, 0, 0);
    mine.push_back({t, rt.mem.u32(t + 8), rt.frameCount, 4, false, true});
    mine.back().place = place;
    if (fallGroup <= 0) {   // (a new group: two or three, never one left alone for the last)
        fallGroup = (fallRounds > 1 ? 2 : 1) + rand(2);   // (the first such round: one or two, user 2026-12-28)
        if (fallRounds > 1 && toSpawn - fallGroup == 1)
            fallGroup = toSpawn == 3 ? 3 : 2;
        // (testing: HOTD_SURVIVAL_MUTANT=fallone, one at a time as before)
        static const char* const mutant = survivalEnv("MUTANT");
        if (mutant && std::strstr(mutant, "fallone"))
            fallGroup = 1;
    }
    fallGroup = std::min(fallGroup, toSpawn) - 1;
    fallGap = fallGroup > 0 ? kFallApart : fallGapFor(dogRounds, players_);
    ++fallDropped;
    ++waveTypes[4];
    --toSpawn;
    ++spawned;
    ++fallSpawned;
}

// a falling one still hanging or coming down: not shot, not yet at its player
bool SurvivalMode::fallerLives(const Runtime& rt, const Mine& m) const
{
    if (m.serial == 0 || m.type != 4 || rt.mem.u32(m.task + 8) != m.serial)
        return false;
    const port::a::Enemy& e = rt.mem.at<port::a::Enemy>(m.task);
    return (m.held == 0 || e.life > 0) && int32_t(e.flags) >= 0;
}

// how many places the round has: 3 for one player, 4 for two, 5 for three or four; 3 under a low ceiling
int SurvivalMode::fallPlaces(const Runtime& rt) const
{
    // (the first round's slower ones: not the two lowest places, they start nearer the camera than so long a fall)
    return fallRounds <= 1 || lowCeiling(rt, fallView(rt, points)) ? 3 : players_ > 2 ? 5 : players_ > 1 ? 4 : 3;
}

// after each frame: one just made falls at once, at the story's first speed (user 2026-12-27:
// "fall like in the arcade and not leviating there for 4 seconds"), slower only where it hangs so low that it would be at
// the camera in under kFallSee frames
void SurvivalMode::hangFallers(Runtime& rt)
{
    // (testing: HOTD_SURVIVAL_MUTANT=hang, the old hang: the check of a live one seen without falling)
    static const bool hang = survivalEnv("MUTANT") && !std::strcmp(survivalEnv("MUTANT"), "hang");
    for (Mine& m : mine)
        if (fallRound() && m.serial != 0 && m.type == 4 && m.held == 0 && rt.mem.u32(m.task + 8) == m.serial &&
            rt.mem.at<port::a::Enemy>(m.task).routine == F::kind135_ebitb_frame) {   // (kind135_ebitb_drop has run)
            const FallView v = fallView(rt, points);
            float start[3], end[3], d[3], h[2];
            hangingBody(rt, v, m.place, start);
            v.ray(0, 0, d);
            for (int k = 0; k < 3; ++k)
                end[k] = v.eye[k] + kFallReachOut * d[k];
            heading(v, start, h);
            const float speed = fallSpeed(start, end, h, fallRounds > 1 || lowCeiling(rt, v) ? kFallSee : kFallSeeFirst);   // (under a low ceiling a slower one would rise first)
            // (testing: HOTD_SURVIVAL_MUTANT=fallfast, the mutant of the check of the time to answer)
            static const bool fast = survivalEnv("MUTANT") && !std::strcmp(survivalEnv("MUTANT"), "fallfast");
            rt.mem.set32(m.task + 0x7C, std::bit_cast<uint32_t>(fast ? -4.0f * speed : -speed));
            rt.mem.set32(m.task + 0x50, hang ? 240u : 0u);   // (it falls as it is made: user 2026-12-27)
            rt.mem.set32(m.task + 0x360, std::bit_cast<uint32_t>(-1000.0f));   // (no hit, no landing motion: kind135_ebitb_frame)
            m.held = 1;
        }
}

// each frame of their round: those that are down come onto the camera, which stays up; the next group is made only after they
// are gone (fallGap, the director's count). Between two the camera keeps its look point by a record without a body
void SurvivalMode::holdFallers(Runtime& rt)
{
    const uint32_t eye = kFallEyeRec;
    if (!fallRound() || phase != Wave) {
        for (uint32_t i = 0; i < 16; ++i)
            if (rt.mem.u32(G::attack_slots + i * 20 + 4) == eye && rt.mem.mapped(eye)) {
                rt.mem.at<uint8_t>(G::attack_slots + i * 20) = 0;
                rt.mem.set32(G::attack_slots + i * 20 + 4, 0);
            }
        return;
    }
    const FallView v = fallView(rt, points);
    const float floor = rt.mem.f32(G::floor_y);
    float end[3], d[3];
    v.ray(0, 0, d);
    for (int k = 0; k < 3; ++k)
        end[k] = v.eye[k] + kFallReachOut * d[k];
    bool down = false;
    for (Mine& m : mine) {
        if (!fallerLives(rt, m))
            continue;
        down = true;
        port::a::Enemy& e = rt.mem.at<port::a::Enemy>(m.task);
        if (e.routine != F::kind135_ebitb_frame || m.held == 0 || e.life <= 0)
            continue;
        const int wait = rt.mem.at<int32_t>(m.task + 0x50);
        // its body from where it starts to just before the camera, by its height (its place is kFallBody's row off it)
        float start[3], body[3];
        hangingBody(rt, v, m.place, start);
        const float t = float(std::max(0, -wait));
        float h[2], pos[3], next[3];
        heading(v, start, h);
        bodyToPlace(start, h, t, pos);   // (its body's height now: its own place's, as the fall has it)
        body[1] = e.pos[1] + (start[1] - pos[1]);
        const float u = t > 0 ? std::clamp((body[1] - end[1]) / (start[1] - end[1]), 0.0f, 1.0f) : 1.0f;
        body[0] = std::lerp(end[0], start[0], u), body[2] = std::lerp(end[2], start[2], u);
        bodyToPlace(body, h, t, pos);
        e.pos[0] = pos[0], e.pos[2] = pos[2];
        // it hits as its middle comes to the camera: the height of its own place then, over the floor
        if (wait <= 0) {
            bodyToPlace(end, h, t + 1.0f, next);
            rt.mem.set32(m.task + 0x360, std::bit_cast<uint32_t>(next[1] - floor));
        }
    }
    // (one that has had its bite goes straight to the floor, where it dies, out of the view)
    for (const Mine& m : mine)
        if (m.serial != 0 && m.type == 4 && m.held != 0 && rt.mem.u32(m.task + 8) == m.serial) {
            port::a::Enemy& e = rt.mem.at<port::a::Enemy>(m.task);
            if (e.routine == F::kind135_ebitb_frame && int32_t(e.flags) < 0)
                e.pos[1] = floor;
        }
    if (down && fallGroup <= 0)
        fallGap = fallGapFor(dogRounds, players_);
    else if (fallGap > 0)
        --fallGap;
    // (testing: the camera left alone, the picture check's mutant)
    static const bool noCamera = survivalEnv("FALL_NOCAM") != nullptr;
    if (noCamera)
        return;
    rt.mem.at<int16_t>(G::game_cam_look_weight) = kFallTurn;   // (the look eased 1 / (n + 1) a frame: the story's 64+ is slow)
    bool front = false;
    for (uint32_t i = 0; i < 4; ++i)
        front = front || rt.mem.at<uint8_t>(G::attack_slots + i * 20) != 0;
    for (int i = 0; i < 3; ++i)
        rt.mem.set32(eye + 0x2D4 + 4 * uint32_t(i), std::bit_cast<uint32_t>(v.look[i]));
    if (!front) {
        rt.mem.at<uint8_t>(G::attack_slots + 2 * 20) = 1;
        rt.mem.set32(G::attack_slots + 2 * 20 + 4, eye);
    }
    for (const Mine& m : mine)
        if (fallerLives(rt, m) && m.held != 0 && rt.mem.at<uint8_t>(m.task + 0x2E7) != 0xFF)
            cameraOn(rt, m.task, v.look);
}

// testing (HOTD_SURVIVAL_TRACE_FALL): each falling one that can still hit: its drawn parts' places (camera space) on the
// picture or not (the arcade's screen, +-248 x +-192 at its focal length; a part behind the camera is off it)
void SurvivalMode::traceFallers(Runtime& rt) const
{
    for (const Mine& m : mine) {
        if (m.serial == 0 || m.type != 4 || rt.mem.u32(m.task + 8) != m.serial)
            continue;
        const port::a::Enemy& e = rt.mem.at<port::a::Enemy>(m.task);
        if (e.routine != F::kind135_ebitb_frame || e.life <= 0)
            continue;
        const SurvivalPicture p = survivalPicture(rt, m.task);
        std::printf("fall f%llu task %X wait %d y %.1f floor %.1f in %d/%d screen y %.0f %.0f x %.0f\n", (unsigned long long)rt.frameCount,
                    m.task, int(int32_t(rt.mem.u32(m.task + 0x50))), e.pos[1], rt.mem.f32(G::floor_y), p.in, p.all, p.lo, p.hi, p.wide);
    }
}

} // namespace hotd::game
