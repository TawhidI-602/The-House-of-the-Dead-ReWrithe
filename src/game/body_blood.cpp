#include "game/body_blood.h"

#include "assets/arcade_anim.h"
#include "game/charmaker.h"
#include "game/cosmods.h"
#include "game/pack_blood.h"
#include "game/packparts.h"

#include <cstdlib>
#include <filesystem>
#include <map>
#include <mutex>
#include <set>

namespace hotd::game::bodyblood {
namespace {

struct State {
    std::recursive_mutex mu;                 // (the Creator's thumbnails ask on a worker)
    std::map<uint32_t, int> cards;           // packparts::idOf(card name)
    std::map<int, int> rigTypes, types;      // replaced types; types: resolved (rigs and parts)
    std::map<uint32_t, int> models;          // [model] ids
    bool picked = false;
    int option = kPainted;
    std::set<int> packRigs;                    // the types the blood pack's rigs replace ...
    std::set<uint32_t> packModels, packCards;  // ... its [model] ids and its cards
    std::map<int, bool> packTypes;
};
State& state()
{
    static State s;
    return s;
}

}   // namespace

void setMods(const std::vector<ModPack>& on, const std::function<std::vector<int>(const std::string&)>& rigTypesOf,
             const std::string& bloodPack)
{
    State& s = state();
    const std::lock_guard<std::recursive_mutex> lk(s.mu);
    s.cards.clear(), s.rigTypes.clear(), s.types.clear(), s.models.clear();
    s.packRigs.clear(), s.packModels.clear(), s.packCards.clear(), s.packTypes.clear();
    for (const ModPack& p : on) {   // (highest priority first: emplace keeps it)
        if (!bloodPack.empty() && (p.parent == bloodPack || p.id == bloodPack)) {
            for (const ModPack::CharDef& c : p.chars) {
                s.packCards.insert(packparts::idOf(c.name));
                s.packCards.insert(packparts::idOf(p.id + "/" + std::filesystem::path(c.rig).stem().string()));
            }
            for (const ModPack::RigRepl& r : p.rigs)
                for (const std::string& n : r.replaces)
                    for (int t : rigTypesOf(n)) s.packRigs.insert(t);
            for (const ModPack::ModelRepl& m : p.modelRepls) s.packModels.insert(m.id);
        }
        for (const ModPack::CharDef& c : p.chars)
            if (c.blood >= 0) {   // (the Gallery asks by the card's name, a custom character by its part's "<mod>/<rig>")
                s.cards.emplace(packparts::idOf(c.name), c.blood);
                s.cards.emplace(packparts::idOf(p.id + "/" + std::filesystem::path(c.rig).stem().string()), c.blood);
            }
        if (p.bodyBlood < 0) continue;
        for (const ModPack::RigRepl& r : p.rigs)
            for (const std::string& n : r.replaces)
                for (int t : rigTypesOf(n)) s.rigTypes.emplace(t, p.bodyBlood);
        for (const ModPack::ModelRepl& m : p.modelRepls) s.models.emplace(m.id, p.bodyBlood);
    }
}

void setOptionPicked(bool picked) { state().picked = picked; }

void setHotd1Color(int rgb) { state().option = rgb < 0 ? kPainted : rgb; }

bool applies()
{
    const packblood::Pick& p = packblood::creature();
    if (rainbowBloodSettings().blood()) return false;
    return p.on ? p.choice == packblood::kDefault && !p.rainbow : !state().picked;
}

int ofCard(const std::string& name)
{
    if (!applies()) return -1;
    State& s = state();
    const std::lock_guard<std::recursive_mutex> lk(s.mu);
    const auto it = s.cards.find(packparts::idOf(name));
    return it == s.cards.end() ? -1 : it->second;
}

int ofType(int type, const CreatureAnimations& anim)
{
    if (!applies() || type < 0 || type >= anim.typeCount()) return -1;
    State& s = state();
    const std::lock_guard<std::recursive_mutex> lk(s.mu);
    if (s.rigTypes.empty() && s.models.empty()) return -1;
    if (const auto it = s.types.find(type); it != s.types.end()) return it->second;
    int rgb = -1;
    if (const auto r = s.rigTypes.find(type); r != s.rigTypes.end()) rgb = r->second;
    for (const SkeletonNode& n : anim.skeleton(type).nodes)
        if (rgb < 0 && n.model)
            if (const auto m = s.models.find(n.model); m != s.models.end()) rgb = m->second;
    return s.types[type] = rgb;
}

int ofPreset(const charmaker::Preset& p)
{
    if (packblood::creature().on && p.blood() < 0 && !p.packed() && p.special == charmaker::kNoSpecial && p.group() == charmaker::kCreature &&
        !rainbowBloodSettings().blood())
        return state().option;   // (a HOTD1 creature: HOTD1's Blood Color, not the pack's)
    if (!applies() || p.blood() >= 0 || !p.packed()) return -1;
    State& s = state();
    const std::lock_guard<std::recursive_mutex> lk(s.mu);
    const auto it = s.cards.find(p.pack[charmaker::kSlotTop]);
    return it == s.cards.end() ? -1 : it->second;
}

bool packType(int type, const CreatureAnimations& anim)
{
    if (type < 0 || type >= anim.typeCount()) return false;
    State& s = state();
    const std::lock_guard<std::recursive_mutex> lk(s.mu);
    if (const auto it = s.packTypes.find(type); it != s.packTypes.end()) return it->second;
    bool pack = s.packRigs.count(type) != 0;
    for (const SkeletonNode& n : anim.skeleton(type).nodes)
        pack = pack || (n.model && s.packModels.count(n.model) != 0);
    return s.packTypes[type] = pack;
}

bool packModel(uint32_t model)
{
    State& s = state();
    const std::lock_guard<std::recursive_mutex> lk(s.mu);
    return s.packModels.count(model) != 0;
}

bool packCard(const std::string& name)
{
    State& s = state();
    const std::lock_guard<std::recursive_mutex> lk(s.mu);
    return s.packCards.count(packparts::idOf(name)) != 0;
}

int ofPack(int type, const CreatureAnimations& anim)
{
    const packblood::Pick& p = packblood::creature();
    if (!p.on) return -1;
    if (p.rainbow) return kRainbow;
    if (const int own = ofType(type, anim); own >= 0) return own;
    return int(p.rgb);
}

int drawn(int type, bool hotd1Look, const CreatureAnimations& anim)
{
    static const bool mutant = std::getenv("HOTD_BLOOD_OWNER_MUTANT") != nullptr;   // testing: as before (one color for all)
    if (!mutant && (hotd1Look || !packType(type, anim))) return -1;
    return ofPack(type, anim);
}

}   // namespace hotd::game::bodyblood
