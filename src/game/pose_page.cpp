#include "game/pose_page.h"

#include "game/pose_math.h"
#include "game/runtime.h"

#include <bit>

namespace hotd::game {

namespace {
// an entry: the body, its serial, its move, the move's age; at kFrom the pose the move began from, at kLast the last one
constexpr uint32_t kPage = 0x7E5000, kPageSize = 0x1000, kEntry = 0x110, kEntries = 14, kOut = kPage + 0xF00;
constexpr uint32_t kFrom = 0x10, kLast = 0x90;
constexpr uint32_t kBefore = kPage + 0xF80;   // a word an entry: the move before

void writePose(Runtime& rt, uint32_t at, const PagePose& p)
{
    for (uint32_t k = 0; k < 3; ++k) rt.mem.set32(at + 4 * k, std::bit_cast<uint32_t>(p.root[k]));
    for (uint32_t k = 0; k < uint32_t(kPoseJoints) * 3; ++k) rt.mem.at<uint16_t>(at + 0xC + 2 * k) = p.a[k];
}
} // namespace

PagePose readPose(const Runtime& rt, uint32_t at, int joints)
{
    PagePose p;
    for (uint32_t k = 0; k < 3; ++k) p.root[k] = rt.mem.f32(at + 4 * k);
    for (uint32_t k = 0; k < uint32_t(joints) * 3; ++k) p.a[k] = rt.mem.at<uint16_t>(at + 0xC + 2 * k);
    return p;
}

PagePose betweenPoses(const PagePose& p, const PagePose& q, float t)
{
    PagePose o;
    for (int k = 0; k < 3; ++k) o.root[k] = p.root[k] + (q.root[k] - p.root[k]) * t;
    for (int k = 0; k < kPoseJoints * 3; ++k) o.a[k] = angleBetween(p.a[k], q.a[k], t);
    return o;
}

void posePageClear(Runtime& rt)
{
    if (!rt.mem.mapped(kPage)) rt.mem.map(kPage, kPageSize);
    for (uint32_t i = 0; i < kPageSize; i += 4) rt.mem.set32(kPage + i, 0);
}
bool posePageMapped(const Runtime& rt) { return rt.mem.mapped(kPage); }

PoseEntry poseEntry(Runtime& rt, uint32_t obj, uint32_t move)
{
    auto& mem = rt.mem;
    const uint32_t serial = mem.u32(obj + 8);
    const auto gone = [&](uint32_t e) { const uint32_t t = mem.u32(e); return t == 0 || mem.u32(t + 8) != mem.u32(e + 4); };
    uint32_t e = 0, free = kPage;
    for (uint32_t i = 0; i < kEntries && !e; ++i) {
        const uint32_t q = kPage + i * kEntry;
        if (mem.u32(q) == obj && mem.u32(q + 4) == serial) e = q;
        else if (gone(q) && !gone(free)) free = q;
    }
    const bool fresh = e == 0;
    if (fresh) e = free, mem.set32(e, obj), mem.set32(e + 4, serial);
    int age = int(mem.u32(e + 0xC)) + 1;
    if (fresh || mem.u32(e + 8) != move) {
        for (uint32_t k = 0; k < 0x80; k += 4) mem.set32(e + kFrom + k, mem.u32(e + kLast + k));
        age = fresh ? kPoseBlend : 0;
        mem.set32(kBefore + (e - kPage) / kEntry * 4, fresh ? 0 : mem.u32(e + 8));
    }
    mem.set32(e + 8, move), mem.set32(e + 0xC, uint32_t(age));
    return {e, age, mem.u32(kBefore + (e - kPage) / kEntry * 4)};
}

PoseEntry poseSeen(const Runtime& rt, uint32_t obj)
{
    if (!posePageMapped(rt)) return {};
    for (uint32_t i = 0; i < kEntries; ++i)
        if (const uint32_t e = kPage + i * kEntry; rt.mem.u32(e) == obj && rt.mem.u32(e + 4) == rt.mem.u32(obj + 8))
            return {e, int(rt.mem.u32(e + 0xC)), rt.mem.u32(kBefore + i * 4)};
    return {};
}

void drawPose(Runtime& rt, uint32_t obj, const PoseEntry& e, PagePose p)
{
    if (e.age < kPoseBlend) {
        const float x = p.root[0], z = p.root[2];
        p = betweenPoses(readPose(rt, e.at + kFrom, kPoseJoints), p, float(e.age + 1) / float(kPoseBlend + 1));
        p.root[0] = x, p.root[2] = z;
    }
    writePose(rt, e.at + kLast, p);
    writePose(rt, kOut, p);
    rt.poseKept_[0] = obj, rt.poseKept_[1] = rt.mem.u32(obj + 0xD8), rt.poseKept_[2] = rt.mem.u32(obj + 0x110);
    rt.mem.set32(obj + 0xD8, kOut), rt.mem.set32(obj + 0x110, kOut);
}

void Runtime::pose_own_done(uint32_t obj)
{
    if (poseKept_[0] != obj || obj == 0) return;
    mem.set32(obj + 0xD8, poseKept_[1]), mem.set32(obj + 0x110, poseKept_[2]);
    poseKept_[0] = 0;
}

} // namespace hotd::game
