#include "game/cut_gore.h"

#include "assets/mods.h"
#include "game/cut_stump.h"
#include "game/cut_wounds.h"
#include "game/mrg_moves.h"
#include "game/runtime.h"
#include "game/survival.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <vector>

namespace hotd::game {

namespace {
using G = port::A::G;
constexpr int kSyndy = 10, kDebu = 12, kDisiprin = 52, kBaba = 66;
constexpr uint32_t kKeep = 0x7B0;   // part_hit: a wound that leaves the part its model
// what is left of a part once its wounds are through (cut_wounds.h), by class: 1 the head, 4 / 5 the forearms, 6 / 7 the
// hands. The game's own arms (PartRole +4, every zombie's): a forearm's last wound takes the hand with it, an upper arm's the
// forearm (cutGoreSevers); the forearm's stump only where it has no wound
struct Row { int cls; uint32_t stump; };
constexpr Row kRows[] = {{1, kStumpRight}, {4, kStumpRight}, {5, kStumpLeft}, {6, kStumpRight}, {7, kStumpLeft}};
// the stumps are the zombies' wrists': as thick as each one's neck and arms, and out of the hole by so much of their length
struct Fit { float neck, arm; };
Fit fitOf(int type) { return type == kMrgType ? Fit{3.4f, 3.8f} : type == kBaba ? Fit{1.4f, 1.5f} : type == kSyndy ? Fit{1.3f, 1.6f} : Fit{1.0f, 1.4f}; }
constexpr float kOut = 0.25f, kIn = 0.45f;   // (the neck; an arm: into what is left of it, no gap)
int gSeen = 0, gHang = 0;
} // namespace

int cutGoreSeen() { return gSeen; }
int cutArmsHang() { return gHang; }

bool cutGoreType(int type) { return type == kSyndy || type == kDisiprin || type == kBaba || type == kMrgType; }

// the game's own severing takes one of a chest's parts a shot, the head first: an arm hung in the air over the torn chest until two
// more shots, or on the dead for good (2026-12-30, seen while filming them). The zombies' chests have a routine that takes all three
bool Runtime::cut_chest_torn(int type)
{
    static const char* const mutant = survivalEnv("MUTANT");   // (testing: armshang, one a shot as before)
    static const bool one = mutant && std::strstr(mutant, "armshang");
    return !one && !survivalPatches_.empty() && cutGoreType(type);
}

uint32_t cutGoreStump(int type, int cls)
{
    if (!cutGoreType(type) || (type == kSyndy && (cls == 5 || cls == 7))) return 0;   // (the arm with her hammer)
    for (const Row& r : kRows)
        if (r.cls == cls) return r.stump;
    return 0;
}

bool cutGoreSevers(int type, int cls)
{
    if (!cutGoreType(type)) return false;   // (Syndy's arm with the hammer too, the hammer with it: user 2026-12-30)
    return cls == 1 || cls == 8 || (cls >= 2 && cls <= 5);
}

void cutGoreFit(int type, int cls, float* rot, float* pos)
{
    float k = cls == 1 ? fitOf(type).neck : fitOf(type).arm, out = cls == 1 ? kOut : -kIn;
    static const char* const test = std::getenv("HOTD_NECK_FIT");   // (testing: "thickness,out" of the neck's stump)
    if (test && cls == 1) std::sscanf(test, "%f,%f", &k, &out);
    for (int i = 0; i < 9; ++i) rot[i] *= k;
    for (int i = 0; i < 3; ++i) pos[i] += rot[i] * out;
}

void cutGoreTables(Runtime& rt)
{
    static const char* const mutant = survivalEnv("MUTANT");   // (testing: nogore, whole as before)
    if (mutant && std::strstr(mutant, "nogore")) return;
    const auto patch = [&](uint32_t at, uint32_t v) {
        rt.survivalPatches_.push_back({at, rt.mem.u32(at)});
        rt.mem.set32(at, v);
    };
    const auto word = [&](uint32_t table, uint32_t t, int cls, uint32_t step, uint32_t v) {   // [type][class][step], two bytes each
        const uint32_t at = table + (t << 8) + (uint32_t(cls) << 4) + 2 * step, low = at & ~3u, shift = (at & 2) * 8;
        patch(low, (rt.mem.u32(low) & ~(0xFFFFu << shift)) | v << shift);
    };
    // Debu's head (user 2026-12-29: his own wound, then his launch counterpart's): Bentley's between his own and its coming off
    {
        const uint32_t row = G::part_replacement + (uint32_t(kDebu) << 9) + (1u << 5);
        patch(row + 4, kBentleyHead), patch(row + 8, 1), patch(row + 12, 0);
        word(G::part_hit_points, kDebu, 1, 1, 1), word(G::part_hit_points, kDebu, 1, 2, 1), word(G::part_hit_points, kDebu, 1, 3, 0xFFFF);
        for (uint32_t step = 1; step <= 3; ++step)
            if (rt.mem.at<uint16_t>(G::part_damage_table + (uint32_t(kDebu) << 8) + (1u << 4) + 2 * step) == 0)
                word(G::part_damage_table, kDebu, 1, step, rt.mem.at<uint16_t>(G::part_damage_table + (uint32_t(kDebu) << 8) + (1u << 4) + 2 * step - 2));
        const uint32_t at = G::part_blow_off_step + uint32_t(kDebu), low = at & ~3u, shift = (at & 3) * 8;
        if (const uint32_t was = rt.mem.at<uint8_t>(at); was != 0) patch(low, (rt.mem.u32(low) & ~(0xFFu << shift)) | (was + 1) << shift);
    }
    for (const int type : {kSyndy, kDisiprin, kBaba, kMrgType}) {
        const uint32_t t = uint32_t(type);
        int life = 0;
        for (const SurvivalCut& c : survivalCuts())
            if (c.type == type) life = c.life;
        for (int cls = 1; cls < 16; ++cls) {
            const int wounds = cutWoundSteps(type, cls);
            const uint32_t stump = wounds > 0 && (cls == 4 || cls == 5) ? 0 : cutGoreStump(type, cls), c = uint32_t(cls), last = uint32_t(wounds) + (stump ? 1 : 0);
            if (last == 0) continue;
            // the chest: its wounds spread over the shots he lives through, the last as he dies: it takes all above it with it
            const int hurts = std::max(int(rt.mem.at<uint16_t>(G::part_damage_table + (t << 8) + (c << 4))), 1), shots = cls == 8 ? (life + hurts - 1) / hurts : wounds;
            // (the first shows at once: user 2026-12-30, "Baba hit in the chest shows no damage")
            static const bool late = mutant && std::strstr(mutant, "latewound");   // (testing: as before)
            const auto until = [&](uint32_t step) { return cls == 8 && (step > 1 || late) ? std::max(int(step), (shots * int(step) + wounds / 2) / std::max(wounds, 1)) : int(step); };   // (shots before this wound is through)
            for (uint32_t step = 0; step <= last; ++step) {
                patch(G::part_replacement + (t << 9) + (c << 5) + 4 * step, step < uint32_t(wounds) ? kKeep : step < last ? stump : 0);
                if (step > 0) word(G::part_hit_points, t, cls, step, step < last ? uint32_t(std::max(until(step + 1) - until(step), 1)) + (type == kMrgType && cls == 1 && step + 1 == last && !late ? 1u : 0u) : 0xFFFFu);
                if (step > 0)   // (a wounded part hurts no less)
                    if (const uint32_t at = G::part_damage_table + (t << 8) + (c << 4) + 2 * step; rt.mem.at<uint16_t>(at) == 0) word(G::part_damage_table, t, cls, step, rt.mem.at<uint16_t>(at - 2));
            }
            for (uint32_t role = 1; role < 31; ++role) {
                // PartRole: +2 the shots to the next step, +3 class, +4 sever (2: what hangs on it falls off, it stays, torn)
                const uint32_t at = G::part_roles + (t * 31 + role) * 8;
                if ((rt.mem.u32(at) == 0 && rt.mem.u32(at + 4) == 0) || rt.mem.u32(at) >> 24 != c) continue;
                // (MrG's head: a shot more, before it comes off, so that it does not come off him alive; he has 320 hit points)
                patch(at, (rt.mem.u32(at) & 0xFF00FFFFu) | (type == kMrgType && cls == 1 && late ? 2u : uint32_t(std::max(until(1), 1))) << 16);
                patch(at + 4, (rt.mem.u32(at + 4) & 0xFFFFFF00u) | (cutGoreSevers(type, cls) && last > 0 ? 2u : 0u));
            }
        }
    }
}

namespace {
int typeOf(const Runtime& rt, const DrawModel& d) { return d.body != 0 && d.part != 0 && rt.mem.mapped(d.body + 0xCC) && rt.mem.mapped(d.part + 0x78) ? rt.mem.at<int16_t>(d.body + 0xCC) : -1; }
// a mod's model stands in for this part: a wound cut to the game's own shape would hang off it (the mod's own wounds then)
bool moddedPart(uint32_t model)
{
    static int seen = -1;
    static std::set<uint32_t> models;
    if (const int now = int(texturePacks().generation()); now != seen) {
        seen = now, models.clear();
        for (const ModPack& p : texturePacks().active())
            for (const ModPack::ModelRepl& m : p.modelRepls)
                if (m.targets & 2) models.insert(m.id);
    }
    return models.count(model) != 0;
}
int classOf(const Runtime& rt, int type, const DrawModel& d)
{
    // (a part that came off and was freed after its draw: its memory is no part any more)
    const uint32_t role = uint32_t(rt.mem.at<port::a::BodyPart>(d.part).role);
    return role < 31 ? int(rt.mem.u32(G::part_roles + (uint32_t(type) * 31 + role) * 8) >> 24) : 0;
}
// the end made for this neck or forearm (cut_stump.h) where that part is drawn, once all that moves the bodies' draws is through
std::set<uint32_t> ownStumps(Runtime& rt)   // the bodies without their head
{
    std::set<uint32_t> headless;
    for (DrawModel& d : rt.drawList) {
        if (d.model != kStumpRight && d.model != kStumpLeft) continue;
        const int type = typeOf(rt, d), cls = cutGoreType(type) ? classOf(rt, type, d) : 0;
        const uint32_t own = cutStumpModel(type, cls);
        if (own == 0) continue;
        const auto on = std::find_if(rt.drawList.begin(), rt.drawList.end(), [&](const DrawModel& o) { return !o.shadow && o.body == d.body && o.part != 0 && classOf(rt, type, o) == cutStumpOn(cls); });
        if (on == rt.drawList.end()) {
            cutGoreFit(type, cls, d.m, d.m + 9);
            continue;
        }
        std::copy(std::begin(on->m), std::end(on->m), std::begin(d.m));
        d.model = own, d.charLook = uint8_t(cutStumpDonor(type, cls) + 1);
        if (cls == 1) headless.insert(d.body);
    }
    return headless;
}
// MrG's right arm once it is torn: what the game still draws below it (cut_stump.h)
void armsTorn(Runtime& rt)
{
    std::set<uint32_t> torn;
    for (const DrawModel& d : rt.drawList)
        if (const int type = typeOf(rt, d); type == kMrgType && !d.shadow && classOf(rt, type, d) == 2 && rt.mem.at<port::a::BodyPart>(d.part).w78 > 0) torn.insert(d.body);
    if (torn.empty()) return;
    std::erase_if(rt.drawList, [&](const DrawModel& d) {
        return torn.count(d.body) != 0 && typeOf(rt, d) == kMrgType && (cutArmGone(kMrgType, classOf(rt, kMrgType, d), d.model) || d.model == cutStumpModel(kMrgType, 6));
    });
}
// Lubin without his head: Rubin's bloody neck on his chest
void necksOpen(Runtime& rt, std::vector<DrawModel>& out)
{
    std::set<uint32_t> heads;
    for (const DrawModel& d : rt.drawList)
        if (typeOf(rt, d) == kLubin && !d.shadow && classOf(rt, kLubin, d) == 1) heads.insert(d.body);
    for (const DrawModel& d : rt.drawList) {
        if (d.shadow || !cutNeckShows(typeOf(rt, d), d.model) || heads.count(d.body)) continue;
        out.push_back(d);
        out.back().model = cutStumpModel(kLubin, 1), out.back().charLook = uint8_t(cutStumpDonor(kLubin, 1) + 1);
    }
}
} // namespace

void cutGoreFrame(Runtime& rt)
{
    if (rt.survivalPatches_.empty()) return;
    for (DrawModel& d : rt.drawList)
        if (d.model == kStumpRight || d.model == kStumpLeft)
            if (const int type = typeOf(rt, d); cutGoreType(type)) {
                const int cls = classOf(rt, type, d);
                gSeen |= 1 << cls;
                if (cutStumpModel(type, cls) == 0) cutGoreFit(type, cls, d.m, d.m + 9);   // (else: ownStumps)
            }
}

void cutWoundsFrame(Runtime& rt)
{
    if (rt.survivalPatches_.empty()) return;
    std::set<uint32_t> torn;
    for (const DrawModel& d : rt.drawList)
        if (const int type = typeOf(rt, d); cutGoreType(type) && !d.shadow && classOf(rt, type, d) == 8 && rt.mem.at<port::a::BodyPart>(d.part).w78 >= cutWoundSteps(type, 8)) torn.insert(d.body);
    gHang += std::any_of(rt.drawList.begin(), rt.drawList.end(), [&](const DrawModel& d) {
        if (d.shadow || torn.count(d.body) == 0 || typeOf(rt, d) < 0) return false;
        const int role = rt.mem.at<port::a::BodyPart>(d.part).role;
        return role == 3 || role == 6;
    });
    std::vector<DrawModel> wounds;
    const std::set<uint32_t> headless = ownStumps(rt);
    armsTorn(rt), necksOpen(rt, wounds);
    for (DrawModel& d : rt.drawList) {
        if (d.shadow || d.model == kStumpRight || d.model == kStumpLeft || (d.model & 0xFFFF0000u) == kCutWound) continue;
        const int type = typeOf(rt, d);
        if (!cutGoreType(type) || moddedPart(d.model)) continue;
        const int cls = classOf(rt, type, d), step = std::min(int(rt.mem.at<port::a::BodyPart>(d.part).w78), cutWoundSteps(type, cls));
        if (step <= 0) continue;
        gSeen |= 1 << (16 + cls);
        wounds.push_back(d);
        wounds.back().model = cutWoundModel(type, cls, step);
        wounds.back().charLook = uint8_t((cls == 8 ? cutWoundDonor(type, cls, step) : cutWoundDonor(type, cls)) + 1);   // (in the donor's texture area and colors)
        d.model = cutSkinModel(type, cls, step);
        for (const SurvivalCut& c : survivalCuts())
            if (c.type == type) rt.actorAreas[d.model] = c.area;
    }
    for (DrawModel& d : rt.drawList)
        if (const uint32_t own = d.model == kMrgHips ? kPlainHips : d.model == kBabaHips ? kOpenHips : 0; own != 0 && !d.shadow && torn.count(d.body) != 0) {
            if (const auto area = rt.actorAreas.find(d.model); area != rt.actorAreas.end()) rt.actorAreas[own] = area->second;
            d.model = own;
        }
    for (DrawModel& d : rt.drawList) {   // (Disiprin's long neck)
        if (d.shadow || headless.count(d.body) == 0) continue;
        const uint32_t low = cutLowNeck(typeOf(rt, d), d.model);
        if (low == 0) continue;
        if (const auto area = rt.actorAreas.find(d.model); area != rt.actorAreas.end()) rt.actorAreas[low] = area->second;
        d.model = low;
    }
    rt.drawList.insert(rt.drawList.end(), wounds.begin(), wounds.end());
}

} // namespace hotd::game
