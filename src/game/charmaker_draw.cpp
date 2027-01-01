// Character Maker in the game (charmaker.h): a seat's custom character drawn on the body the game runs for it, as the
// Extra Characters are (Runtime::actor_dress, creature.cpp): each part model from its slot's source type (head, top,
// bottom), then the body shape (height, build, head size) and the colors. Draws only: the address space is only read,
// so the game logic, the netplay hashes and every proof are those of the base character (pm_rules_char)
#include "assets/arcade_loader.h"
#include "game/hurt_sound.h"
#include "game/runtime.h"
#include "game/charsel_tabs.h"
#include "game/packparts.h"

#include "game/gallery.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>

namespace hotd::game {

namespace {
constexpr uint32_t kPartRoles = 0x1184E0;   // 0xF8 per type, 8 per role: byte 3 the part class (creature.cpp's)
using G = A::G;
}

const charmaker::Preset* Runtime::charmaker_seat(int seat) const
{
    if (seat < 0 || seat > 3)
        return nullptr;
    const charmaker::Library& l = charmaker::library();
    if (l.remote[seat]) {   // (online: the player in that seat's own character, from the network, validated)
        const charmaker::Preset& r = l.remotePreset[seat];
        if (l.remoteRig[seat]) return nullptr;   // (roster3: a rig mod character: actor_pm_sync)
        if (!r.packed()) return &r;
        return packparts::usable(r) ? nullptr : &l.remoteStand[seat];   // (the pack missing here: the closest HOTD1 one)
    }
    const int i = charCustom[seat];   // (this PC's pick: pm_char holds the seat's base character)
    return i >= 0 && size_t(i) < l.list.size() && !l.list[size_t(i)].preset.packed() ? &l.list[size_t(i)].preset : nullptr;   // (packed: pack_seat)
}

const charmaker::Preset* Runtime::pack_seat(int seat) const
{
    const charmaker::Library& l = charmaker::library();
    if (seat < 0 || seat > 3) return nullptr;
    if (l.remote[seat]) return !l.remoteRig[seat] && l.remotePreset[seat].packed() && packparts::usable(l.remotePreset[seat]) ? &l.remotePreset[seat] : nullptr;
    const int i = charCustom[seat];
    return i >= 0 && size_t(i) < l.list.size() && l.list[size_t(i)].preset.packed() ? &l.list[size_t(i)].preset : nullptr;
}

// Character Select's names and rules for the library's entries (port/game.h pm_custom_name / pm_custom_base)
void charmaker::syncCharacterTable(bool creatureUnlocked)
{
    using Gm = port::Game<port::A>;
    const Library& l = library();
    for (int i = 0; i < Gm::kPmCustomCount; ++i) {
        const bool have = size_t(i) < l.list.size();
        Gm::pm_custom_name[i] = have ? l.list[size_t(i)].preset.name.c_str() : nullptr;
        Gm::pm_custom_base[i] = !have ? 0 : entryBase(l.list[size_t(i)], 0);   // (rigchars: a rig character's own base, else seat 1's)
        Gm::pm_custom_locked[i] = have && !charsel::entryUsable(l.list[size_t(i)].rigChar, l.list[size_t(i)].preset.group() == kCreature, creatureUnlocked);   // (rigchars: a mod's [character] never locked)
    }
}

int Runtime::charmaker_source(int from, int to, const DrawModel& d) const
{
    if (!dressCustom_ || d.joint < 0 || d.joint >= 31)
        return to;
    const int cls = mem.at<int8_t>(kPartRoles + uint32_t(from) * 0xF8 + uint32_t(d.joint) * 8 + 3);
    const int src = dressCustom_->part[charmaker::slotOfPart(dressCustom_->group(), cls)];
    return pcType(src) ? charmaker::pcStandIn(src) : src;
}

// creator: a type's static part tree (as zombieplay.cpp's readTree)
const charmaker::FitTree& Runtime::charmaker_tree(int type)
{
    auto [it, fresh] = charFitTrees_.try_emplace(type);
    if (!fresh || type < 0 || type >= 100) return it->second;
    charmaker::FitTree& v = it->second;
    std::function<void(uint32_t, int, int)> walk = [&](uint32_t a, int parent, int depth) {
        if (a == 0 || depth > 16 || !mem.mapped(a) || v.size() >= 40) return;
        charmaker::FitNode n;
        n.role = mem.at<int32_t>(a + 0x14), n.parent = parent;
        n.cls = n.role >= 0 && n.role < 31 ? int(mem.at<int8_t>(kPartRoles + uint32_t(type) * 0xF8 + uint32_t(n.role) * 8 + 3)) : 0;
        n.off[0] = mem.f32(a + 4), n.off[1] = mem.f32(a + 8), n.off[2] = -mem.f32(a + 12);
        n.model = mem.u32(a);
        const int me = int(v.size());
        v.push_back(n);
        const int32_t k = mem.at<int32_t>(a + 0x18);
        for (int32_t i = 0; i >= 0 && i < k && k <= 32; ++i) walk(mem.u32(a + 0x1C + 4 * uint32_t(i)), me, depth + 1);
    };
    const uint32_t h = mem.u32(G::creature_type_headers + 4 * uint32_t(type));
    const int32_t n = h && mem.mapped(h) ? mem.at<int32_t>(h + 0x18) : 0;
    for (int32_t i = 0; i >= 0 && i < n && n <= 32; ++i) walk(mem.u32(h + 0x1C + 4 * uint32_t(i)), -1, 1);
    return v;
}

// creator: the parts under the hips (class 0: a lab coat's lower front) that the top's creature has and the body's lacks: drawn on
// the hips as they hang there at rest
void Runtime::charmaker_lent(int from, std::vector<DrawModel>& d, size_t first)
{
    const charmaker::Preset* p = dressCustom_;
    if (!p || p->group() == charmaker::kCreature) return;
    const int top = p->part[charmaker::kSlotTop];
    const charmaker::FitTree &a = charmaker_tree(from), &b = charmaker_tree(top);
    size_t hips = d.size();
    for (size_t i = first; i < d.size() && hips == d.size(); ++i)
        for (const charmaker::FitNode& n : a)
            if (n.cls == 9 && n.role == d[i].joint && !d[i].shadow) hips = i;
    if (hips == d.size()) return;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) {
        if (b[i].cls != 0 || !b[i].model || a[i].model || a[i].role != b[i].role || b[i].parent < 0 || b[size_t(b[i].parent)].cls != 9) continue;
        DrawModel c = d[hips];
        c.model = b[i].model, c.joint = int16_t(b[i].role), c.charWaist = false;
        for (int k = 0; k < 3; ++k)
            c.m[9 + k] += c.m[k] * b[i].off[0] + c.m[3 + k] * b[i].off[1] + c.m[6 + k] * b[i].off[2];
        d.push_back(c);
    }
}

