#include "game/mrg_moves.h"

#include "game/pose_math.h"
#include "game/pose_page.h"
#include "game/ragdoll.h"
#include "game/runtime.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <vector>

namespace hotd::game {

namespace {
using G = port::A::G;
constexpr uint32_t kJointCounts = 0xC73C0, kMotionData = 0xC7540, kFromBody = 0x7C6F0;
constexpr int kJoints = 19, kDonorJoints = 18;
constexpr int kWalk = 332, kShout = 333, kBlow = 334, kFall = 335;      // his motions
constexpr float kWalkLen = 60, kShoutLen = 200, kFallEnd = 74;
constexpr int kSimonStance = 617, kSimonWalk = 519, kSimonDash = 483, kSimonBack = 621, kSimonLeft = 618, kSimonRight = 619, kSimonRush = 620;
constexpr float kBlowHit = 63, kPunchHit = 50, kRushHit = 48;           // the frame each blow lands (the attack records' +0x10)
constexpr float kStand = 14.08f, kSimonStand = 12.24f;                  // how high their hips are (his before his size, 0.5 by the
                                                                        // game's table: he is small, two thirds of Simon: user 2026-12-28)
// Simon's joints on his: the chest, the head, an arm, the other, the hips, a leg, the other (role 9 is a second upper arm at
// the right elbow, turned as nothing)
constexpr int kMate[kDonorJoints] = {0, 1, 2, 6, 7, 8, 3, 4, 5, 10, 15, 16, 17, 18, 11, 12, 13, 14};

// where a shot hits him: the game's list of spheres (Make_ObjColiTbl) leaves his parts out. As its other creatures': the middle
// of the part's model, its longest side's half
constexpr uint32_t kSpheres = 0x520B10;   // by part model, 4 floats
struct Sphere { uint32_t model; float x, y, z, r; };
constexpr Sphere kHisSpheres[] = {
    {0xABB, 3.2f, 0, 0, 4.3f}, {0xAB3, 0.3f, 0, -1.2f, 2.2f}, {0xAB8, 2.2f, -0.25f, 0, 2.9f},                     // chest, head, hips
    {0xAB6, 2.3f, -0.25f, 0.2f, 3.2f}, {0xAB7, 2.3f, -0.25f, -0.2f, 3.2f}, {0xAC0, 2.8f, -0.3f, 0.2f, 3.9f},   // the arms
    {0xAC1, 2.8f, -0.3f, -0.2f, 3.9f}, {0xABC, 1.8f, 0.8f, 0.3f, 2.2f}, {0xABD, 1.8f, 0.8f, -0.3f, 2.2f},
    {0xAB9, 2.5f, -0.2f, 0.2f, 3.7f}, {0xABA, 2.5f, -0.2f, -0.2f, 3.7f}, {0xAB4, 3.7f, -0.2f, 0.2f, 4.3f},     // the legs
    {0xAB5, 3.7f, -0.2f, -0.2f, 4.3f}, {0xAB1, 0.8f, 0.6f, 0.2f, 2.0f}, {0xAB2, 0.8f, 0.6f, -0.2f, 2.0f},
    {0xABE, -0.7f, 0.45f, 0, 1.2f}, {0xABF, -0.7f, 0.45f, 0, 1.2f}};

// his own motion between two of its frames
PagePose own(Runtime& rt, int motion, float f)
{
    const int count = std::max(1, int(rt.mem.u32(G::motion_frame_counts + 4 * uint32_t(motion))));
    const uint32_t data = rt.mem.u32(kMotionData + 4 * uint32_t(motion)), size = ((uint32_t(kJoints) * 48 + 0x7F) >> 5) * 4;
    const int i = std::clamp(int(f), 0, count - 1), j = motion == kWalk ? (i + 1) % count : std::min(i + 1, count - 1);
    return betweenPoses(readPose(rt, data + uint32_t(i) * size, kJoints), readPose(rt, data + uint32_t(j) * size, kJoints), std::clamp(f - float(i), 0.0f, 1.0f));
}

struct Node { int role, parent; bool fromBody; };
const std::vector<Node>& donorTree(Runtime& rt)
{
    static std::vector<Node> v;   // (the program ROM's: always the same)
    if (!v.empty()) return v;
    const auto walk = [&](auto&& self, uint32_t at, int parent, int depth) -> void {
        if (!rt.mem.mapped(at + 0x18) || depth > 16) return;
        const int me = int(rt.mem.u32(at + 0x14));
        if (depth > 0) v.push_back({me, parent, (rt.mem.u32(at + 0x10) & 1) != 0});
        for (uint32_t i = 0, n = std::min(rt.mem.u32(at + 0x18), 16u); i < n; ++i) self(self, rt.mem.u32(at + 0x1C + 4 * i), depth > 0 ? me : 0, depth + 1);
    };
    walk(walk, rt.mem.u32(G::creature_type_headers + 4 * uint32_t(kMrgDonor)), 0, 0);
    return v;
}

// a pose of Simon's on his joints: each part turned against the part before it as Simon's is
PagePose fromDonor(Runtime& rt, const PagePose& d, bool fromBody)
{
    std::array<Turn, kDonorJoints> all{};
    all[0] = turnOf(d.a);
    PagePose p;
    p.root[0] = d.root[0], p.root[1] = d.root[1] * kStand / kSimonStand, p.root[2] = d.root[2];
    std::copy(d.a, d.a + 3, p.a);
    for (const Node& n : donorTree(rt)) {
        if (n.role <= 0 || n.role >= kDonorJoints) continue;
        const uint16_t* a = d.a + n.role * 3;
        const Turn own = turnOf(a), before = all[size_t(n.parent)];
        const bool body = fromBody && n.fromBody;
        all[size_t(n.role)] = body ? own : before * own;
        if (body) anglesOf(before.back() * own, p.a + kMate[n.role] * 3);
        else std::copy(a, a + 3, p.a + kMate[n.role] * 3);
    }
    return p;
}

struct Move { int motion = 0; float at = 0, before = 0; bool steps = false; };   // steps: his feet carry him (else Simon's ground)

Move moveOf(Runtime& rt, uint32_t obj, int motion, int frame, int age)
{
    if (creatureDying(rt, obj)) return {kFall, std::min(float(frame), kFallEnd), std::min(float(frame - 1), kFallEnd), true};
    bool walk = motion == kSimonWalk;
    for (uint32_t i = 0; i < 8; ++i) walk = walk || int(rt.mem.u32(G::enemy_walk_motions_b + 4 * i)) == motion;
    const float count = float(std::max(1u, rt.mem.u32(G::motion_frame_counts + 4 * uint32_t(motion)) - 1)), u = float(frame) / count, v = float(frame - 1) / count;
    if (walk) return {kWalk, u * kWalkLen, v * kWalkLen, true};
    if (motion == kSimonDash) return {kWalk, u * 2 * kWalkLen, v * 2 * kWalkLen, true};
    // (his feet too: on Simon's ground, which sways, he slid back aslant: user 2026-12-30, "walking backwards at an angle")
    if (motion == kSimonBack) return {kWalk, (1 - u) * kWalkLen, (1 - v) * kWalkLen, true};
    if (motion == kSimonStance) return {kShout, float(age % int(kShoutLen)), 0, false};
    if (motion == kSimonLeft || motion == kSimonRight) return {kBlow, float(frame) * kBlowHit / kPunchHit, 0, false};
    if (motion == kSimonRush) return {kBlow, float(frame) * kBlowHit / kRushHit, 0, false};
    return {};
}

float wrapped(float f, int motion) { return motion == kWalk ? f - kWalkLen * std::floor(f / kWalkLen) : f; }
} // namespace

void mrgTables(Runtime& rt)
{
    posePageClear(rt);
    const auto patch = [&](uint32_t at, uint32_t v) {
        rt.survivalPatches_.push_back({at, rt.mem.u32(at)});
        rt.mem.set32(at, v);
    };
    patch(kJointCounts + 4 * uint32_t(kMrgType), uint32_t(kDonorJoints));
    for (const Sphere& s : kHisSpheres) {
        const float v[4] = {s.x, s.y, s.z, s.r};
        for (uint32_t k = 0; k < 4; ++k) patch(kSpheres + s.model * 16 + 4 * k, std::bit_cast<uint32_t>(v[k]));
    }
    // his right upper arm (role 6) has no part class, a second copy of it at the elbow (9) has it
    const uint32_t roles = G::part_roles + uint32_t(kMrgType) * 31 * 8;
    patch(roles + 6 * 8, (rt.mem.u32(roles + 6 * 8) & 0x00FFFFFFu) | 2u << 24);
    patch(roles + 9 * 8, rt.mem.u32(roles + 9 * 8) & 0x00FFFFFFu);
}

bool Runtime::mrg_pose(uint32_t obj)
{
    if (mem.at<int16_t>(obj + 0xCC) != kMrgType || mem.u32(kJointCounts + 4 * uint32_t(kMrgType)) != uint32_t(kDonorJoints) || !posePageMapped(*this))
        return false;
    const int motion = mem.at<int16_t>(obj + 0xD0);
    const uint32_t pose = mem.u32(obj + 0xD8), second = mem.u32(obj + 0x110);
    const bool blending = pose == mem.u32(obj + 0xDC);
    const int frame = blending ? int(mem.at<int16_t>(obj + 0xD4)) : int(mem.at<int16_t>(obj + 0xF4));
    const PoseEntry e = poseEntry(*this, obj, uint32_t(motion) | (creatureDying(*this, obj) ? 0x10000u : 0u));
    const PagePose simon = readPose(*this, pose, kDonorJoints);
    const auto bodyAngles = [&](int m) { return mem.at<uint8_t>(kFromBody + uint32_t(m)) != 0; };
    PagePose p = fromDonor(*this, simon, bodyAngles(motion));
    const Move m = moveOf(*this, obj, motion, std::max(frame, 0), e.age);
    if (m.motion != 0) {
        const float ground[2] = {p.root[0], p.root[2]};
        p = own(*this, m.motion, wrapped(m.at, m.motion));
        if (m.steps && !blending && frame > 0) {   // (the draw moves him by this record's place less the last one of Simon's motion)
            const PagePose q = own(*this, m.motion, wrapped(m.before, m.motion));
            const PagePose last = readPose(*this, motion_frame_record(obj, motion, frame - 1), kDonorJoints);
            // his walk stays in place: his planted foot goes 9.4 back in half of it
            const float step = m.motion == kWalk ? -18.8f / kWalkLen * (m.at - m.before) : p.root[2] - q.root[2];
            p.root[2] = last.root[2] + step, p.root[0] = last.root[0];
        } else {
            p.root[0] = ground[0], p.root[2] = ground[1];
        }
    }
    // a second motion on some parts (a hit while he walks)
    if ((mem.at<uint8_t>(obj + 0x3C6) >> 5) & 1) {
        const PagePose q = fromDonor(*this, readPose(*this, second, kDonorJoints), bodyAngles(mem.at<int16_t>(obj + 0xFE)));
        const auto parts = [&](auto&& self, uint32_t part) -> void {
            const port::a::BodyPart& b = mem.at<port::a::BodyPart>(part);
            if (b.role > 0 && b.role < kJoints && !((b.side_flags >> 5) & 1)) std::copy(q.a + b.role * 3, q.a + b.role * 3 + 3, p.a + b.role * 3);
            for (int i = 0; i < b.child_count; ++i) self(self, mem.u32(b.children.a + 4 * uint32_t(i)));
        };
        const port::a::BodyPart& root = mem.at<port::a::BodyPart>(mem.u32(obj + 0xC8));
        for (int i = 0; i < root.child_count; ++i) parts(parts, mem.u32(root.children.a + 4 * uint32_t(i)));
    }
    drawPose(*this, obj, e, p);
    return true;
}

} // namespace hotd::game
