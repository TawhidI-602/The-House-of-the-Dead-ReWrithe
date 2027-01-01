// Syndy is a little of everything (user 2026-12-30: "shes so unique we have to give her a litlte bit of everytthing. we still want all
// of her orignal animations intact"). The game never spawned her; her one motion is MO_synd_demo, the intro the prototype still
// plays. What it has is hers: she walks by two of its steps in a loop (user 2026-12-27: "why cant you use that instead?") and waits
// as it ends, a hand on her hip. What it has not is Gilmore's, the big zombie with the hammer: the run, the step back, the blows and
// the hits, her mallet in both hands (survival.cpp survivalCutTables)
#include "game/syndy_arms.h"

#include "game/pose_math.h"
#include "game/pose_page.h"
#include "game/runtime.h"
#include "game/syndy_legs.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <map>

namespace hotd::game {

namespace {
using G = port::A::G;
constexpr int kSyndy = 10, kDemo = 452;
constexpr int kStance = 584, kWalk = 572, kRun = 585;   // MO_z_han_*
constexpr int kHead = 2;
constexpr float kHoldTo = 298.9f;                          // the end of the demo: she stands
constexpr float kHoldSway = 0.6f, kHoldCycle = 110;          // (.. and there she breathes: this far back in it and forth, in frames)
constexpr int kAhead = 152;                                  // (its frame where she looks ahead)
constexpr float kLoopFrom = 40, kLoop = 87;                  // two steps of the demo: its poses at both ends are the nearest
constexpr float kLoopSeam = 12;                              // (.. joined over its last frames)
constexpr float kIntroFloor = 0.08f;                         // (her soles are this far over the floor in it; heel_lift.h plants the boots exactly)
constexpr int kPosesFor = 45, kReadyIn = 14;                 // she strikes her pose as she arrives, so many frames; then in so many both hands take the mallet
constexpr int kReadyTo = 36;                                 // .. his stance (584), its frames 0 to here and back: the mallet before her (then he lifts it over his head)
constexpr float kGripTime = 8;                               // frames to turn her mallet over in her hand
constexpr int kRoles = 18;
constexpr uint32_t kMalletHand = 0x14D4, kMalletArm = 4;   // (the arm's bit of parts_lost)

// The game's files have her sides the other way round: her joints 3-5 and 10-13 are at her -z side, every other zombie's of her
// build at their +z. A motion made for them bent her left arm and leg as their right ones: each side takes the other's joints
// (user 2026-12-28, her falls: "they are still off"). Her own motion knows her sides
PagePose sidesSwapped(PagePose p)
{
    const auto swap = [&](int a, int b) { std::swap_ranges(p.a + a * 3, p.a + a * 3 + 3, p.a + b * 3); };
    for (int k = 0; k < 3; ++k) swap(3 + k, 6 + k);
    for (int k = 0; k < 4; ++k) swap(10 + k, 14 + k);
    return p;
}
} // namespace

// Gilmore's motions: his run and step back, his blows, his hits
bool syndyBorrows(int motion) { return motion == kRun || motion == 586 || (motion >= 573 && motion <= 583); }
namespace {
// waiting: 0 her own pose .. 1 ready to swing. The pose only as she comes from her walk
float ready(const PoseEntry& e)
{
    const float t = e.before == uint32_t(kWalk) ? std::clamp(float(e.age - kPosesFor) / float(kReadyIn), 0.0f, 1.0f) : 1.0f;
    return t * t * (3 - 2 * t);
}
// her hips are wider than his: in his stance the mallet's forearm went through her thigh (user 2026-12-30: "her right arm phases
// through her thigh when she holds the hammer"). Both arms forward from the shoulders, so the hands stay together on the mallet
constexpr float kLift = 20;
void armsForward(PagePose& p)
{
    static const char* const at = survivalEnv("MUTANT") && std::strstr(survivalEnv("MUTANT"), "syndylift=") ? std::strstr(survivalEnv("MUTANT"), "syndylift=") + 10 : nullptr;   // (testing: so many degrees)
    static const float lift = (at ? float(std::atof(at)) : kLift) * 0.017453293f, c = std::cos(lift), s = std::sin(lift);
    const Turn t{{{c, -s, 0}, {s, c, 0}, {0, 0, 1}}};   // (about the chest's own side to side)
    for (const int shoulder : {3, 6}) anglesOf(t * turnOf(p.a + shoulder * 3), p.a + shoulder * 3);
}
int readyFrame(int age) { const int k = std::max(age, 0) % (2 * kReadyTo); return k <= kReadyTo ? k : 2 * kReadyTo - k; }
} // namespace

// what is gone of her, as Gilmore's attacks read it: bit 1 the arm with the hammer (he tackles then), bit 2 the other (he still
// swings). Hers is on the other side: she tackled with her mallet in her hand (user 2026-12-30: "the tackle only makes sense when
// both of her arms are gone or when the arm that carries her hammer is gone and she loses the hammer too")
uint32_t Runtime::cut_arms(uint32_t obj, uint32_t lost)
{
    static const char* const mutant = survivalEnv("MUTANT");   // (testing: syndytackle)
    static const bool off = mutant && std::strstr(mutant, "syndytackle");
    if (off || mem.at<int16_t>(obj + 0xCC) != kSyndy || !cutCreature(kSyndy)) return lost;
    return (lost & ~6u) | (lost & 2u) << 1 | (lost & 4u) >> 1;
}

void Runtime::pose_own(uint32_t obj)
{
    poseKept_[0] = 0;
    if (mrg_pose(obj) || mem.at<int16_t>(obj + 0xCC) != kSyndy || !posePageMapped(*this))
        return;
    const int motion = mem.at<int16_t>(obj + 0xD0);
    static const char* const mutant = survivalEnv("MUTANT");
    static const bool his = mutant && std::strstr(mutant, "syndyhis");         // (testing: all of it Gilmore's)
    static const bool twisted = mutant && std::strstr(mutant, "syndyfeet");    // (.. her feet read as the walk's)
    static const bool crossed = mutant && std::strstr(mutant, "syndysides");   // (testing: her sides as the files have them)
    const auto theirs = [&](uint32_t rec) { return crossed ? readPose(*this, rec, kRoles) : sidesSwapped(readPose(*this, rec, kRoles)); };
    // the demo is one of the motions (the byte table 0x7C6F0) that keep some parts' angles from the body, not from the part
    // before (part_draw: side bit 4; her feet, which pointed aside and back when read as the walk's): from the part before
    const auto fromParent = [&](PagePose& p) {
        const auto walk = [&](auto&& self, uint32_t part, const Turn& before) -> void {
            const port::a::BodyPart& b = mem.at<port::a::BodyPart>(part);
            uint16_t* a = p.a + b.role * 3;
            const bool body = (b.side_flags >> 4) & 1;
            const Turn all = body ? turnOf(a) : before * turnOf(a);
            if (body)
                anglesOf(before.back() * all, a);
            for (int i = 0; i < b.child_count; ++i) self(self, mem.u32(b.children.a + 4 * uint32_t(i)), all);
        };
        walk(walk, mem.u32(obj + 0xC8), Turn{});
    };
    const auto demo = [&](float f) {   // between two of its frames
        PagePose p = readPose(*this, motion_frame_record(obj, kDemo, int(f)), kRoles), q = readPose(*this, motion_frame_record(obj, kDemo, int(f) + 1), kRoles);
        if (!twisted)
            fromParent(p), fromParent(q);
        return betweenPoses(p, q, f - std::floor(f));
    };
    const auto step = [&](float u) {   // her walk's pose, u 0..1 of the loop
        const float f = kLoop * u;
        PagePose p = demo(kLoopFrom + f);
        if (const float left = kLoop - f; left < kLoopSeam) {
            PagePose q = demo(kLoopFrom - left);
            for (int k = 0; k < 3; k += 2) q.root[k] = p.root[k];
            p = betweenPoses(p, q, 1.0f - left / kLoopSeam);
        }
        p.root[1] -= kIntroFloor;
        return p;
    };
    const uint32_t pose = mem.u32(obj + 0xD8);
    const bool blending = pose == mem.u32(obj + 0xDC);
    const int count = std::max(1, int(mem.u32(G::motion_frame_counts + 4 * uint32_t(motion))));
    const int frame = (blending ? int(mem.at<int16_t>(obj + 0xD4)) : int(mem.at<int16_t>(obj + 0xF4))) % count;
    const PoseEntry e = poseEntry(*this, obj, uint32_t(motion));
    PagePose p = theirs(pose);
    const float u = float(std::max(0, frame)) / float(count);
    if (!his && motion == kWalk) {
        PagePose hers = step(u);
        if (blending)
            hers.root[0] = p.root[0], hers.root[2] = p.root[2];
        else if (frame > 0) {   // (the draw moves her by this record's place less his walk's last one)
            const PagePose before = step(float(frame - 1) / float(count)), last = readPose(*this, motion_frame_record(obj, kWalk, frame - 1), kRoles);
            for (int k = 0; k < 3; k += 2) hers.root[k] = last.root[k] + hers.root[k] - before.root[k];
        }
        p = hers;
    } else if (!his && motion == kStance) {   // she waits as her intro leaves her, then ready to swing (user 2026-12-30: "She doesnt get ready to swint that hammer")
        static const bool posing = mutant && std::strstr(mutant, "syndyposes");   // (testing: her pose alone, sliding with his steps)
        const float w = posing || (mem.at<port::a::Enemy>(obj).parts_lost & kMalletArm) ? 0.0f : ready(e);   // (nothing to swing: her pose)
        PagePose now = theirs(motion_frame_record(obj, kStance, readyFrame(e.age)));
        armsForward(now);
        PagePose hers = demo(kHoldTo - kHoldSway * (0.5f - 0.5f * std::cos(6.2831853f * float(e.age) / kHoldCycle)));
        // (the intro ends with her head turned away: here she looks at the player, as in her walk)
        const PagePose ahead = demo(float(kAhead));
        std::copy(ahead.a + kHead * 3, ahead.a + kHead * 3 + 3, hers.a + kHead * 3);
        hers.root[1] -= kIntroFloor;
        hers = betweenPoses(hers, now, w);
        hers.root[0] = p.root[0], hers.root[2] = p.root[2];
        if (!posing && !blending && frame > 0) {   // (his record moves her: by the frame she shows, not by his; else she slid about in her pose)
            const PagePose before = readPose(*this, motion_frame_record(obj, kStance, readyFrame(e.age - 1)), kRoles), last = readPose(*this, motion_frame_record(obj, kStance, frame - 1), kRoles);
            for (int k = 0; k < 3; k += 2) hers.root[k] = last.root[k] + (e.age > 0 ? (now.root[k] - before.root[k]) * w : 0.0f);
        }
        p = hers;
    }
    static const bool kicks = mutant && std::strstr(mutant, "syndykick");      // (.. her legs in the falls as the motions have them)
    if (const LegCalm* c = kicks || blending ? nullptr : legCalm(motion); c && frame > c->from)
        calmLegs(p, theirs(motion_frame_record(obj, motion, c->from)), theirs(motion_frame_record(obj, motion, c->top)),
                 theirs(motion_frame_record(obj, motion, count - 1)), legCalmAt(*c, frame));
    // a second motion on some parts (a hit while she walks)
    if ((mem.at<uint8_t>(obj + 0x3C6) >> 5) & 1) {
        const PagePose q = theirs(mem.u32(obj + 0x110));
        const auto parts = [&](auto&& self, uint32_t part) -> void {
            const port::a::BodyPart& b = mem.at<port::a::BodyPart>(part);
            if (b.role > 0 && b.role < kRoles && !((b.side_flags >> 5) & 1)) std::copy(q.a + b.role * 3, q.a + b.role * 3 + 3, p.a + b.role * 3);
            for (int i = 0; i < b.child_count; ++i) self(self, mem.u32(b.children.a + 4 * uint32_t(i)));
        };
        const port::a::BodyPart& root = mem.at<port::a::BodyPart>(mem.u32(obj + 0xC8));
        for (int i = 0; i < root.child_count; ++i) parts(parts, mem.u32(root.children.a + 4 * uint32_t(i)));
    }
    drawPose(*this, obj, e, p);
}

// in his motions she grips her mallet as he does his (user 2026-12-30: "it shows it holding the hammer with one and two hangs"): her
// files have its head on the other side of the hand, right for her own walk, but down behind her leg in his run and behind him in
// his blows. The hand goes half round about the forearm, in kGripTime frames
void syndyGripFrame(Runtime& rt)
{
    static const char* const mutant = survivalEnv("MUTANT");   // (testing: syndygrip)
    static const bool off = mutant && std::strstr(mutant, "syndygrip");
    if (off || !rt.cutCreature(kSyndy)) return;
    struct Grip { uint32_t serial = 0; float now = 0; uint64_t frame = 0; };
    static std::map<uint32_t, Grip> grips;   // (by body)
    for (DrawModel& d : rt.drawList) {
        if (d.model != kMalletHand || d.body == 0 || !rt.mem.mapped(d.body + 0xCC) || rt.mem.at<int16_t>(d.body + 0xCC) != kSyndy) continue;
        const int motion = rt.mem.at<int16_t>(d.body + 0xD0);
        const float want = syndyBorrows(motion) || (motion == kStance && ready(poseSeen(rt, d.body)) > 0) ? 1.0f : 0.0f;
        Grip& g = grips[d.body];
        if (const uint32_t serial = rt.mem.u32(d.body + 8); g.serial != serial || rt.frameCount < g.frame || rt.frameCount > g.frame + 30)
            g = {serial, want, rt.frameCount};
        if (rt.frameCount != g.frame) g.now += std::clamp(want - g.now, -1 / kGripTime, 1 / kGripTime), g.frame = rt.frameCount;
        const float turn = 3.14159265f * g.now * g.now * (3 - 2 * g.now), c = std::cos(turn), s = std::sin(turn);
        for (int k = 3; k < 6; ++k) {
            const float y = d.m[k], z = d.m[k + 3];
            d.m[k] = y * c + z * s, d.m[k + 3] = z * c - y * s;
        }
    }
}

// toes: how far the toes are before the ankles, both feet's mean (-1 in the run). How far her elbows and hands are from her spine (hips to chest), the nearest, in world units; < 0: not walking
float syndyArmsClear(const Runtime& rt, uint32_t obj, float& toes)
{
    const int motion = rt.mem.at<int16_t>(obj + 0xD0);
    if (rt.mem.at<int16_t>(obj + 0xCC) != kSyndy || (motion != kWalk && motion != kRun) || rt.mem.at<int16_t>(obj + 0xF4) < 0 || ((rt.mem.at<uint8_t>(obj + 0x3C6) >> 1) & 1))
        return -1.0f;
    const float* at[18] = {};
    const auto walk = [&](auto&& self, uint32_t part) -> void {
        const port::a::BodyPart& p = rt.mem.at<port::a::BodyPart>(part);
        if (p.role >= 0 && p.role < 18) at[p.role] = p.view_pos;
        for (int i = 0; i < p.child_count; ++i) self(self, rt.mem.u32(p.children.a + 4 * uint32_t(i)));
    };
    walk(walk, rt.mem.u32(obj + 0xC8));
    if (!at[12] || !at[13] || !at[16] || !at[17])
        return -1.0f;
    toes = motion == kRun ? -1.0f : 0.5f * (at[12][2] - at[13][2] + at[16][2] - at[17][2]);   // (she walks at the camera)
    float least = 1e9f;
    const float *a = at[9], *b = at[2];
    for (const int r : {4, 5, 7, 8}) {
        const float* p = at[r];
        if (!a || !b || !p) return -1.0f;
        float d[3], e[3], dd = 0, de = 0, n = 0;
        for (int k = 0; k < 3; ++k) d[k] = b[k] - a[k], e[k] = p[k] - a[k], dd += d[k] * d[k], de += d[k] * e[k];
        const float u = std::clamp(dd > 0 ? de / dd : 0.0f, 0.0f, 1.0f);
        for (int k = 0; k < 3; ++k) n += (e[k] - u * d[k]) * (e[k] - u * d[k]);
        least = std::min(least, std::sqrt(n));
    }
    return least;
}

// waiting, from the first frame on: how near an elbow or hand is to her head, in world units; < 0: not waiting
float syndyFaceClear(const Runtime& rt, uint32_t obj)
{
    if (rt.mem.at<int16_t>(obj + 0xCC) != kSyndy || rt.mem.at<int16_t>(obj + 0xD0) != kStance || rt.mem.at<int16_t>(obj + 0xF4) < 0 ||
        ((rt.mem.at<uint8_t>(obj + 0x3C6) >> 1) & 1) || ((rt.mem.at<uint8_t>(obj + 0x3C6) >> 5) & 1))
        return -1.0f;
    const float *head = nullptr, *arm[4] = {};
    const auto walk = [&](auto&& self, uint32_t part) -> void {
        const port::a::BodyPart& p = rt.mem.at<port::a::BodyPart>(part);
        if (p.role == kHead) head = p.view_pos;
        for (int i = 0; i < 4; ++i)
            if (constexpr int kArm[4] = {4, 5, 7, 8}; p.role == kArm[i]) arm[i] = p.view_pos;
        for (int i = 0; i < p.child_count; ++i) self(self, rt.mem.u32(p.children.a + 4 * uint32_t(i)));
    };
    walk(walk, rt.mem.u32(obj + 0xC8));
    float least = -1.0f;
    for (const float* a : arm)
        if (head && a)
            if (const float d = std::hypot(a[0] - head[0], a[1] - head[1], a[2] - head[2]); least < 0 || d < least) least = d;
    return least;
}

// .. ready to swing: how near a forearm's middle or hand is to a thigh's line, in world units; < 0: not then
float syndyThighClear(const Runtime& rt, uint32_t obj)
{
    if (syndyFaceClear(rt, obj) < 0 || ready(poseSeen(rt, obj)) < 1 || (rt.mem.at<port::a::Enemy>(obj).parts_lost & 6)) return -1.0f;
    const float* at[18] = {};
    const auto walk = [&](auto&& self, uint32_t part) -> void {
        const port::a::BodyPart& p = rt.mem.at<port::a::BodyPart>(part);
        if (p.role >= 0 && p.role < 18) at[p.role] = p.view_pos;
        for (int i = 0; i < p.child_count; ++i) self(self, rt.mem.u32(p.children.a + 4 * uint32_t(i)));
    };
    walk(walk, rt.mem.u32(obj + 0xC8));
    float least = -1.0f;
    for (const int arm : {4, 7})
        for (const int leg : {10, 14})
            for (int i = 0; i <= 4; ++i) {
                const float *e = at[arm], *h = at[arm + 1], *a = at[leg], *b = at[leg + 1];
                if (!e || !h || !a || !b) return -1.0f;
                float d[3], q[3], dd = 0, dq = 0, n = 0;
                for (int k = 0; k < 3; ++k) d[k] = b[k] - a[k], q[k] = e[k] + (h[k] - e[k]) * float(i) / 4 - a[k], dd += d[k] * d[k], dq += d[k] * q[k];
                const float u = std::clamp(dd > 0 ? dq / dd : 0.0f, 0.0f, 1.0f);
                for (int k = 0; k < 3; ++k) n += (q[k] - u * d[k]) * (q[k] - u * d[k]);
                least = least < 0 ? std::sqrt(n) : std::min(least, std::sqrt(n));
            }
    return least;
}

// posing: how far she went since the frame before (she stands still then); < 0: not posing
float syndySlides(const Runtime& rt, uint32_t obj)
{
    struct Was { float x = 0, z = 0; int age = -1; };
    static std::map<uint32_t, Was> seen;   // (several of her at once)
    Was& w = seen[obj];
    const PoseEntry e = poseSeen(rt, obj);
    const port::a::Obj& o = rt.mem.at<port::a::Obj>(obj);
    const bool posing = rt.mem.at<int16_t>(obj + 0xD0) == kStance && e.before == uint32_t(kWalk) && e.age > kPoseBlend && e.age < kPosesFor;
    const float far = posing && w.age == e.age - 1 ? std::hypot(o.pos[0] - w.x, o.pos[2] - w.z) : -1.0f;
    w = {o.pos[0], o.pos[2], e.age};
    return far;
}

float syndyStands(const Runtime& rt, uint32_t obj)
{
    if (rt.mem.at<int16_t>(obj + 0xCC) != kSyndy || rt.mem.at<int16_t>(obj + 0xD0) != kStance || rt.mem.at<int16_t>(obj + 0xF4) < 2 * kPoseBlend ||
        ((rt.mem.at<uint8_t>(obj + 0x3C6) >> 1) & 1) || ((rt.mem.at<uint8_t>(obj + 0x3C6) >> 5) & 1))
        return -1.0f;
    const float* at[18] = {};
    const auto walk = [&](auto&& self, uint32_t part) -> void {
        const port::a::BodyPart& p = rt.mem.at<port::a::BodyPart>(part);
        if (p.role >= 0 && p.role < 18) at[p.role] = p.view_pos;
        for (int i = 0; i < p.child_count; ++i) self(self, rt.mem.u32(p.children.a + 4 * uint32_t(i)));
    };
    walk(walk, rt.mem.u32(obj + 0xC8));
    const auto far = [](const float* a, const float* b) { return std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2])); };
    float least = -1.0f;
    for (const int r : {10, 14}) {
        if (!at[r] || !at[r + 1] || !at[r + 2]) return -1.0f;
        const float s = far(at[r], at[r + 2]) / std::max(0.01f, far(at[r], at[r + 1]) + far(at[r + 1], at[r + 2]));
        least = least < 0 ? s : std::min(least, s);
    }
    return least;
}

} // namespace hotd::game
