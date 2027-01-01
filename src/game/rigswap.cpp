// Rig swaps in the game's view (rigswap, 2026-12-19). See rigswap.h and docs/rigged_characters.md.
#include "game/rig_gap.h"
#include "game/rigswap.h"

#include "assets/mod_log.h"
#include "assets/mods.h"
#include "game/cosmods.h"
#include "game/modchars.h"
#include "game/packparts.h"
#include "game/ragdoll.h"
#include "game/wound_stage.h"
#include "render/renderer.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <mutex>

namespace hotd::game {

namespace {
// a rig's match-log line to mods.log: INFO: unless the rig marked it as a problem (rig.h kLogProblem)
static void logRigLine(const std::string& prefix, const std::string& l)
{
    if (!l.empty() && l[0] == rig::kLogProblem) modlog::warn("%s%s", prefix.c_str(), l.c_str() + 1);
    else modlog::note("%s%s", prefix.c_str(), l.c_str());
}


struct Who { const char* name; std::vector<int> types; };
// the names (docs/rigged_characters.md "What a rig replaces"): the people (the players' 20-node family) and the
// human-bodied creatures (the zombies' 18-node family); the bosses are not offered (their own parts and hooks)
const std::vector<Who>& who()
{
    static const std::vector<Who> w = {
        {"rogan", {2, 14}}, {"g", {13, 15}}, {"players", {2, 14, 13, 15}}, {"sophie", {34}}, {"sophie_zombie", {67}},
        {"curien", {60, 78}}, {"researcher", {17, 19, 20, 21, 22, 49}}, {"researcher_woman", {23, 25, 26, 27}},
        {"hostages", {17, 19, 20, 21, 22, 49, 23, 25, 26, 27}},
        {"sam", {11}}, {"neil", {28}}, {"cyril", {29}}, {"simon", {16}}, {"kageo", {24, 61, 86}}, {"bourbon", {57, 62, 73}},
        {"ebitan", {3}}, {"harris", {47, 31, 71, 77}}, {"burner", {84, 85}}, {"taalu", {82, 83}}, {"bentley", {33, 45, 51, 65, 72, 89}},
        {"gilmore", {32, 58, 63, 74}}, {"samson", {30}}, {"robert", {53}}, {"syndy", {10}}, {"debu", {12}}, {"neozom", {56}},
        {"disiprin", {52}},
        // rigfix (item 6): the bosses, node by node (rig.h fitNodes; by name only: type<N> still refuses them)
        {"chariot", {35, 36}}, {"hangedman", {50, 55, 69}}, {"hermit", {64}}, {"magician", {76}},
        {"zombies", {3, 10, 11, 12, 16, 24, 28, 29, 30, 31, 32, 33, 45, 47, 51, 52, 53, 56, 57, 58, 61, 62, 63, 65, 71, 72, 73, 74, 77, 82, 83, 84, 85, 86, 89}},
    };
    return w;
}
constexpr int kBossTypes[] = {35, 36, 50, 55, 64, 69, 76};

} // namespace

std::vector<int> rigTypesOf(const std::string& name)
{
    for (const Who& w : who())
        if (name == w.name) return w.types;
    if (name.rfind("type", 0) == 0 && name.size() > 4 && name.find_first_not_of("0123456789", 4) == std::string::npos) {
        const int t = std::atoi(name.c_str() + 4);
        if (std::find(std::begin(kBossTypes), std::end(kBossTypes), t) != std::end(kBossTypes)) return {};
        return {t};
    }
    return {};
}

const std::vector<std::string>& rigNames()
{
    static const std::vector<std::string> n = [] {
        std::vector<std::string> v;
        for (const Who& w : who()) v.push_back(w.name);
        return v;
    }();
    return n;
}

void RigSwap::sayOnce(const std::string& key, const std::string& line)
{
    if (said_.insert(key).second) modlog::warnStr("mods: " + line);
}

void RigSwap::noteOnce(const std::string& key, const std::string& line)
{
    if (said_.insert(key).second) modlog::noteStr("mods: " + line);
}

namespace {
std::mutex gWarmTypesMu;
std::vector<int> gWarmTypes;
} // namespace

void setRigWarmTypes(std::vector<int> types)
{
    std::lock_guard<std::mutex> lk(gWarmTypesMu);
    gWarmTypes = std::move(types);
}

void warmRigTypes(const CreatureAnimations& anim)
{
    std::vector<int> types;
    {
        std::lock_guard<std::mutex> lk(gWarmTypesMu);
        types = gWarmTypes;
    }
    if (!anim.loaded()) return;
    for (int t : types)
        if (t >= 0 && t < anim.typeCount()) rig::buildGameRig(anim, t);
}

static uint64_t gLoadNs = 0, gGameNs = 0, gFitNs = 0;   // (menulag: HOTD_RIG_LOAD_TIMING)
void RigSwap::load(const CreatureAnimations& anim)
{
    gLoadNs = gGameNs = gFitNs = 0;
    const uint64_t t0 = SDL_GetTicksNS();
    struct Say { const uint64_t& t0; ~Say() { if (std::getenv("HOTD_RIG_LOAD_TIMING")) SDL_Log("rigswap: load %.0f ms (files and builds %.0f, the game's skeletons %.0f, fits %.0f)", double(SDL_GetTicksNS() - t0) / 1e6, double(gLoadNs) / 1e6, double(gGameNs) / 1e6, double(gFitNs) / 1e6); } } say{t0};
    rigs_.clear();
    rigOfType_.clear();
    games_.clear();
    anim_ = &anim;
    if (!anim.loaded() || std::getenv("HOTD_NO_MODS")) return;
    int index = 0;
    for (const ModPack& p : texturePacks().active())
        for (const ModPack::RigRepl& rg : p.rigs) {
            const int ri = index++;
            rigs_.emplace_back();
            if (ri >= kMaxRigs) { modlog::warn("mods: %s: rig: %s: more than %d rigs (left out)", p.id.c_str(), rg.file.c_str(), kMaxRigs); continue; }
            // the types it replaces (human-bodied ones only), the first rig for a type wins
            std::vector<int> types;
            for (const std::string& n : rg.replaces) {
                const std::vector<int> t = rigTypesOf(n);
                if (t.empty()) modlog::warn("mods: %s: rig: replaces %s: not a character name (docs/rigged_characters.md lists them)", p.id.c_str(), n.c_str());
                types.insert(types.end(), t.begin(), t.end());
            }
            if (types.empty()) {
                types = rigTypesOf("rogan");
                modlog::warn("mods: %s: rig: %s: no character named: it replaces Rogan (replaces = <name> in mod.ini, or name the file rig\\<name>.glb)",
                        p.id.c_str(), rg.file.c_str());
            }
            std::vector<int> ok;
            float fz = 0;
            for (int t : types) {
                if (t < 0 || t >= anim.typeCount() || rigOfType_.count(t)) continue;
                const Skeleton& sk = anim.skeleton(t);
                auto cls = [&](int joint) { return anim.partClass(t, joint); };
                if (!rig::humanBodied(sk, cls))   // rigfix (item 6): node by node (fitNodes below)
                    modlog::note("mods: %s: rig: type %d is not human-bodied: matched node by node", p.id.c_str(), t);
                if (!games_.count(t)) {
                    const uint64_t tg0 = SDL_GetTicksNS();
                    games_[t] = rig::buildGameRig(anim, t);
                    gGameNs += SDL_GetTicksNS() - tg0;
                    if (games_[t].standMotion < 0) modlog::warn("mods: rig: type %d: no standing frame among its motions: its rest pose is used (the rig may lie wrong)", t);
                }
                if (fz == 0) fz = games_[t].forwardZ;
                ok.push_back(t);
            }
            if (ok.empty()) continue;
            auto r = std::make_unique<Rig>();
            r->mod = p.id, r->file = rg.file;
            for (const std::string& k : rg.keep) {
                bool known = false;
                for (int role = 0; role < rig::kRoles; ++role)
                    if (k == rig::roleName(role)) r->keep[size_t(role)] = known = true;
                if (!known) modlog::warn("mods: %s: rig: %s: keep = %s: not a part (docs/rigged_characters.md)", p.id.c_str(), rg.file.c_str(), k.c_str());
            }
            rig::RigOptions opt;
            opt.scale = rg.scale;
            std::copy(rg.rotation, rg.rotation + 3, opt.rotation);
            opt.joints = rg.joints;
            opt.variants = rg.variants;
            opt.roll = rg.roll, opt.fold = rg.fold, opt.blend = rg.blend;
            opt.attach = rg.attach;
            std::string err;
            const uint64_t tl0 = SDL_GetTicksNS();
            const bool loaded = rig::loadRig(rg.file, opt, fz, r->model, err);
            gLoadNs += SDL_GetTicksNS() - tl0;
            if (!loaded) {
                modlog::warn("mods: %s: rig: %s (the characters keep their own parts)", p.id.c_str(), err.c_str());
                continue;
            }
            modlog::note("mods: %s: rig: %s: %zu joints, %zu triangles, replaces %zu types (HIGHLY EXPERIMENTAL). The matching, mod.ini-ready:",
                    p.id.c_str(), rg.file.c_str(), r->model.bones.size(), r->model.bind.size() / 3, ok.size());
            for (const std::string& l : r->model.log) logRigLine("mods: " + p.id + ": rig:   ", l);
            // step 2: anim.<game motion> = <clip>: the motion by its developers' name (with or without MO_) or number
            for (const auto& [motion, clipName] : rg.anims) {
                int m = -1;
                if (!motion.empty() && motion.find_first_not_of("0123456789") == std::string::npos) m = std::atoi(motion.c_str());
                for (int k = 0; k < anim.motionCount() && m < 0; ++k) {
                    std::string nm = anim.motionName(k);
                    for (char& ch : nm) ch = char(std::tolower(static_cast<unsigned char>(ch)));
                    if (nm == motion || nm == "mo_" + motion) m = k;
                }
                int clip = -1;
                const auto& clips = r->model.skin->clips;
                for (size_t c = 0; c < clips.size(); ++c) {
                    std::string a = clips[c].name, b = clipName;
                    for (char& ch : a) ch = char(std::tolower(static_cast<unsigned char>(ch)));
                    for (char& ch : b) ch = char(std::tolower(static_cast<unsigned char>(ch)));
                    if (a == b) clip = int(c);
                }
                if (m < 0 || m >= anim.motionCount()) modlog::warn("mods: %s: rig: anim.%s: not a game motion (rigs_clips.tsv lists them)", p.id.c_str(), motion.c_str());
                else if (clip < 0) modlog::warn("mods: %s: rig: anim.%s = %s: the file has no clip of that name", p.id.c_str(), motion.c_str(), clipName.c_str());
                else {
                    r->clipOfMotion[m] = clip;
                    modlog::note("mods: %s: rig: motion %d (%s, %d frames) plays the clip %s (%.2f s, stretched to fit)", p.id.c_str(), m,
                            anim.motionName(m).c_str(), anim.motionFrames(m), clips[size_t(clip)].name.c_str(), clips[size_t(clip)].length);
                }
            }
            for (int t : ok) {
                // rigfix (item 6): by role when both have a human body's roles (hips, chest, head, the four limbs), else
                // node by node (the bosses' and the creatures' own trees)
                const rig::GameRig& g = games_[t];
                bool roles = g.ok;
                for (int ro : {rig::kHips, rig::kChest, rig::kHead, rig::kUpperArmL, rig::kUpperArmR, rig::kThighL, rig::kThighR})
                    roles = roles && g.nodeOfRole[size_t(ro)] >= 0 && r->model.boneOfRole[size_t(ro)] >= 0;
                const uint64_t tf0 = SDL_GetTicksNS();
                r->fits[t] = roles ? rig::fitRig(r->model, g) : rig::fitNodes(r->model, g, rg.nodes);
                gFitNs += SDL_GetTicksNS() - tf0;
                if (!roles && !r->fits[t].nodeMode) {
                    modlog::warn("mods: %s: rig: type %d (%s): neither its roles nor its nodes match (left out)", p.id.c_str(), t, anim.bodyName(t).c_str());
                    r->fits.erase(t);
                    continue;
                }
                rigOfType_[t] = ri;
                if (r->fits[t].nodeMode) {
                    int matched = 0;
                    for (int nd : r->fits[t].nodeOfBone) matched += nd >= 0;
                    modlog::note("mods: %s: rig: type %d (%s): node by node, %d of %zu bones on the game's %zu nodes, size x%.3f", p.id.c_str(), t,
                                 anim.bodyName(t).c_str(), matched, r->model.bones.size(), g.restPos.size(), r->fits[t].k);
                } else {
                    modlog::note("mods: %s: rig: type %d (%s): size x%.3f", p.id.c_str(), t, anim.bodyName(t).c_str(), r->fits[t].k);
                }
            }
            rigs_.back() = std::move(r);
        }
    // (rigchars: the characters' rigs are numbered after every [rig] of the On mods, as the mods' build numbers their meshes)
    const size_t charBase = size_t(index);
    // rigchars (game/modchars.h): the rig mods' playable characters, after the replacing rigs: each drawn over the
    // body of the seat that picked it (plan), whatever its type (its fit made when that type is first met)
    charRig_.clear();
    for (size_t i = 0; i < modchars::list().size(); ++i) {
        const modchars::Def& d = modchars::list()[i];
        if (charBase + i >= size_t(kMaxRigs)) { modlog::warn("mods: %s: character %s: more than %d rigs (left out)", d.mod.c_str(), d.c.name.c_str(), kMaxRigs); break; }
        // menulag (2026-12-22): only the characters this game's seats picked (the stages hold only their meshes: addSlots);
        // the others were loaded in every view for nothing (66 rigs of the HOTD2 pack: seconds of the menu's frames)
        if (!modchars::picked(int(i))) continue;
        auto r = std::make_unique<Rig>();
        r->mod = d.mod, r->file = d.c.rig;
        rig::RigOptions opt;
        opt.scale = d.c.opt.scale;
        std::copy(d.c.opt.rotation, d.c.opt.rotation + 3, opt.rotation);
        opt.joints = d.c.opt.joints;
        opt.variants = d.c.opt.variants;
        opt.roll = d.c.opt.roll, opt.fold = d.c.opt.fold, opt.blend = d.c.opt.blend;
        opt.attach = d.c.opt.attach;
        std::string err;
        if (!rig::loadRig(d.c.rig, opt, rig::kGameForwardZ, r->model, err)) {
            modlog::warn("mods: %s: character %s: rig: %s (the seat's own character is drawn)", d.mod.c_str(), d.c.name.c_str(), err.c_str());
            continue;
        }
        modlog::note("mods: %s: character %s: rig %s: %zu joints, %zu triangles. The matching, mod.ini-ready:", d.mod.c_str(), d.c.name.c_str(),
                     d.c.rig.c_str(), r->model.bones.size(), r->model.bind.size() / 3);
        for (const std::string& l : r->model.log) logRigLine("mods: " + d.mod + ": character:   ", l);
        r->model.ownSize = d.c.franchise == 2;
        if (charBase + i >= size_t(kMaxRigs)) break;
        rigs_.resize(charBase + i);
        charRig_[int(i)] = int(rigs_.size());
        rigs_.push_back(std::move(r));
    }
    while (!rigs_.empty() && !rigs_.back()) rigs_.pop_back();
    // creator: the seats' characters of a pack's parts: one rig of up to three (main picked those characters too: their meshes)
    mixes_.clear(), mixRigs_.clear();
    for (const charmaker::Preset& p : packparts::picked()) {
        Mix m;
        m.preset = p, m.mixed = packparts::mixed(p);
        if (!m.mixed) continue;
        int d[rig::kMixSlots];
        packparts::parts(p, d);
        bool have = true;
        for (int k = 0; k < m.mixed->meshes; ++k) {
            const auto c = charRig_.find(d[m.mixed->slotOf[k]]);
            if (c == charRig_.end()) have = false;
            else m.mesh[k] = c->second;
        }
        if (!have) continue;
        auto r = std::make_unique<Rig>();
        r->mod = "Character Creator: " + p.name, r->model = m.mixed->model;
        r->model.ownSize = modchars::list()[size_t(d[rig::kMixBottom])].c.franchise == 2;
        modlog::note("mods: Character Creator: %s: %zu triangles of %d rigs\n", p.name.c_str(), r->model.bind.size() / 3, m.mixed->meshes);
        mixes_.push_back(std::move(m)), mixRigs_.push_back(std::move(r));
    }
    if (rigOfType_.empty() && charRig_.empty()) rigs_.clear();
}

// rigchars: a rig's fit for a body type, made when first needed (false: the type is not human-bodied)
bool RigSwap::fitFor(int ri, int type)
{
    Rig& r = rigAt(ri);
    if (r.fits.count(type)) return true;
    if (!anim_ || type < 0 || type >= anim_->typeCount()) return false;
    auto cls = [&](int joint) { return anim_->partClass(type, joint); };
    if (!rig::humanBodied(anim_->skeleton(type), cls)) {
        sayOnce(r.mod + "nothuman" + std::to_string(type), r.mod + ": a character's body of type " + std::to_string(type) + " is not human-bodied: its own parts are drawn");
        return false;
    }
    if (!games_.count(type)) games_[type] = rig::buildGameRig(*anim_, type);
    r.fits[type] = rig::fitRig(r.model, games_[type]);
    return true;
}

int RigSwap::charUses(int ri) const
{
    for (const auto& [c, r] : charRig_)
        if (r == ri) return packparts::uses(c);
    return 0;
}

// rigfix (the pack's bosses drawn plain white): a stage holds 2047 picture keys (one per material), and a big pack's
// ~90 rigs used them all, so the later ones (the bosses) had none. Only the rigs a stage can show get their mesh:
// a replacing rig when one of its types has its part models in the stage; a mod character when a seat picked it
RigSwap::StageSlots RigSwap::stageSlots() const
{
    StageSlots out;
    for (size_t i = 0; i < rigs_.size(); ++i) {
        if (!rigs_[i]) continue;
        StageSlots::One o;
        o.rig = int(i), o.slots = slotsOf(int(i));   // (rigfix: a character's rig 2: players 1 / 2; each slot a copy of the mesh)
        bool character = false;
        for (const auto& [c, ri] : charRig_)
            if (ri == o.rig) character = true, o.always = o.always || modchars::picked(c);
        if (character && !o.always) continue;
        if (!character)
            for (const auto& [type, ri] : rigOfType_) {
                if (ri != o.rig || !anim_ || type < 0 || type >= anim_->typeCount()) continue;
                for (const SkeletonNode& n : anim_->skeleton(type).nodes)
                    if (n.model) o.models.push_back(n.model);
            }
        out.rigs.push_back(std::move(o));
    }
    return out;
}

RigSwap::StageSlots RigSwap::slotsOfPacks(const std::vector<ModPack>& on, const std::vector<std::pair<int, int>>& picked, const CreatureAnimations& anim)
{
    StageSlots out;
    if (!anim.loaded()) return out;
    std::set<int> taken;   // (the first rig for a type has it)
    int index = 0;
    for (const ModPack& p : on)
        for (const ModPack::RigRepl& rg : p.rigs) {
            StageSlots::One o;
            o.rig = index++, o.slots = kRigSlots;
            if (o.rig >= kMaxRigs) continue;
            std::vector<int> types;
            for (const std::string& n : rg.replaces) {
                const std::vector<int> t = rigTypesOf(n);
                types.insert(types.end(), t.begin(), t.end());
            }
            if (types.empty()) types = rigTypesOf("rogan");
            for (int t : types) {
                if (t < 0 || t >= anim.typeCount() || !taken.insert(t).second) continue;
                for (const SkeletonNode& n : anim.skeleton(t).nodes)
                    if (n.model) o.models.push_back(n.model);
            }
            if (!o.models.empty()) out.rigs.push_back(std::move(o));
        }
    for (const auto& [i, copies] : picked) {
        StageSlots::One o;
        o.rig = index + i, o.slots = copies, o.always = true;
        if (o.rig < kMaxRigs) out.rigs.push_back(std::move(o));
    }
    return out;
}

void RigSwap::addSlots(StageData& sd, const StageSlots& s)
{
    for (const StageSlots::One& o : s.rigs)
        if (o.always || std::any_of(o.models.begin(), o.models.end(), [&](uint32_t id) { return sd.models.count(id) != 0; }))
            for (int k = 0; k < o.slots; ++k) {
                Model& m = sd.models[rigKey(o.rig, k)];
                m.key = rigKey(o.rig, k);
                m.name = "rig";
            }
}

namespace {
constexpr uint32_t kEmptyHand = 0x36B;   // h2car: HOTD1's empty right hand (kenter00a), arcade and PC models
} // namespace

void RigSwap::plan(const Runtime& rt)
{
    bodies_.clear(), noRoom_.clear();
    std::set<uint32_t> stays;
    frameCounter_ = rt.frameCount;
    if (rigs_.empty()) return;
    std::copy(rt.mixSeat, rt.mixSeat + 4, seats_);
    auto& mem = rt.mem;
    // the bodies drawn and the parts each drew
    // (rigfix: and the model each part drew: another than its own is its wound; the falling pieces the game throws,
    // severed_part_fall: a shot-off head, by their owner)
    std::map<uint32_t, std::map<int, uint32_t>> drawn;
    pieces_.clear();
    std::map<uint32_t, int> keptType;
    std::map<uint32_t, const DrawModel*> shadows;   // the first shadow draw of a body
    std::map<uint32_t, int> copyType;   // players 3 / 4's cut-scene bodies (kCopySeatBody + seat): the copied body's type
    for (const DrawModel& dm : rt.drawList) {
        if (dm.copySeat >= 0 && dm.body != 0 && mem.mapped(dm.body + 0xCC)) {
            const uint32_t key = kCopySeatBody + uint32_t(dm.copySeat & 3);
            if (dm.shadow) shadows.emplace(key, &dm);
            else if (dm.joint >= 0) drawn[key].emplace(int(dm.joint), dm.model), copyType[key] = mem.at<int16_t>(dm.body + 0xCC);
            continue;
        }
        if (dm.shadow && dm.body != 0 && !dm.hotd1Look) shadows.emplace(dm.body, &dm);
        if (dm.hotd1Look) continue;   // zombielook: HOTD1's own creature takes no rig
        if (dm.carSeat >= 0) {   // rigqa: the opening car's seat bodies (car_seats_dress): planned by kCarSeatBody + seat
            if (!dm.shadow && dm.joint >= 0) drawn[kCarSeatBody + uint32_t(dm.carSeat & 1)].emplace(int(dm.joint), dm.model);
            continue;
        }
        if (dm.body == 0 && dm.task != 0 && !dm.shadow && mem.mapped(dm.task + 0xCC) && mem.u32(dm.task) == A::F::severed_part_fall)
            pieces_[dm.task] = mem.u32(dm.task + 0x18);
        const uint32_t part = dm.part ? dm.part : dm.bossPart;   // (rigfix: the Chariot's / Hermit's own part hooks: bossPart)
        if (dm.body != 0 && !dm.shadow && dm.keptType >= 0) {   // h2play: a HOTD2 Effects corpse the game has removed
            keptType[dm.body] = dm.keptType;
            if (dm.stays) stays.insert(dm.body);
            if (dm.keptJoint >= 0) drawn[dm.body].emplace(int(dm.keptJoint), dm.model);
            continue;
        }
        if (dm.body == 0 || dm.shadow || part == 0 || !mem.mapped(dm.body + 0xCC) || !mem.mapped(part + 0x38)) continue;
        drawn[dm.body].emplace(int(mem.u32(part + 0x38)), dm.model);
    }
    std::map<int, int> used;   // rig -> slots used
    for (const auto& [body, joints] : drawn) {
        const bool car = body >= kCarSeatBody && body < kCarSeatBody + 2;   // (rigqa: a car seat: Rogan's / G's own body)
        const auto copy = copyType.find(body);
        const bool seatBody = car || copy != copyType.end();   // (no creature's address: the seat is in the key)
        const auto kt = keptType.find(body);
        const int type = car ? (body == kCarSeatBody ? 2 : 13) : copy != copyType.end() ? copy->second : kt != keptType.end() ? kt->second : mem.at<int16_t>(body + 0xCC);
        int ri = -1;
        const int seat = car ? int(body - kCarSeatBody) : copy != copyType.end() ? int(body - kCopySeatBody) : kt != keptType.end() ? -1 : rt.seat_of_body(body);
        // rigchars: the seat's mod character first (players 1 / 2's bodies: the cut-scenes, the endings, third person)
        if (!charRig_.empty())
            if (seat >= 0 && rt.rigSeat[seat] >= 0)
                if (auto c = charRig_.find(rt.rigSeat[seat]); c != charRig_.end() && fitFor(c->second, type)) ri = c->second;
        int mixSeat = -1;
        if (!mixes_.empty() && ri < 0)   // creator
            if (seat >= 0 && rt.rigSeat[seat] >= modchars::kMixSeat && rt.mixSeat[seat])
                for (size_t m = 0; m < mixes_.size(); ++m)
                    if (packparts::sameRig(mixes_[m].preset, *rt.mixSeat[seat]) && fitFor(kMixRig + int(m), type)) {
                        ri = kMixRig + int(m), mixSeat = seat;
                        break;
                    }
        if (ri < 0 && seatBody) continue;
        if (ri < 0) {
            auto rt2 = rigOfType_.find(type);
            if (rt2 == rigOfType_.end()) continue;
            ri = rt2->second;
        }
        const std::string tag = rigAt(ri).mod;
        // rigfix (2026-12-20): the Big Head mod (the head drawn larger: the rig's head bone scaled the same) and the Ragdoll
        // mod (the parts posed by the ragdoll: the rig follows them) no longer fall back to the body's own parts
        const rig::GameRig& g = games_[type];
        const Skeleton& sk = anim_->skeleton(type);
        // rigfix (wounds): per role, drawn with another model than its own (wounded) or not drawn (gone: shot off). A rig
        // with its own damage / stump variants draws them; a rig with none falls back to the body's own parts while a
        // part is gone (as before)
        bool whole = true;
        std::array<bool, rig::kRoles> wounded{}, gone{};
        std::array<uint32_t, rig::kRoles> woundModel{}, ownModel{};
        uint32_t heldDrawn = 0, heldOwn = 0;   // h2car (HOTD_RIG_GUN_TRACE): the held gun's part, drawn / its own model
        for (size_t n = 0; n < sk.nodes.size(); ++n) {
            const int role = g.roleOfNode[n];
            if (!sk.nodes[n].model || role == rig::kNoRole) continue;
            auto d = joints.find(sk.nodes[n].joint);
            if (d == joints.end()) gone[size_t(role)] = true, whole = false;
            else if (woundSwap(mem, type, d->second, sk.nodes[n].model, role == rig::kHead)) wounded[size_t(role)] = true, woundModel[size_t(role)] = d->second, ownModel[size_t(role)] = sk.nodes[n].model;
            if (role == rigAt(ri).model.heldRole) heldOwn = sk.nodes[n].model, heldDrawn = d == joints.end() ? 0 : d->second;
        }
        if (!whole && rigAt(ri).model.anyVariant)
            noteOnce(tag + "cut" + std::to_string(type), tag + ": a part of type " + std::to_string(type) + " is shot off: the rig's own cut / stump is drawn");
        if (!whole && !rigAt(ri).model.anyVariant) {
            sayOnce(tag + "part" + std::to_string(type), tag + ": a part of type " + std::to_string(type) +
                                                             " is not drawn (a severed limb?): its own parts are drawn while it is gone");
            continue;
        }
        if (ri >= kMixRig) {   // (a mesh of each character its parts come from)
            const Mix& m = mixes_[size_t(ri - kMixRig)];
            bool room = true;
            for (int k = 0; k < m.mixed->meshes; ++k) room = room && used[m.mesh[k]] < slotsOf(m.mesh[k]);
            if (!room) continue;
        }
        int& slot = used[ri];
        if (ri < kMixRig && slot >= slotsOf(ri)) {
            if (stays.count(body)) { noRoom_.insert(body); continue; }   // (never one that turns into the game's own creature)
            sayOnce(tag + "slots", tag + ": more than " + std::to_string(slotsOf(ri)) + " bodies at once: the others keep their own parts");
            continue;
        }
        Body b;
        b.type = type, b.rig = ri, b.slot = slot++, b.seat = mixSeat;
        if (ri >= kMixRig)
            for (int k = 0; k < mixes_[size_t(ri - kMixRig)].mixed->meshes; ++k) b.meshSlot[k] = used[mixes_[size_t(ri - kMixRig)].mesh[k]]++;
        if (!seatBody && kt == keptType.end() && (!rigAt(ri).clipOfMotion.empty() || std::getenv("HOTD_RIG_TRACE")) && mem.mapped(body + 0xF6))
            b.motion = mem.at<int16_t>(body + 0xD0), b.frame = mem.at<int16_t>(body + 0xF4);
        b.pose.wounded = wounded, b.pose.gone = gone;
        b.woundModel = woundModel, b.ownModel = ownModel;
        for (int r = 0; r < rig::kRoles; ++r)
            if (wounded[size_t(r)]) b.pose.woundStep[size_t(r)] = uint8_t(woundStep(mem, type, woundModel[size_t(r)], r == rig::kHead));
        b.heldDrawn = heldDrawn, b.heldOwn = heldOwn;
        // h2car (held gun): HOTD1's empty right hand (kenter00a, 0x36B in both model sets) on the gun's part: the seats of the
        // opening's car (car_seats_dress) and the hook's moment (MO_p_kousya); HOTD1's other hands there hold its gun
        // (ter00a 0x719, ter00b 0x71B: the gun's slide back)
        b.pose.emptyHand = heldDrawn == kEmptyHand;
        if (auto ft = rigAt(ri).fits.find(type); ft != rigAt(ri).fits.end()) b.nodeMode = ft->second.nodeMode;
        static const bool bodys = std::getenv("HOTD_RIG_BODY_SHADOW") != nullptr;   // (testing: the shadow of the body under it, as before)
        if (const auto sh = shadows.find(body); !bodys && sh != shadows.end()) b.shadow = *sh->second;
        bodies_[body] = b;
    }
    for (auto p = pieces_.begin(); p != pieces_.end();)   // (only the pieces of the bodies drawn with a rig)
        p = bodies_.count(p->second) ? std::next(p) : pieces_.erase(p);
}

bool RigSwap::take(const Runtime& rt, const DrawModel& dm, const float r[9], const float t[3], uint32_t* kept)
{
    // rigfix (wounds): a falling piece of a rigged body (a shot-off head): the rig's part is drawn there instead
    if (dm.body == 0 && dm.task != 0 && !dm.shadow && !pieces_.empty()) {
        auto pc = pieces_.find(dm.task);
        if (pc == pieces_.end()) return false;
        auto ob = bodies_.find(pc->second);
        if (ob == bodies_.end()) return false;
        Body& bd = ob->second;
        auto& mem = rt.mem;
        const uint32_t tree = mem.u32(dm.task + 0xC8);
        const uint32_t node = tree && mem.mapped(tree + 0x24) && mem.mapped(mem.u32(tree + 0x24)) ? mem.u32(mem.u32(tree + 0x24)) : 0;
        if (!node || !mem.mapped(node + 0x38)) return false;
        const int gn = anim_->nodeOfRole(bd.type, int(mem.u32(node + 0x38)));
        const rig::GameRig& g = games_[bd.type];
        const int role = gn >= 0 && size_t(gn) < g.roleOfNode.size() ? g.roleOfNode[size_t(gn)] : rig::kNoRole;
        if (role == rig::kNoRole || !bd.pose.gone[size_t(role)]) return false;
        if (const uint32_t pm = mem.u32(node), own = anim_->skeleton(bd.type).nodes[size_t(gn)].model; pm != own) {
            bd.woundModel[size_t(role)] = pm, bd.ownModel[size_t(role)] = own;
            bd.pose.woundStep[size_t(role)] = uint8_t(woundStep(mem, bd.type, pm, role == rig::kHead));
        }
        if (!bd.pose.piece[size_t(role)]) {
            bd.pose.rot[size_t(role)] = rig::orthonormal(r);
            bd.pose.pos[size_t(role)] = {t[0], t[1], t[2]};
            bd.pose.have[size_t(role)] = bd.pose.piece[size_t(role)] = true;
        }
        return true;
    }
    if (dm.hotd1Look) return false;   // (as plan: no rig; players 3 / 4's cut-scene copies of a rigged player's body are theirs)
    if (dm.body != 0 && !noRoom_.empty() && noRoom_.count(dm.body)) return true;
    if (dm.model == kBackPropModelId) return false;   // (rigchars: the TotD0 typewriter on the back: drawn, on the rig's back)
    const uint32_t part = dm.part ? dm.part : dm.bossPart;   // (rigfix: the bosses' own part hooks)
    if (dm.shadow && dm.body != 0) {   // user 2026-12-29: the rig's own shadow (emit), not the shape of the body under it
        const auto sb = bodies_.find(dm.copySeat >= 0 ? kCopySeatBody + uint32_t(dm.copySeat & 3) : dm.body);
        return sb != bodies_.end() && sb->second.shadow.shadow;
    }
    const bool car = dm.carSeat >= 0;   // (rigqa: an opening car seat's part: its joint in the draw)
    if (car ? dm.shadow || dm.joint < 0 : dm.body == 0 || dm.shadow || part == 0) return false;
    auto b = bodies_.find(car ? kCarSeatBody + uint32_t(dm.carSeat & 1) : dm.copySeat >= 0 ? kCopySeatBody + uint32_t(dm.copySeat & 3) : dm.body);
    if (b == bodies_.end()) return false;
    Body& bd = b->second;
    if (!bd.first) bd.first = &dm, bd.firstCopy = dm;
    ++bd.parts;   // rigfix: the flash (DrawModel::flat) only when every part flashes (a boss's hit part alone turned the whole rig white)
    if (dm.flat != 0xFFFF) { if (bd.flats++ == 0) bd.flatAs = dm.flat; }
    const int joint = car ? int(dm.joint) : dm.keptJoint >= 0 ? int(dm.keptJoint) : int(rt.mem.u32(part + 0x38));
    const int node = anim_->nodeOfRole(bd.type, joint);
    const rig::GameRig& g = games_[bd.type];
    const int role = node >= 0 && size_t(node) < g.roleOfNode.size() ? g.roleOfNode[size_t(node)] : rig::kNoRole;
    // rigfix (item 6): every node's drawn turn and place (the node-by-node fits)
    if (bd.nodeMode && node >= 0 && size_t(node) < g.restPos.size()) {
        rig::GamePose& gp = bd.pose;
        if (gp.haveN.size() != g.restPos.size()) gp.rotN.assign(g.restPos.size(), rig::M3{}), gp.posN.assign(g.restPos.size(), rig::V3{}), gp.haveN.assign(g.restPos.size(), 0), gp.scaleN.assign(g.restPos.size(), 1.0f);
        if (!gp.haveN[size_t(node)]) {
            float s = 1;
            gp.rotN[size_t(node)] = rig::orthonormal(r, &s);
            gp.scaleN[size_t(node)] = s;
            gp.posN[size_t(node)] = {t[0], t[1], t[2]};
            gp.haveN[size_t(node)] = 1;
            if (!gp.have[rig::kHips] && role != rig::kHips && gp.scale == 1.0f) gp.scale = s;   // (no hips: the first part's scale)
        }
    }
    static const bool trace = std::getenv("HOTD_RIG_TRACE") != nullptr;   // rigfix (debugging): a role drawn twice, unlike
    if (trace && role != rig::kNoRole && bd.pose.have[size_t(role)]) {
        const rig::M3 o = rig::orthonormal(r);
        const rig::M3& a = bd.pose.rot[size_t(role)];
        float d = 0;
        for (int i = 0; i < 9; ++i) d = std::max(d, std::abs(o[size_t(i)] - a[size_t(i)]));
        if (d > 0.02f)
            SDL_Log("rigtrace: frame %llu body %08x role %s drawn again turned (model %#x, max diff %.3f)", (unsigned long long)rt.frameCount,
                    dm.body, rig::roleName(role), dm.model, d);
    }
    if (role != rig::kNoRole && !bd.pose.have[size_t(role)]) {
        float s = 1;
        bd.pose.rot[size_t(role)] = rig::orthonormal(r, &s);
        bd.pose.pos[size_t(role)] = {t[0], t[1], t[2]};
        bd.pose.have[size_t(role)] = true;
        bd.pose.partScale[size_t(role)] = s;
        if (role == rig::kHips) bd.pose.scale = s;
    }
    if (role == rig::kNoRole || !rigAt(bd.rig).keep[size_t(role)]) return true;
    if (kept) *kept = dm.model;   // (keep: the game's own model of the part is drawn too)
    return false;
}

void RigSwap::emit(Renderer& renderer, const std::function<const StageData*(const DrawModel&)>& stageOf,
                   const std::function<void(const StageData*, uint32_t, const DrawModel&)>& add)
{
    if (bodies_.empty()) return;
    const uint64_t t0 = SDL_GetTicksNS();
    for (auto& [body, b] : bodies_) {
        if (!b.first) continue;
        const Rig& r = rigAt(b.rig);
        auto fit = r.fits.find(b.type);
        if (fit == r.fits.end() || (!fit->second.nodeMode && !b.pose.have[rig::kHips])) continue;
        // rigfix (debugging, HOTD_RIG_TRACE): the drawn head's turn from the drawn chest against the motion frame's (what
        // the game turns at run time: the look-at), and each driven role's against its motion frame's from the hips
        if (std::getenv("HOTD_RIG_TRACE") && b.motion >= 0 && b.motion < anim_->motionCount() &&
            anim_->motionJoints(b.motion) == anim_->skeleton(b.type).joints) {
            const rig::GameRig& g = games_[b.type];
            anim_->pose(b.type, b.motion, std::clamp(b.frame + 1, 1, std::max(1, anim_->motionFrames(b.motion))), xf_);
            const rig::GamePose mp = rig::gamePoseOf(g, xf_);
            auto rel = [](const rig::M3& p, const rig::M3& c) {   // p^T c
                rig::M3 o{};
                for (int i = 0; i < 3; ++i)
                    for (int j = 0; j < 3; ++j)
                        for (int q = 0; q < 3; ++q) o[size_t(i * 3 + j)] += p[size_t(q * 3 + i)] * c[size_t(q * 3 + j)];
                return o;
            };
            auto ang = [](const rig::M3& a, const rig::M3& c) {   // the angle between two rotations
                float tr = 0;
                for (int i = 0; i < 3; ++i)
                    for (int q = 0; q < 3; ++q) tr += a[size_t(q * 3 + i)] * c[size_t(q * 3 + i)];
                return std::acos(std::clamp((tr - 1) / 2, -1.0f, 1.0f)) * 57.29578f;
            };
            std::string line;
            for (int ro = 0; ro < rig::kRoles; ++ro) {
                if (ro == rig::kHips || !b.pose.have[size_t(ro)] || !mp.have[size_t(ro)]) continue;
                const float d = ang(rel(b.pose.rot[rig::kHips], b.pose.rot[size_t(ro)]), rel(mp.rot[rig::kHips], mp.rot[size_t(ro)]));
                if (d > 5) line += std::string(" ") + rig::roleName(ro) + " " + std::to_string(int(d));
            }
            if (b.pose.have[rig::kHead] && b.pose.have[rig::kChest])
                line += " | head-from-chest " + std::to_string(int(ang(rel(b.pose.rot[rig::kChest], b.pose.rot[rig::kHead]),
                                                                      rel(mp.rot[rig::kChest], mp.rot[rig::kHead]))));
            SDL_Log("rigtrace: body %08x type %d motion %d frame %d:%s", body, b.type, b.motion, b.frame, line.c_str());
        }
        // step 2: the rig's own clip for the motion playing, stretched to the motion's length (its key frames on the
        // game's frames); turned as the game's body is (its drawn hips over the hips' turn in that motion frame)
        auto cm = b.motion >= 0 ? r.clipOfMotion.find(b.motion) : r.clipOfMotion.end();
        if (cm != r.clipOfMotion.end() && anim_->motionJoints(b.motion) == anim_->skeleton(b.type).joints) {
            const rig::GameRig& g = games_[b.type];
            const int mframes = std::max(1, anim_->motionFrames(b.motion));
            anim_->pose(b.type, b.motion, std::clamp(b.frame + 1, 1, mframes), xf_);
            const int hn = g.nodeOfRole[rig::kHips];
            rig::M3 bodyRot = b.pose.rot[rig::kHips];
            if (hn >= 0 && size_t(hn) < xf_.size()) {
                const rig::M3 hr = rig::orthonormal(xf_[size_t(hn)].rot);
                const rig::M3 hrT{hr[0], hr[3], hr[6], hr[1], hr[4], hr[7], hr[2], hr[5], hr[8]};
                rig::M3 o{};
                for (int i = 0; i < 3; ++i)
                    for (int j = 0; j < 3; ++j)
                        for (int q = 0; q < 3; ++q) o[size_t(i * 3 + j)] += bodyRot[size_t(i * 3 + q)] * hrT[size_t(q * 3 + j)];
                bodyRot = o;
            }
            const ImportSkin::Clip& clip = r.model.skin->clips[size_t(cm->second)];
            const float t = mframes > 1 ? float(b.frame) / float(mframes - 1) * clip.length : 0.0f;
            rig::M3 rb{};   // (the rig's space laid on the creature's: B)
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j)
                    for (int q = 0; q < 3; ++q) rb[size_t(i * 3 + j)] += bodyRot[size_t(i * 3 + q)] * fit->second.B[size_t(q * 3 + j)];
            rig::poseClip(r.model, clip, t, rb, b.pose.pos[rig::kHips], fit->second.k * b.pose.scale, mats_);
        } else if (body >= kCarSeatBody && body < kCarSeatBody + 2 && !fit->second.nodeMode) {
            // rigqa: an opening car seat: its legs are in the car, its head where the car model's head was (the game
            // body's hips -> head height, not its legs' length: a HOTD2 body's longer torso put its head out of the shot)
            rig::Fit seated = fit->second;
            seated.k *= rig::torsoScale(r.model, games_[b.type]);
            if (!rig::poseRig(r.model, seated, games_[b.type], b.pose, mats_)) continue;
        } else if (fit->second.nodeMode ? !rig::poseNodes(r.model, fit->second, b.pose, mats_) : !rig::poseRig(r.model, fit->second, games_[b.type], b.pose, mats_)) {   // (rigfix: node by node)
            continue;
        }
        // the rig drawn once more, black, laid on the floor by the game's shadow projection (add: DrawModel::shadow)
        const auto castShadow = [&](uint32_t key, const DrawModel& as) {
            if (!b.shadow.shadow) return;
            DrawModel s = b.shadow;
            s.rigFirst = as.rigFirst, s.rigCount = as.rigCount, s.rigShown = as.rigShown;
            add(stageOf(b.firstCopy), key, s);
        };
        const Mix* mix = b.rig >= kMixRig ? &mixes_[size_t(b.rig - kMixRig)] : nullptr;
        // (not in the opening's car: its seats are placed by their heads)
        const float own = body >= kCarSeatBody && body < kCarSeatBody + 2 ? 1.0f : rig::ownHeight(r.model, fit->second);
        rig::growPose(r.model, own * (mix ? float(mix->preset.height) / 100.0f : 1.0f), mats_);
        // rigfix (wounds): the damage variants / cut parts this frame (none: every triangle as before)
        // fxanim: a loop attachment (attach_frames.<bone>) shows its frame of the game's frame counter
        // h2car: the held gun hidden while the game draws its empty hand there (rig::shownTriangles)
        const StageData* sd = stageOf(b.firstCopy);
        for (int role = 0; sd && role < rig::kRoles; ++role)
            if (b.woundModel[size_t(role)])
                b.pose.woundShort[size_t(role)] = modelTornShort(*sd, b.woundModel[size_t(role)], b.ownModel[size_t(role)]);
        bool hides = false;   // (some triangles hidden this frame: neither skinned nor sent)
        if (r.model.anyVariant || !r.model.triLoop.empty() || !r.model.triHeld.empty()) {
            if (r.model.anyVariant || !r.model.triHeld.empty()) shown_ = rig::shownTriangles(r.model, b.pose);
            else shown_.assign(r.model.triLoop.size(), 1);
            static const bool keepHeld = std::getenv("HOTD_RIG_HELD_KEEP") != nullptr;   // testing (the check's mutant): always drawn
            if (keepHeld)
                for (size_t t = 0; t < r.model.triHeld.size() && t < shown_.size(); ++t)
                    if (r.model.triHeld[t]) shown_[t] = 1;
            static FILE* gt = std::getenv("HOTD_RIG_GUN_TRACE") ? std::fopen(std::getenv("HOTD_RIG_GUN_TRACE"), "w") : nullptr;
            if (gt && !r.model.triHeld.empty()) {
                // testing (h2car check): frame, body (the car seats: kCarSeatBody + seat), creature type, the gun's part
                // drawn / its own model (0: not drawn), the gun's triangles drawn / all
                size_t on = 0, all = 0;
                for (size_t t = 0; t < r.model.triHeld.size() && t < shown_.size(); ++t)
                    if (r.model.triHeld[t]) ++all, on += shown_[t] ? 1 : 0;
                std::fprintf(gt, "%llu %08x %d %x %x %zu %zu\n", (unsigned long long)frameCounter_, body, b.type, b.heldDrawn, b.heldOwn, on, all);
                std::fflush(gt);
            }
            // testing (the damage-stage check): per wounded, thrown or gone part: frame, body, creature type, role, the
            // game's model, its step, torn short, gone, the mesh picked, its triangles shown, the stump's shown
            static FILE* wt = std::getenv("HOTD_WOUND_TRACE") ? std::fopen(std::getenv("HOTD_WOUND_TRACE"), "w") : nullptr;
            if (wt) {
                for (int role = 0; role < rig::kRoles; ++role) {
                    const size_t x = size_t(role);
                    if (!b.pose.wounded[x] && !b.pose.gone[x]) continue;
                    size_t dmg = 0, stump = 0;
                    for (size_t t = 0; t < r.model.triVariant.size() && t < shown_.size(); ++t)
                        if (shown_[t] && r.model.triVariant[t] / 2 == role && r.model.triVariant[t] >= 0) (r.model.triVariant[t] & 1 ? stump : dmg) += 1;
                    std::fprintf(wt, "%llu %08x %d %s %x %d %d %d %d %zu %zu\n", (unsigned long long)frameCounter_, body, b.type, rig::roleName(role),
                                 b.woundModel[x], int(b.pose.woundStep[x]), int(b.pose.woundShort[x]), int(b.pose.gone[x]),
                                 rig::damageStage(r.model.stages[x], b.pose.woundStep[x], b.pose.woundShort[x]), dmg, stump);
                }
                std::fflush(wt);
            }
            rig::hideLoopFrames(r.model, frameCounter_, shown_);
            hides = !mix && std::find(shown_.begin(), shown_.end(), char(0)) != shown_.end();
            rig::skinRig(r.model, mats_, pos_, &shown_, r.model.anyVariant ? &b.pose : nullptr, &nrm_, hides);
            if (static const bool gaps = std::getenv("HOTD_RIG_GAP") != nullptr; gaps) rigGapTrace(r.mod, frameCounter_, body, b.type, b.motion, r.model, b.pose, pos_, shown_);   // (testing)
        } else {
            rig::skinRig(r.model, mats_, pos_, nullptr, nullptr, &nrm_);
        }
        if (mix) {   // creator: its own list of the meshes' triangles, a draw a part
            const rig::MixedRig& mr = *mix->mixed;
            const charmaker::Preset* colorsOf = b.seat >= 0 && seats_[b.seat] ? seats_[b.seat] : &mix->preset;
            for (int k = 0; k < mr.meshes; ++k) {
                const size_t a = size_t(mr.firstTri[size_t(k)]) * 9, z = size_t(mr.firstTri[size_t(k) + 1]) * 9;
                const uint32_t mk = rigKey(mix->mesh[k], b.meshSlot[k]);
                const std::vector<float> pos(pos_.begin() + std::ptrdiff_t(a), pos_.begin() + std::ptrdiff_t(z));
                const std::vector<float> nrm = nrm_.size() == pos_.size() ? std::vector<float>(nrm_.begin() + std::ptrdiff_t(a), nrm_.begin() + std::ptrdiff_t(z)) : std::vector<float>();
                const std::vector<uint32_t> from(mr.from.begin() + std::ptrdiff_t(a / 3), mr.from.begin() + std::ptrdiff_t(z / 3));
                if (!sd || !renderer.updateRigModel(*sd, mk, pos, &nrm, &from)) {
                    sayOnce(r.mod + "upload", r.mod + ": a part's model is not in the stage");
                    continue;
                }
                for (const rig::MixedRig::Draw& q : mr.draws)
                    if (q.mesh == k) {
                        DrawModel d = b.firstCopy;
                        d.flat = b.flats > 0 && b.flats >= b.parts ? b.flatAs : uint16_t(0xFFFF);
                        d.rigFirst = int(q.first), d.rigCount = int(q.count);
                        d.charSeat = int8_t(b.seat);
                        if (q.over) d.push = -rig::MixedRig::kOver;
                        packparts::colors(*colorsOf, q, d.charMode, d.charSkin, d.charOther, d.charKind, d.charRefSkin, d.charRefOther, d.charThird, d.charRefThird);
                        add(sd, mk, d);
                        if (!q.over) castShadow(mk, d);
                    }
            }
            continue;
        }
        const uint32_t key = rigKey(b.rig, b.slot);
        const int sent = hides && sd ? renderer.updateRigShown(*sd, key, pos_, &nrm_, shown_) : -1;
        if (!sd || (hides ? sent < 0 : !renderer.updateRigModel(*sd, key, pos_, &nrm_))) {
            sayOnce(r.mod + "upload", r.mod + ": the rig's model is not in the stage (its file failed to load as a model?)");
            continue;
        }
        DrawModel drawn = b.firstCopy;
        drawn.flat = b.flats > 0 && b.flats >= b.parts ? b.flatAs : uint16_t(0xFFFF);
        drawn.rigShown = sent;
        add(sd, key, drawn);
        castShadow(key, drawn);
    }
    const uint64_t dt = SDL_GetTicksNS() - t0;
    ns += dt;
    ++frames;
    if (std::getenv("HOTD_RIG_TIMING")) {
        frameNs.push_back(uint32_t(std::min<uint64_t>(dt, 0xFFFFFFFFu)));
        if (frames % 600 == 0) {   // (smooth: the p99 too, over the whole run)
            std::vector<uint32_t> s = frameNs;
            const size_t q = s.size() * 99 / 100;
            std::nth_element(s.begin(), s.begin() + std::ptrdiff_t(q), s.end());
            SDL_Log("rigswap: %.3f ms a frame posing + skinning + sending, p99 %.3f ms (%llu frames)", double(ns) / 1e6 / double(frames),
                    double(s[q]) / 1e6, (unsigned long long)frames);
        }
    }
}

} // namespace hotd::game