// creator (the opening's car: its close-up showed the base character): `parts`, the seat's body `type` in the car's pose (its own
// part models, the joints' roles), as the custom character: the steps of actor_dress. The height is left at 100 % (the roof)
void Runtime::charmaker_car(const charmaker::Preset& preset, int type, const float root[12], std::vector<DrawModel>& parts, std::vector<SkinDraw>& skins)
{
    charmaker::Preset p = charmaker::drawn(preset);
    p.height = 100;
    const charmaker::Preset* const was = dressCustom_;
    dressCustom_ = &p;
    const int top = p.part[charmaker::kSlotTop], bottom = p.part[charmaker::kSlotBottom];
    std::vector<DrawModel> out;
    size_t at[12];
    std::fill(at, at + 12, SIZE_MAX);
    size_t plain = SIZE_MAX;
    for (const DrawModel& d : parts) {
        const int cls = mem.at<int8_t>(kPartRoles + uint32_t(type) * 0xF8 + uint32_t(d.joint) * 8 + 3);
        auto as = [&](int src) {   // (the same part of creature `src`; 0: it has none)
            if (cls == 6 && (src == 2 || (src >= 13 && src <= 15))) return uint32_t(0x36B);   // (the players' hand without the gun)
            if (src == type) return d.model;
            const auto& m = charmaker_part_map(type, src);
            const auto it = m.find(d.model);
            return it == m.end() ? 0u : it->second;
        };
        DrawModel c = d;
        const bool noCane = cls == 7 && top == 60;   // (no room for Dr. Curien's cane in the car: it stood out behind him; the seat's own hand)
        c.model = noCane ? d.model : as(charmaker_source(type, type, d));
        if (c.model == 0) continue;
        if (noCane) plain = out.size();
        if (float fix[12]; !noCane && (cls == 6 || cls == 7) && actorPartFix(type, top, cls, fix)) {
            float m[12];
            for (int r = 0; r < 4; ++r)
                for (int k = 0; k < 3; ++k)
                    m[3 * r + k] = c.m[k] * fix[3 * r] + c.m[3 + k] * fix[3 * r + 1] + c.m[6 + k] * fix[3 * r + 2] + (r == 3 ? c.m[9 + k] : 0.0f);
            std::copy(m, m + 12, c.m);
        }
        out.push_back(c);
        if (cls >= 0 && cls < 12) at[cls] = out.size() - 1;
        if (cls == 9 && charmaker::needsWaist(top, bottom))
            if (DrawModel w = d; (w.model = as(top)) != 0) w.charWaist = true, out.push_back(w);
        if (cls == 8 && top == 2 && !pcType(2)) {
            DrawModel coat = c;
            coat.model = 0xB5;
            out.push_back(coat);
        }
    }
    charmaker_lent(type, out, 0);
    charmaker_fit(out.empty() ? 0 : out.front().body, type, out, 0, root);
    auto between = [&](int skin, size_t a, size_t b) {
        if (a == SIZE_MAX || b == SIZE_MAX || pcType(skin == kSophieStrip ? 34 : skin)) return;
        SkinDraw c{skin, {}, {}};
        std::copy(out[a].m, out[a].m + 12, c.a), std::copy(out[b].m, out[b].m + 12, c.b);
        skins.push_back(c);
    };
    between(top, at[8], at[9]);   // (a top without a belly: the view has no such skin)
    if (bottom == 34) between(kSophieStrip, at[10], at[11]);
    charmaker_finish(0, type, out, 0, skins, 0);
    if (plain < out.size()) out[plain].charLook = uint8_t(type + 1);
    charmaker_skins(skins, 0);
    if (p.special == charmaker::kMagician && at[9] != SIZE_MAX) {   // (creator2: his horns went through the roof: seated smaller, about the hips)
        constexpr float k = 0.70f;
        const float hip[3] = {out[at[9]].m[9], out[at[9]].m[10], out[at[9]].m[11]};
        for (DrawModel& d : out)
            for (int i = 0; i < 12; ++i) d.m[i] = i < 9 ? d.m[i] * k : hip[i - 9] + (d.m[i] - hip[i - 9]) * k;
    }
    for (int q = 0; q < 4; ++q)
        if (&preset == charmaker_seat(q)) {
            for (DrawModel& d : out) d.charSeat = int8_t(q);
            for (SkinDraw& s : skins) s.charSeat = int8_t(q);
        }
    parts = std::move(out);
    dressCustom_ = was;
}

