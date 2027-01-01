// The Character Creator's pack characters (packparts.h)
#include "game/packparts.h"
#include "game/h2idle.h"

#include "assets/mod_log.h"
#include "game/modchars.h"
#include "port/hurt_set.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <mutex>
#include <set>

namespace hotd::game::packparts {

namespace cm = charmaker;

namespace {
struct Source {
    bool ok = false;
    ImportModel im;
    rig::RigModel rig;
};
struct State {
    std::recursive_mutex mu;
    std::map<int, std::shared_ptr<const Source>> sources;
    std::map<int, int> family;   // list index -> its family's first
    std::map<std::string, std::shared_ptr<const rig::MixedRig>> mixes;
    std::vector<std::string> order;   // (the mixes, oldest first)
    std::vector<cm::Preset> picked;
    std::map<int, int> uses;
};
State& state()
{
    static State s;
    return s;
}
const ModPack::CharDef* def(int i)
{
    const auto& l = modchars::list();
    return i >= 0 && size_t(i) < l.size() ? &l[size_t(i)].c : nullptr;
}
rig::RigOptions optionsOf(const ModPack::CharDef& c)
{
    rig::RigOptions o;
    o.scale = c.opt.scale;
    std::copy(c.opt.rotation, c.opt.rotation + 3, o.rotation);
    o.joints = c.opt.joints, o.variants = c.opt.variants, o.roll = c.opt.roll, o.fold = c.opt.fold, o.blend = c.opt.blend, o.attach = c.opt.attach;
    return o;
}
std::shared_ptr<const Source> source(int i)
{
    State& s = state();
    const std::lock_guard<std::recursive_mutex> lk(s.mu);
    if (const auto it = s.sources.find(i); it != s.sources.end()) return it->second;
    auto n = std::make_shared<Source>();
    if (const ModPack::CharDef* c = def(i)) {
        std::string err;
        const rig::RigOptions o = optionsOf(*c);
        n->ok = rig::readRigFile(c->rig, o.attach, n->im, err) && n->im.skin && rig::loadRig(c->rig, o, rig::kGameForwardZ, n->rig, err);
        if (!n->ok) modlog::warn("mods: character %s: not in the Character Creator: %s\n", c->name.c_str(), err.c_str());
        else n->rig.skin.reset(), n->im.skin = [&] {
            auto k = std::make_shared<ImportSkin>(*n->im.skin);
            if (k->clips.size() > 1) {   // (the standing idle the Creator plays: game/h2idle.h, else the card's clip)
                h2StandFirst(*k, c->rig);
                k->clips.resize(1);
            }
            return k;
        }();
    }
    return s.sources[i] = n;
}
int familyOf(int i)
{
    State& s = state();
    const std::lock_guard<std::recursive_mutex> lk(s.mu);
    if (const auto it = s.family.find(i); it != s.family.end()) return it->second;
    const auto me = source(i);
    int f = i;
    if (me->ok && !wholeOnly(i))
        for (const auto& [k, first] : s.family)
            if (first == k && groupOf(k) == groupOf(i) && !wholeOnly(k) && source(k)->ok && rig::sameSkeleton(source(k)->rig, me->rig)) {
                f = k;
                break;
            }
    return s.family[i] = f;
}
std::string keyOf(const cm::Preset& p)
{
    char b[96];
    std::snprintf(b, sizeof b, "%08X%08X%08X %d %d", p.pack[cm::kSlotHead], p.pack[cm::kSlotTop], p.pack[cm::kSlotBottom], p.build, p.head);
    return b;
}
std::vector<int> familyList(int body, const std::function<bool(int)>& keep)
{
    std::vector<int> v;
    if (wholeOnly(body)) return {body};
    for (int i : bodies(groupOf(body)))
        if (!wholeOnly(i) && sameFamily(i, body) && keep(i)) v.push_back(i);
    return v;
}
}   // namespace

uint32_t idOf(const std::string& name)
{
    uint32_t h = 0x811C9DC5u;
    for (char c : name) h = (h ^ uint8_t(c >= 'A' && c <= 'Z' ? c + 32 : c)) * 0x01000193u;
    return h ? h : 1u;   // (0: none)
}

std::string nameOf(int i)
{
    const ModPack::CharDef* c = def(i);
    return c ? modchars::list()[size_t(i)].mod + "/" + std::filesystem::path(c->rig).stem().string() : std::string();
}

int find(uint32_t id)
{
    if (id == 0) return -1;
    for (int i = 0; i < int(modchars::list().size()); ++i)
        if (groupOf(i) >= 0 && idOf(nameOf(i)) == id) return i;
    return -1;
}

std::string textOf(uint32_t id)
{
    if (const int i = find(id); i >= 0) return nameOf(i);
    char b[12];
    std::snprintf(b, sizeof b, "#%08x", id);
    return b;
}

uint32_t idFromText(const std::string& t)
{
    if (t.size() == 9 && t[0] == '#' && t.find_first_not_of("0123456789abcdefABCDEF", 1) == std::string::npos) return uint32_t(std::strtoul(t.c_str() + 1, nullptr, 16));
    if (t.empty() || t.size() > 200 || t.find('/') == std::string::npos) return 0;
    return idOf(t);
}

int groupOf(int i)
{
    const ModPack::CharDef* c = def(i);
    return c ? c->creatorGroup : -1;
}
bool wholeOnly(int i)
{
    const ModPack::CharDef* c = def(i);
    return !c || c->creatorWhole;
}

bool any()
{
    for (const modchars::Def& d : modchars::list())
        if (d.c.creatorGroup >= 0) return true;
    return false;
}

bool sameFamily(int a, int b) { return a == b || (groupOf(a) == groupOf(b) && groupOf(a) >= 0 && familyOf(a) == familyOf(b)); }

bool pairWorks(int top, int bottom)
{
    if (top == bottom) return true;
    const ModPack::CharDef* c = def(top);
    const ModPack::CharDef* b = def(bottom);
    if (!c || !b || c->creatorOwnBottom || !sameFamily(top, bottom)) return false;
    std::string rig = std::filesystem::path(c->rig).stem().string();
    for (char& ch : rig) ch = char(std::tolower(static_cast<unsigned char>(ch)));
    return std::find(b->creatorNot.begin(), b->creatorNot.end(), rig) == b->creatorNot.end();
}

std::vector<int> bodies(int group)
{
    std::vector<int> v;
    std::map<int, int> size;
    for (int i = 0; i < int(modchars::list().size()); ++i)
        if (groupOf(i) == group) {
            v.push_back(i);
            if (!wholeOnly(i)) ++size[familyOf(i)];
        }
    // the large family first, then the small ones, the whole ones last; each in the pack's order
    auto rank = [&](int i) { return wholeOnly(i) ? 1 : -size[familyOf(i)]; };
    std::stable_sort(v.begin(), v.end(), [&](int a, int b) { return rank(a) != rank(b) ? rank(a) < rank(b) : !wholeOnly(a) && familyOf(a) < familyOf(b); });
    return v;
}

std::vector<int> heads(int body) { return familyList(body, [](int) { return true; }); }
std::vector<int> tops(int body, int bottom) { return familyList(body, [&](int i) { return pairWorks(i, bottom); }); }
std::vector<int> bottoms(int body, int top) { return familyList(body, [&](int i) { return pairWorks(top, i); }); }

void parts(const cm::Preset& p, int d[rig::kMixSlots])
{
    for (int s = 0; s < rig::kMixSlots; ++s) d[s] = find(p.pack[cm::kSlotHead + s]);
}

bool usable(const cm::Preset& p)
{
    if (!p.packed()) return false;
    int d[rig::kMixSlots];
    parts(p, d);
    for (int s = 0; s < rig::kMixSlots; ++s)
        if (d[s] < 0 || groupOf(d[s]) != p.group() || !source(d[s])->ok || (d[s] != d[0] && (wholeOnly(d[s]) || !sameFamily(d[s], d[0])))) return false;
    return pairWorks(d[rig::kMixTop], d[rig::kMixBottom]);
}

std::shared_ptr<const rig::MixedRig> mixed(const cm::Preset& p)
{
    if (!usable(p)) return nullptr;
    State& s = state();
    const std::lock_guard<std::recursive_mutex> lk(s.mu);
    const std::string key = keyOf(p);
    if (const auto it = s.mixes.find(key); it != s.mixes.end()) return it->second;
    int d[rig::kMixSlots];
    parts(p, d);
    rig::MixSource src[rig::kMixSlots];
    std::shared_ptr<const Source> keep[rig::kMixSlots];
    for (int k = 0; k < rig::kMixSlots; ++k) keep[k] = source(d[k]), src[k] = {&keep[k]->im, &keep[k]->rig};
    const ModPack::CharDef& top = *def(d[rig::kMixTop]);
    rig::MixShape shape;
    shape.build = float(p.build) / 100.0f, shape.head = float(p.head) / 100.0f, shape.keepBelt = top.creatorKeepBelt;
    shape.magician = magician(p);
    shape.bareFeet = top.creatorWhole && top.kind == 3;   // (the Magician's claws, the Hierophant's: no shoes)
    auto m = std::make_shared<rig::MixedRig>();
    std::string err;
    std::shared_ptr<const rig::MixedRig> r;
    if (rig::mixRigs(src, shape, optionsOf(top), *m, err)) {
        r = m;
        if (std::getenv("HOTD_CREATOR_LOG"))   // (testing: its draws)
            for (const auto& q : m->draws) std::printf("CREATOR DRAW: mesh %d slot %d tag %d over %d bare %d: %u triangles, own %06X %06X, ref %.2f %.2f\n", q.mesh, q.slot, q.tag, int(q.over), int(q.bare), q.count, unsigned(q.own[0]) & 0xFFFFFF, unsigned(q.own[1]) & 0xFFFFFF, q.ref[0], q.ref[1]);
    }
    else modlog::warn("mods: Character Creator: %s, %s, %s: %s\n", nameOf(d[0]).c_str(), nameOf(d[1]).c_str(), nameOf(d[2]).c_str(), err.c_str());
    s.mixes[key] = r;
    s.order.push_back(key);
    if (s.order.size() > 64) s.mixes.erase(s.order.front()), s.order.erase(s.order.begin());
    return r;
}

bool magician(const cm::Preset& p)
{
    const ModPack::CharDef* c = p.packed() ? def(find(p.pack[cm::kSlotTop])) : nullptr;
    return c && c->creatorWhole && c->voice == int(port::hurt::kMagicianCry);
}

namespace {
int areaTint(int area)
{
    static constexpr int t[rig::kAreas] = {cm::kTintEye, cm::kTintSkin, cm::kTintHair, cm::kTintTop, cm::kTintBottom, cm::kTintVeins, cm::kTintWorms};
    return t[area];
}
}   // namespace

void colors(const cm::Preset& p, const rig::MixedRig::Draw& d, uint8_t& mode, uint32_t& skin, uint32_t& other, uint8_t& kind, float& refSkin, float& refOther, int& third, float& refThird)
{
    if (d.part != rig::kAreaNone) {   // a Magician: each area its own color; the pink between its scales goes with a chosen Armor color (user 2027-01-01: gold muscles, no gold patches), else the flesh's
        const int own = p.tint[areaTint(d.part)];
        const bool byTexel = d.tag == ImportMaterial::kTexels, whole = d.tag == ImportMaterial::kSkin;
        const int pink = whole || d.part == rig::kAreaSkin || own >= 0 ? own : p.tint[cm::kTintBottom];
        mode = uint8_t((pink >= 0 && (byTexel || whole) ? 1 : 0) | (own >= 0 && !whole ? 2 : 0));
        skin = uint32_t(std::max(pink, 0)), other = uint32_t(std::max(own, 0));
        kind = uint8_t(cm::kPartPack | cm::kPartVivid | (byTexel ? cm::kPartTexels : 0) | (whole ? cm::kPartSkin : 0));
        refSkin = d.ref[0], refOther = d.ref[1], third = -1, refThird = d.ref[2];
        return;
    }
    int s = p.tint[cm::kTintSkin];
    const int o = d.shoes ? -1 : p.tint[d.slot == rig::kMixHead ? cm::kTintHair : d.slot == rig::kMixTop ? cm::kTintTop : cm::kTintBottom];
    const bool texels = d.tag == ImportMaterial::kTexels, bare = d.tag == ImportMaterial::kSkin;
    if (d.bare && o >= 0) s = o;   // (a bare chest: the Top color, else the Skin's: as HOTD1's bare bodies)
    mode = uint8_t(d.tag == ImportMaterial::kKeep ? 0 : (s >= 0 && (texels || bare) ? 1 : 0) | (o >= 0 && !bare ? 2 : 0));
    skin = uint32_t(std::max(s, 0)), other = uint32_t(std::max(o, 0));
    kind = uint8_t(cm::kPartPack | (texels ? cm::kPartTexels : 0) | (bare ? cm::kPartSkin : 0) | (d.slot == rig::kMixHead ? cm::kPartPackHair : 0));
    refSkin = d.ref[0], refOther = d.ref[1];
    // (a jacket's lower half on the hips' picture, whichever slot the triangle went with: the Top color)
    third = texels && d.area[2] > 0 ? p.tint[cm::kTintTop] : -1, refThird = d.ref[2];
    if (third >= 0) mode |= 32;
}

int ownColor(const cm::Preset& p, int tint)
{
    const auto m = mixed(p);
    if (!m) return -1;
    if (magician(p)) {
        int best = -1;
        double most = 0;
        for (const auto& d : m->draws)
            for (int k = 0; k < 2; ++k) {
                const bool pink = k == 0 && d.tag == ImportMaterial::kTexels && d.part != rig::kAreaSkin;
                if (d.part != rig::kAreaNone && !pink && areaTint(d.part) == tint && d.own[k] >= 0 && d.area[k] > most) best = d.own[k], most = d.area[k];
            }
        return best;
    }
    const int slot = tint == cm::kTintSkin || tint == cm::kTintHair ? rig::kMixHead : tint == cm::kTintTop ? rig::kMixTop : tint == cm::kTintBottom ? rig::kMixBottom : -1;
    int best = -1;
    uint32_t most = 0;
    for (const auto& d : m->draws) {
        const int k = tint == cm::kTintSkin || d.bare ? 0 : 1;
        if (d.slot == slot && !d.shoes && d.own[k] >= 0 && d.count > most) best = d.own[k], most = d.count;
    }
    return best;
}

bool sameRig(const cm::Preset& a, const cm::Preset& b) { return keyOf(a) == keyOf(b) && a.height == b.height; }

void forget()
{
    State& s = state();
    const std::lock_guard<std::recursive_mutex> lk(s.mu);
    s.sources.clear(), s.family.clear(), s.mixes.clear(), s.order.clear();
}

uint32_t hurtOf(const cm::Preset& p)
{
    const int h = find(p.pack[cm::kSlotHead]);
    return h < 0 ? 0 : modchars::hasCries(h) ? modchars::hurtCode(h) : uint32_t(modchars::voiceOf(h));
}

void setPicked(const std::vector<cm::Preset>& p)
{
    State& s = state();
    const std::lock_guard<std::recursive_mutex> lk(s.mu);
    s.picked.clear(), s.uses.clear();
    for (const cm::Preset& q : p) {
        if (!usable(q)) continue;
        s.picked.push_back(q);
        int d[rig::kMixSlots];
        parts(q, d);
        for (int i : std::set<int>(d, d + rig::kMixSlots)) ++s.uses[i];
    }
}
const std::vector<cm::Preset>& picked() { return state().picked; }
int uses(int i)
{
    const auto it = state().uses.find(i);
    return it == state().uses.end() ? 0 : it->second;
}

} // namespace hotd::game::packparts
