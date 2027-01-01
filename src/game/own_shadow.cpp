#include "game/own_shadow.h"

#include "assets/mods.h"
#include "game/survival.h"

#include <algorithm>
#include <cstdlib>

namespace hotd::game {

namespace {
constexpr uint32_t kShadowModels = 0x14BA80;   // per type: 0 (the part's own model) or a table by the part's role
}

void blackShadow(DrawModel& d)
{
    d.fade = std::min<uint8_t>(d.fade, 4);
    d.ownFade = std::min<uint8_t>(d.ownFade, 4);
}

void cutShadowModels(Runtime& rt)
{
    for (const SurvivalCut& c : survivalCuts()) {
        const uint32_t at = kShadowModels + 4 * uint32_t(c.type);
        if (rt.mem.u32(at) == 0) continue;
        rt.survivalPatches_.push_back({at, rt.mem.u32(at)});
        rt.mem.set32(at, 0);
    }
}

bool Runtime::cutCreature(int type) const
{
    if (survivalPatches_.empty()) return false;
    for (const SurvivalCut& c : survivalCuts())
        if (c.type == type) return true;
    return false;
}

void cutShadowFrame(Runtime& rt)
{
    if (rt.survivalPatches_.empty()) return;
    for (DrawModel& d : rt.drawList) {
        if (!d.shadow || d.body == 0 || !rt.mem.mapped(d.body + 0xCC)) continue;
        if (rt.cutCreature(rt.mem.at<int16_t>(d.body + 0xCC))) blackShadow(d);
    }
}

void PartShadows::frame(const Runtime& rt)
{
    static const bool off = std::getenv("HOTD_RIG_BODY_SHADOW") != nullptr;   // (testing: as before)
    if (const int now = int(texturePacks().generation()); now != seen_) {
        seen_ = now;
        for (auto& m : models_) m.clear();
        if (!off)
            for (const ModPack& p : texturePacks().active())
                for (const ModPack::ModelRepl& m : p.modelRepls) {
                    if (m.targets & 2) models_[0].insert(m.id);
                    if (m.targets & 1) models_[1].insert(m.id);
                }
    }
    drawn_.clear();
    if (!any()) return;
    for (const DrawModel& d : rt.drawList)
        if (!d.shadow && d.body != 0 && d.part != 0) drawn_.emplace(std::pair{d.body, d.part}, d.model);
}

uint32_t PartShadows::modelFor(const DrawModel& shadow, bool pc) const
{
    const std::set<uint32_t>& of = models_[pc ? 1 : 0];
    if (of.empty() || shadow.body == 0 || shadow.part == 0 || shadow.hotd1Look || of.count(shadow.model)) return 0;
    const auto d = drawn_.find({shadow.body, shadow.part});
    return d != drawn_.end() && of.count(d->second) ? d->second : 0;
}

} // namespace hotd::game