// creator: charmaker::fitParts on this body's draws: every draw of a joint moved with it
void Runtime::charmaker_fit(uint32_t body, int from, std::vector<DrawModel>& d, size_t first, const float* bodyAxes)
{
    if (!dressCustom_) return;
    auto treeOf = [&](int type) -> const charmaker::FitTree& { return charmaker_tree(type); };
    std::map<int, std::array<float, 12>> m, was;
    for (size_t i = first; i < d.size(); ++i)
        if (d[i].body == body && !d[i].shadow && d[i].joint >= 0 && !m.count(d[i].joint)) std::copy(d[i].m, d[i].m + 12, m[d[i].joint].begin());
    was = m;
    float axes[9];
    for (int k = 0; k < 9; ++k) axes[k] = bodyAxes ? bodyAxes[k] : mem.f32(body + 0x1E4 + 4 * uint32_t(k));
    charmaker::fitParts(*dressCustom_, treeOf(from), treeOf, axes, m);
    for (size_t i = first; i < d.size(); ++i)
        if (const auto a = m.find(d[i].joint), b = was.find(d[i].joint); d[i].body == body && a != m.end() && b != was.end())
            for (size_t k = 9; k < 12; ++k) d[i].m[k] += a->second[k] - b->second[k];
}

void Runtime::charmaker_finish(uint32_t body, int from, std::vector<DrawModel>& d, size_t first, std::vector<SkinDraw>& s, size_t firstSkin)
{
    (void)body;
    const charmaker::Preset* p = dressCustom_;
    if (!p || first >= d.size())
        return;
    const float height = float(p->height) / 100.0f, build = float(p->build) / 100.0f, head = float(p->head) / 100.0f;
    charmaker_head_turn(from, d, first);
    float feet[3] = {0, 0, 0};
    int nFeet = 0;
    for (size_t i = first; i < d.size(); ++i) {
        DrawModel& m = d[i];
        if (m.shadow || m.joint < 0 || m.joint >= 31)
            continue;
        const int cls = mem.at<int8_t>(kPartRoles + uint32_t(from) * 0xF8 + uint32_t(m.joint) * 8 + 3);
        const int slot = charmaker::slotOfPart(p->group(), cls);
        // the colors: skin on the parts that show it, the slot's own color on the other pixels (the head's: the hair; maker2:
        // the waist the top's, a person's clothes parts all clothes: charmaker::partShowsSkin)
        int skin, other;
        charmaker::partTints(*p, cls, skin, other);
        for (int q = 0; q < 4; ++q)
            if (p == actorCustom[q]) m.charSeat = int8_t(q);
        m.charThird = p->special == charmaker::kMagician && cls == 1 ? p->tint[charmaker::kTintBottom] : charmaker::hemColor(*p, cls, pcType(p->part[charmaker::kSlotTop]));
        m.charMode = uint8_t((skin >= 0 ? 1 : 0) | (other >= 0 ? 2 : 0) | (m.charThird >= 0 ? 32 : 0));
        m.charSkin = uint32_t(std::max(skin, 0)), m.charOther = uint32_t(std::max(other, 0));
        m.charLook = uint8_t(p->part[slot] + 1), m.charCls = int8_t(cls);
        if (m.model == kGunOnlyKey || m.model == 0x71B)   // (the gun in a creature's hand: no color of his)
            m.charMode = 0, m.charSeat = -1;
        else if ((p->group() == charmaker::kCreature || p->special != charmaker::kNoSpecial) && (m.model == kPlayerGunHand || m.model == kPlayerEmptyHand || m.model == 0x716 || m.model == 0x2B3))
            m.charLook = 2 + 1;   // (the PC models keep the players' own gun hand on a creature: its skin, not its gun)
        m.push = charmaker::partPush(*p, cls);
        if (m.charWaist) {
            const int top = p->part[charmaker::kSlotTop];
            m.charMode = 2, m.charThird = -1, m.charOther = uint32_t(charmaker::waistColor(*p, pcType(top)));
            m.charLook = uint8_t(top + 1), m.push = 0.6f;
        }
        // build: every part thicker (its own y / z axes: a part's x runs along its bone, the chest's up the spine; the
        // joints stay where they are)
        for (int k = 0; k < 3; ++k)
            m.m[3 + k] *= build, m.m[6 + k] *= build;
        if (cls == 1)   // the head about its joint
            for (int k = 0; k < 9; ++k)
                m.m[k] *= head;
        if (cls == 14 || cls == 15)   // (the feet: the height's pivot, so they stay on the floor)
            for (int k = 0; k < 3; ++k)
                feet[k] += m.m[9 + k], ++nFeet;
    }
    if (nFeet == 0 || height == 1.0f)
        return;
    for (float& f : feet)
        f /= float(nFeet / 3);
    auto grow = [&](float* m) {
        for (int k = 0; k < 9; ++k)
            m[k] *= height;
        for (int k = 0; k < 3; ++k)
            m[9 + k] = feet[k] + (m[9 + k] - feet[k]) * height;
    };
    for (size_t i = first; i < d.size(); ++i)
        if (!d[i].shadow)
            grow(d[i].m);
    for (size_t i = firstSkin; i < s.size(); ++i)   // (the body's own skins: their anchors on the grown parts)
        grow(s[i].a), grow(s[i].b);
}

