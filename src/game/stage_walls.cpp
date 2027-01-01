// The Magician's Hand's stage (hordedet): see stage_walls.h
#include "game/stage_walls.h"

#include "assets/arcade_loader.h"
#include "game/runtime.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

namespace hotd::game {

using G = A::G;

namespace {
constexpr uint32_t kZoneListNow = 0x5430B0;    // world_init: the zone lists in use (0 before it ran)
constexpr uint32_t kZoneListPtrs = 0xC0BB0;    // maincpu: each chapter's zone lists
constexpr uint32_t kZoneListSize = 0x32, kMaxZones = 64;
}

void StageWalls::build(const Runtime& rt, int stage)
{
    const auto t0 = std::chrono::steady_clock::now();
    stage_ = stage;
    walls_ = RagdollWalls{};
    objOfIndex_.clear();
    std::vector<ArcadeWorldPiece> pieces;
    std::string err;
    if (rt.regionsDir.empty() || !arcadeWorldGeometry(rt.regionsDir, stage, pieces, err)) {
        if (rt.log)
            rt.log("weapons: no stage walls for chapter " + std::to_string(stage + 1) + (err.empty() ? "" : ": " + err));
        stage_ = -1;
        return;
    }
    // each placement's triangles as the view's ragdoll walls had them: standing ones (|normal y| < 0.6) walls, the
    // lying ones ground; degenerate ones left out; their box
    size_t walls = 0, floors = 0;
    for (const ArcadeWorldPiece& pc : pieces) {
        RagdollWalls::Obj o;
        o.lo[0] = o.lo[1] = o.lo[2] = 1e30f, o.hi[0] = o.hi[1] = o.hi[2] = -1e30f;
        for (size_t v = 0; v + 8 < pc.tris.size(); v += 9) {
            const float* p = &pc.tris[v];
            const float e1[3] = {p[3] - p[0], p[4] - p[1], p[5] - p[2]}, e2[3] = {p[6] - p[0], p[7] - p[1], p[8] - p[2]};
            const float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
            const float nl = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (!(nl >= 1e-4f))
                continue;
            std::vector<float>& to = std::abs(n[1]) / nl >= 0.6f ? o.floors : o.tris;
            to.insert(to.end(), p, p + 9);
            for (int i = 0; i < 3; ++i)
                to.push_back(n[i] / nl);
            for (int k = 0; k < 3; ++k)
                for (int i = 0; i < 3; ++i)
                    o.lo[i] = std::min(o.lo[i], p[k * 3 + i]), o.hi[i] = std::max(o.hi[i], p[k * 3 + i]);
        }
        if (o.tris.empty() && o.floors.empty())
            continue;
        walls += o.tris.size() / 12, floors += o.floors.size() / 12;
        if (size_t(pc.romIndex) >= objOfIndex_.size())
            objOfIndex_.resize(size_t(pc.romIndex) + 1, -1);
        objOfIndex_[size_t(pc.romIndex)] = int(walls_.objs.size());
        walls_.objs.push_back(std::move(o));
    }
    walls_.statics = walls_.objs.size();
    buildMs_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    if (rt.log) {
        char b[160];
        std::snprintf(b, sizeof b, "weapons: chapter %d's stage walls: %zu triangles, ground %zu, in %zu world objects (%.1f ms)", stage + 1,
                      walls, floors, walls_.objs.size(), buildMs_);
        rt.log(b);
    }
}

const RagdollWalls* StageWalls::get(const Runtime& rt)
{
    const int chapter = rt.mem.at<int8_t>(G::chapter);
    const int stage = chapter >= 0 && chapter < 4 ? chapter : -1;   // (the chapters past 4: the PC's own worlds, none)
    if (stage < 0)
        return nullptr;
    if (stage != stage_)
        build(rt, stage);
    if (stage_ < 0)
        return nullptr;
    // this frame's draw zone (world_draw_task 0x4B300): the list world_init chose, else the chapter's own
    walls_.active.clear();
    const uint32_t zone = rt.mem.at<uint8_t>(G::draw_zone);
    uint32_t lists = rt.mem.u32(kZoneListNow);
    if (lists == 0)
        lists = rt.mem.u32(kZoneListPtrs + uint32_t(stage) * 4);
    if (zone >= kMaxZones || lists == 0) {   // (no zone list: the whole world, as the view drew it)
        for (size_t i = 0; i < walls_.objs.size(); ++i)
            walls_.active.push_back(int(i));
        return &walls_;
    }
    for (uint32_t k = 0; k < kZoneListSize; ++k) {
        const uint8_t i = rt.mem.at<uint8_t>(lists + zone * kZoneListSize + k);
        if (i == 0xFF)
            break;
        if (i < objOfIndex_.size() && objOfIndex_[i] >= 0)
            walls_.active.push_back(objOfIndex_[i]);
    }
    return &walls_;
}

} // namespace hotd::game
