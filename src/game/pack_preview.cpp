#include "game/pack_preview.h"

#include "assets/arcade_loader.h"
#include "assets/creature_pose.h"
#include "game/h2idle.h"
#include "game/hotd2fx.h"
#include "game/zombie_looks.h"
#include "game/rigswap.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <set>

namespace hotd::game {

namespace {
std::string lower(std::string s)
{
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string stemOf(const std::string& file) { return lower(std::filesystem::path(file).stem().string()); }
const ModPack* find(const std::vector<ModPack>& mods, const std::string& id)
{
    for (const ModPack& m : mods)
        if (lower(m.id) == lower(id)) return &m;
    return nullptr;
}
bool replaces(const ModPack::RigRepl& r, int type)
{
    for (const std::string& n : r.replaces)
        for (int t : rigTypesOf(n))
            if (t == type) return true;
    return false;
}
// the HOTD1 entry of the body a rig replaces (the first of its types with one)
const GalleryEntry* bodyOf(const ModPack::RigRepl& r)
{
    for (const std::string& n : r.replaces)
        for (int t : rigTypesOf(n))
            for (const GalleryEntry& e : galleryEntries())
                if (e.type == t && !e.rigKind && e.category != kGalItems) return &e;
    return nullptr;
}
}   // namespace

bool packHotd1Looks(const LaunchConfig& c)
{
    for (const auto& [k, v] : c.modSettings)
        if (k.size() > 8 && k.compare(k.size() - 8, 8, ".zombies") == 0) return zombielooks::parseLook(v) == zombielooks::Look::Hotd1;
    return false;
}

std::vector<Gallery::SubjectAsk> packAhead(const Gallery& g, const LaunchConfig& c, const std::vector<ModPack>& all,
                                           const PackPageState& s,
                                           const std::function<std::vector<ModPack>(const LaunchConfig&)>& onOf)
{
    std::vector<Gallery::SubjectAsk> out;
    LaunchConfig now = c;
    PackPageState st = s;
    const PackView v = packPageView(now, all, st, {});
    for (size_t r = 0; r < v.rows.size(); ++r)
        for (int k = 0; k < int(v.rows[r].options.size()); ++k) {
            LaunchConfig next = c;
            PackPageState picked = s;
            const PackView before = packPageView(next, all, picked, {});
            if (r >= before.rows.size()) continue;
            before.rows[r].pick(k);
            const PackView after = packPageView(next, all, picked, {});
            Gallery::SubjectAsk a = packSubject(g, after.preview, onOf(next), all, packHotd1Looks(next), after.showBlood);
            if (!a.sig.empty()) out.push_back(std::move(a));
        }
    // then each other part's own first picture, so picking a part shows it at once
    for (int p = 0; p < int(v.parts.size()); ++p) {
        if (p == v.part) continue;
        LaunchConfig same = c;
        PackPageState other = s;
        other.part = p, other.row = -1;
        const PackView o = packPageView(same, all, other, {});
        Gallery::SubjectAsk a = packSubject(g, o.preview, onOf(same), all, packHotd1Looks(same), o.showBlood);
        if (!a.sig.empty()) out.push_back(std::move(a));
    }
    return out;
}

bool packMemberHasModel(const ModPack& m) { return !m.rigs.empty() || !m.modelRepls.empty() || !m.chars.empty(); }

std::string packMemberPicture(const ModPack& m)
{
    std::error_code ec;
    std::string best;
    uintmax_t size = 0;
    for (std::filesystem::recursive_directory_iterator it(m.dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (lower(it->path().extension().string()) != ".png") continue;
        const std::string name = lower(it->path().filename().string()), path = lower(it->path().generic_string());
        uintmax_t s = it->file_size(ec);
        // a chapter card's title layer; the sight the mod switches on; else the largest picture
        if (name == "c1_t.png" || (name == "p1.png" && !m.crosshair.empty() && path.find(lower(m.crosshair)) != std::string::npos))
            s = UINTMAX_MAX;
        if (s > size || (s == size && (best.empty() || it->path().string() < best))) best = it->path().string(), size = s;
    }
    return best;
}

Gallery::SubjectAsk packSubject(const Gallery& g, const std::string& preview, const std::vector<ModPack>& on,
                                const std::vector<ModPack>& all, bool hotd1Looks, bool blood)
{
    Gallery::SubjectAsk a;
    a.blood = blood;
    if (preview.empty()) return a;
    const ModPack::RigRepl* rig = nullptr;
    const ModPack* rigMod = nullptr;
    const ModPack* shown = nullptr;   // the member whose own models are the picture
    const GalleryEntry* body = nullptr;
    ModPack::RigRepl own;             // a [character]'s rig, worn as a replacing one
    if (preview.rfind("member:", 0) == 0) {
        const ModPack* m = find(all, preview.substr(7));
        if (!m) return a;
        if (!m->rigs.empty()) {
            rig = &m->rigs.front(), rigMod = m;
        } else if (!m->modelRepls.empty()) {
            shown = m;
            std::set<uint32_t> ids;
            for (const ModPack::ModelRepl& r : m->modelRepls) ids.insert(r.id);
            size_t most = 2;   // (a creature of the game's: that body; else the models alone)
            for (const GalleryEntry& e : galleryEntries()) {
                if (e.type < 0 || e.rigKind) continue;
                size_t n = 0;
                for (uint32_t id : g.entryModels(e)) n += ids.count(id);
                if (n > most) most = n, body = &e;
            }
            if (!body) {   // the Gallery's own item of one of them (framed and colored as there)
                size_t found = 0;
                for (const GalleryEntry& e : galleryEntries()) {
                    if (e.type >= 0 || *e.file) continue;
                    size_t n = 0;
                    for (uint32_t id : g.entryModels(e)) n += ids.count(id);
                    if (n > found) found = n, body = &e;
                }
            }
            if (!body) {   // the models alone; of a long run (an alphabet, a spray) a middle one first: its first says least
                for (uint32_t id : ids) a.still.push_back(id);
                if (a.still.size() >= 50) std::rotate(a.still.begin(), a.still.begin() + std::ptrdiff_t(a.still.size() / 2), a.still.end());
                // (user 2026-12-28: the parked car with its door shut, as port/prop_kinds.cpp car_parked_draw places it,
                // turning: the driving one is HOTD1's far, plain model)
                constexpr uint32_t kCarDriving = 0x94F, kCarParked = 0x951, kCarDoor = 0x950;
                if (a.still.front() == kCarDriving && ids.count(kCarParked)) {
                    a.still = {kCarParked}, a.yaw = 215.0f, a.spin = true;
                    if (ids.count(kCarDoor)) a.beside.push_back({kCarDoor, {-9.13f, 0.0f, -9.76f}});
                }
                if (a.still.front() == kGunOnlyKey) a.levelGun = true, a.yaw = 60.0f;   // (seen from its side, not muzzle down)
            }
        } else
            return a;
    } else if (preview.rfind("h2_", 0) == 0) {
        const std::string stem = lower(preview.substr(3));
        for (const std::vector<ModPack>* l : {&on, &all})
            for (const ModPack& m : *l)
                for (const ModPack::RigRepl& r : m.rigs)
                    if (!rig && stemOf(r.file) == stem) rig = &r, rigMod = &m;
        for (const std::vector<ModPack>* l : {&on, &all})
            for (const ModPack& m : *l)
                for (const ModPack::CharDef& ch : m.chars)
                    if (!rig && stemOf(ch.rig) == stem) {
                        own = ch.opt;
                        own.file = ch.rig;
                        own.replaces = {ch.group == "creature" ? "type11" : "rogan"};
                        rig = &own, rigMod = &m;
                    }
        if (!rig) return a;
    } else {
        for (const GalleryEntry& e : galleryEntries())
            if (preview == e.key) body = &e;
        if (!body) return a;
        for (const ModPack& m : on)   // (the highest On mod's rig for this body, as in play)
            for (const ModPack::RigRepl& r : m.rigs)
                if (!rig && body->type >= 0 && replaces(r, body->type) && !(hotd1Looks && m.mixLooks)) rig = &r, rigMod = &m;
    }
    if (rig && !body) body = bodyOf(*rig);
    if (rig && !body) return a;
    if (body) a.entry = body->key;
    if (body && body->type == 30) a.motion = "MO_z_chn_aluki";   // (Samson, whichever: his saw over his head, user 2026-12-28 "his usual pose")
    const bool worn = rigMod && find(on, rigMod->id) && !(hotd1Looks && rigMod->mixLooks);   // (off: the body's own parts)
    if (worn) a.rig = rig->file, a.yaw = h2IdleYaw(rig->file);
    std::set<uint32_t> mine(a.still.begin(), a.still.end());
    for (const Gallery::SubjectAsk::Beside& s : a.beside) mine.insert(s.id);
    if (body)
        for (uint32_t id : g.entryModels(*body)) mine.insert(id);
    if (body && body->type >= 0)   // (what the game draws with a part: the Hangedman's wings, Samson's saw: the recap's wings stayed HOTD1's)
        for (uint32_t id : partDrawExtraModels(body->type)) mine.insert(id);
    if (blood) {   // (the spray, the drips and the pool as the pack draws them)
        for (uint32_t id = 7; id <= 0x23; ++id) mine.insert(id);
        for (uint32_t id = 0x46B; id <= 0x4A3; ++id) mine.insert(id);
        mine.insert(kBloodPoolModel), mine.insert(kPoolFoamModel);
    }
    a.sig = (blood ? "blood|" : "") + a.entry + "|" + a.rig;
    for (uint32_t id : a.still) a.sig += " " + std::to_string(id);
    // the mods it is built with: those that draw one of its models (their files alone are read), the worn rig's, and other
    // mods' pictures (an example mod's too: listed under Example Mods, no pack's); a pack's own HUD, cards and title do not touch a model
    for (const ModPack& m : on) {
        if (hotd1Looks && m.mixLooks) continue;
        const bool wears = worn && m.id == rigMod->id;
        const bool draws = std::any_of(m.modelRepls.begin(), m.modelRepls.end(), [&](const ModPack::ModelRepl& r) { return mine.count(r.id) != 0; });
        const bool pictures = (m.parent.empty() || m.id.find('/') == std::string::npos) && (!m.pngs.empty() || !m.rules.empty() || !m.objs.empty());
        if (!wears && !draws && !pictures) continue;
        ModPack v = m;
        v.rigs.clear(), v.chars.clear();
        if (wears) v.rigs.push_back(*rig);
        v.modelRepls.erase(std::remove_if(v.modelRepls.begin(), v.modelRepls.end(),
                                          [&](const ModPack::ModelRepl& r) { return !mine.count(r.id); }),
                           v.modelRepls.end());
        a.view.push_back(std::move(v));
        a.sig += "|" + m.id;
    }
    return a;
}

} // namespace hotd::game