// makerpolish: a head built turned in its node (Dr. Curien's, charmaker::headFix) on the body the seat's motions pose:
// the head's parts (class 1) turned by the fix about the head's joint, as the Gallery's turntable does. The draw
// matrices (m[3j..3j+2]: axis j) are in the motions' space: their head-on-chest turn under a cut-scene sits 11-59 degrees
// from the family's mean (measured: the other layouts 85-180), so the fix applies as it is
void Runtime::charmaker_head_turn(int from, std::vector<DrawModel>& d, size_t first) const
{
    const charmaker::Preset* p = dressCustom_;
    const float* fix = p ? charmaker::headFix(p->part[charmaker::kSlotHead]) : nullptr;
    if (!fix)
        return;
    float c[9];   // (row-major, the draw space)
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            c[i * 3 + j] = fix[i * 3 + j];
    auto cls = [&](const DrawModel& m) {
        return m.shadow || m.joint < 0 || m.joint >= 31 ? -1 : int(mem.at<int8_t>(kPartRoles + uint32_t(from) * 0xF8 + uint32_t(m.joint) * 8 + 3));
    };
    size_t h = d.size();
    for (size_t i = first; i < d.size() && h == d.size(); ++i)
        if (cls(d[i]) == 1)
            h = i;   // (the topmost head part: drawn first)
    if (h == d.size())
        return;
    // R: the head's axes (m[3j..3j+2]: axis j), normalised; T = R c R^T, applied to every head part about the joint
    float R[9];
    for (int j = 0; j < 3; ++j) {
        const float* a = d[h].m + 3 * j;
        const float l = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
        for (int i = 0; i < 3; ++i) R[i * 3 + j] = l > 0 ? a[i] / l : 0;
    }
    float T[9];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            float s = 0;
            for (int k = 0; k < 3; ++k)
                for (int l = 0; l < 3; ++l) s += R[i * 3 + k] * c[k * 3 + l] * R[j * 3 + l];
            T[i * 3 + j] = s;
        }
    const float piv[3] = {d[h].m[9], d[h].m[10], d[h].m[11]};
    for (size_t i = first; i < d.size(); ++i) {
        if (cls(d[i]) != 1)
            continue;
        float* m = d[i].m;
        for (int j = 0; j < 4; ++j) {   // (the three axes, then the place about the joint)
            float v[3] = {m[3 * j], m[3 * j + 1], m[3 * j + 2]};
            if (j == 3)
                for (int k = 0; k < 3; ++k) v[k] -= piv[k];
            for (int r = 0; r < 3; ++r)
                m[3 * j + r] = T[r * 3] * v[0] + T[r * 3 + 1] * v[1] + T[r * 3 + 2] * v[2] + (j == 3 ? piv[r] : 0.0f);
        }
    }
}

// the skins (the bellies, Sophie's strip: skin) in the preset's skin color
void Runtime::charmaker_skins(std::vector<SkinDraw>& s, size_t firstSkin) const
{
    const charmaker::Preset* p = dressCustom_;
    if (!p)
        return;
    for (size_t i = firstSkin; i < s.size(); ++i)
        for (int q = 0; q < 4; ++q)
            if (p == actorCustom[q]) s[i].charSeat = int8_t(q);
    for (size_t i = firstSkin; i < s.size(); ++i)   // creator: drawn as their creature's own (its area and colour rows)
        s[i].charLook = uint8_t((s[i].type == kSophieStrip ? 34 : s[i].type) + 1);
    const int skin = p->tint[charmaker::kTintSkin];   // (the belly: skin, or the top's clothes)
    for (size_t i = firstSkin; i < s.size(); ++i) {
        const int cloth = p->tint[s[i].type == kSophieStrip ? charmaker::kTintBottom : charmaker::kTintTop];
        if (skin < 0 && cloth < 0)
            continue;
        s[i].charMode = uint8_t((skin >= 0 ? 1 : 0) | (cloth >= 0 ? 2 : 0));
        s[i].charSkin = uint32_t(std::max(skin, 0)), s[i].charOther = uint32_t(std::max(cloth, 0));
    }
}

// the preset's hurt sound as Game::seat_hurt (game/hurt_sound.h; the zombies' from their hit-voice table)
uint32_t Runtime::charmaker_hurt_cue(const charmaker::Preset& p) const
{
    const bool m = mem.mapped(G::enemy_voice_sounds);
    return hurtsound::seatHurt(p, m ? mem.u32(G::enemy_voice_sounds + 0x10) : 0, m ? mem.u32(G::enemy_voice_sounds + 0x14) : 0);
}

// a part map between two types of different families (the players' tree and the zombies'): part model by part class,
// the k-th node of a class in tree order to the k-th of the same class (both trees have classes 1-15 once, 14 / 15
// twice: the feet and toes); the head's joint too (the talking heads' mouth frames, coop4_copy_model's fallback).
// coop4_part_map's own map when the trees match
const std::map<uint32_t, uint32_t>& Runtime::charmaker_part_map(int from, int to)
{
    const std::map<uint32_t, uint32_t>& same = coop4_part_map(from, to);
    if (!same.empty() || from < 0 || to < 0 || from >= 100 || to >= 100)
        return same;
    const uint64_t key = (uint64_t(uint32_t(from)) << 32) | uint32_t(to);
    if (auto it = charClassMaps_.find(key); it != charClassMaps_.end())
        return it->second;
    std::map<uint32_t, uint32_t>& out = charClassMaps_[key];
    auto nodes = [&](int type) {   // (class, model, joint) in tree order
        std::vector<std::array<int64_t, 3>> v;
        std::function<void(uint32_t, int)> walk = [&](uint32_t n, int depth) {
            if (n == 0 || depth > 16 || v.size() > 40)
                return;
            const int32_t joint = mem.at<int32_t>(n + 0x14);
            const int cls = joint >= 0 && joint < 31 ? mem.at<int8_t>(kPartRoles + uint32_t(type) * 0xF8 + uint32_t(joint) * 8 + 3) : -1;
            v.push_back({cls, int64_t(mem.u32(n)), joint});
            const int32_t k = mem.at<int32_t>(n + 0x18);
            for (int32_t i = 0; i >= 0 && i < k && k <= 32; ++i)
                walk(mem.u32(n + 0x1C + 4 * uint32_t(i)), depth + 1);
        };
        const uint32_t h = mem.u32(G::creature_type_headers + 4 * uint32_t(type));
        const int32_t k = h ? mem.at<int32_t>(h + 0x18) : 0;
        for (int32_t i = 0; i >= 0 && i < k && k <= 32; ++i)
            walk(mem.u32(h + 0x1C + 4 * uint32_t(i)), 1);
        return v;
    };
    const auto a = nodes(from), b = nodes(to);
    std::map<int, int> seenA;
    for (const auto& na : a) {
        if (na[0] < 1 || na[1] == 0)
            continue;
        const int k = seenA[int(na[0])]++;
        int seen = 0;
        for (const auto& nb : b)
            if (nb[0] == na[0] && seen++ == k) {
                if (nb[1] != 0)
                    out[uint32_t(na[1])] = uint32_t(nb[1]);
                if (na[0] == 1)
                    coop4JointMaps_[key][int(na[2])] = uint32_t(nb[1]);
                break;
            }
    }
    if (log)
        log("charmaker: type " + std::to_string(from) + " -> " + std::to_string(to) + " by part class: " + std::to_string(out.size()) + " models");
    return out;
}

}   // namespace hotd::game
