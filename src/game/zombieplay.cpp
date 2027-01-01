// zombieplay (user 2026-12-17): the zombies, the Magician and Syndy as playable characters (docs/pcmode.md "Zombie
// Characters"; the roster is port/zombie_chars.h).
//
// The players' bodies in the cut-scenes are the 20-joint human skeleton (Rogan, G, the researchers ...), the zombies' are
// their own 17- / 15-part trees with the same part CLASSES (the part role table, byte 3: 1 head, 8 chest, 9 hips, 2 / 4
// / 6 and 3 / 5 / 7 the arms, 10 / 12 / 14 / 14 and 11 / 13 / 15 / 15 the legs). A zombie plays a human body by CLASS:
//   - classMap: the human parts' models -> the zombie's part of the same class (the parts it has none of: model 0, not
//     drawn: the human's coat tails, a toe the zombie does not have);
//   - retarget: each part is placed with the human's drawn JOINT TURNS (the motion's angles, whatever the cut-scene) on the
//     zombie's own bone offsets, so its limbs keep their own length and its joints meet; the body is then set so the
//     feet stand where the human's did (the zombie's legs are shorter or longer).
// Draws only: after the frame's logic, nothing here writes the address space (the game state, the proofs and netplay are
// those of the human body), the same as the other actors (game/creature.cpp actor_dress).
#include "game/runtime.h"

#include "game/unlocks.h"
#include "game/zombieplay.h"

#include "game/gallery.h"
#include "port/zombie_chars.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace hotd::game {

using G = A::G;

// ---- the part-tree dump (HOTD_ZP_DUMP=1, testing: runtime.cpp calls it at frame 5) ----
void zpDump(Runtime& rt)
{
    constexpr uint32_t kPartRoles = 0x1184E0;
    for (int t = 0; t < 94; ++t) {
        const uint32_t h = rt.mem.u32(G::creature_type_headers + 4 * uint32_t(t));
        if (h == 0 || !rt.mem.mapped(h)) {
            std::printf("ZP type %d: no header\n", t);
            continue;
        }
        std::printf("ZP type %d: scale %.2f, %d roots\n", t, rt.mem.f32(0x118060 + 4 * uint32_t(t)), int(rt.mem.at<int32_t>(h + 0x18)));
        std::function<void(uint32_t, int)> walk = [&](uint32_t a, int depth) {
            if (a == 0 || depth > 16 || !rt.mem.mapped(a))
                return;
            const int role = rt.mem.at<int32_t>(a + 0x14);
            const int cls = role >= 0 && role < 31 ? int(rt.mem.at<int8_t>(kPartRoles + uint32_t(t) * 0xF8 + uint32_t(role) * 8 + 3)) : -9;
            std::printf("ZP   %*s model %#x role %d cls %d off %.2f %.2f %.2f kids %d\n", depth * 2, "", rt.mem.u32(a), role, cls,
                        rt.mem.f32(a + 4), rt.mem.f32(a + 8), rt.mem.f32(a + 12), int(rt.mem.at<int32_t>(a + 0x18)));
            const int32_t n = rt.mem.at<int32_t>(a + 0x18);
            for (int32_t i = 0; i >= 0 && i < n && n <= 32; ++i)
                walk(rt.mem.u32(a + 0x1C + 4 * uint32_t(i)), depth + 1);
        };
        const int32_t n = rt.mem.at<int32_t>(h + 0x18);
        for (int32_t i = 0; i >= 0 && i < n && n <= 32; ++i)
            walk(rt.mem.u32(h + 0x1C + 4 * uint32_t(i)), 1);
    }
    std::fflush(stdout);
}

namespace zp {

namespace {
constexpr uint32_t kPartRoles = 0x1184E0;   // 0xF8 per type, 8 per role (byte 3: the part class)
constexpr uint32_t kShadowModels = 0x14BA80;
constexpr uint32_t kTypeScale = 0x118060;

// the arithmetic of a draw matrix (DrawModel::m: three axis columns, then the translation)
struct M {
    float r[9];   // column-major: r[3 * col + row]
    float t[3];
};
M load(const float* m)
{
    M o;
    std::memcpy(o.r, m, sizeof o.r);
    std::memcpy(o.t, m + 9, sizeof o.t);
    return o;
}
void store(const M& a, float* m)
{
    std::memcpy(m, a.r, sizeof a.r);
    std::memcpy(m + 9, a.t, sizeof a.t);
}
void mul3(const float* a, const float* b, float* o)   // o = a b (3 x 3, column-major)
{
    float t[9];
    for (int c = 0; c < 3; ++c)
        for (int r = 0; r < 3; ++r)
            t[3 * c + r] = a[r] * b[3 * c] + a[3 + r] * b[3 * c + 1] + a[6 + r] * b[3 * c + 2];
    std::memcpy(o, t, sizeof t);
}
bool inv3(const float* a, float* o)
{
    const float c00 = a[4] * a[8] - a[7] * a[5], c01 = a[7] * a[2] - a[1] * a[8], c02 = a[1] * a[5] - a[4] * a[2];
    const float det = a[0] * c00 + a[3] * c01 + a[6] * c02;
    if (std::fabs(det) < 1e-12f)
        return false;
    const float d = 1.0f / det;
    o[0] = c00 * d, o[1] = c01 * d, o[2] = c02 * d;
    o[3] = (a[6] * a[5] - a[3] * a[8]) * d, o[4] = (a[0] * a[8] - a[6] * a[2]) * d, o[5] = (a[3] * a[2] - a[0] * a[5]) * d;
    o[6] = (a[3] * a[7] - a[6] * a[4]) * d, o[7] = (a[6] * a[1] - a[0] * a[7]) * d, o[8] = (a[0] * a[4] - a[3] * a[1]) * d;
    return true;
}
void apply3(const float* r, const float* v, float* o)
{
    for (int i = 0; i < 3; ++i)
        o[i] = r[i] * v[0] + r[3 + i] * v[1] + r[6 + i] * v[2];
}

struct Node {
    uint32_t model = 0;
    int role = -1, cls = 0, parent = -1;
    float off[3] = {};   // the joint's offset as part_draw applies it: x, y, -z
};

std::vector<Node> readTree(Runtime& rt, int type)
{
    std::vector<Node> v;
    const uint32_t h = type >= 0 && type < 100 ? rt.mem.u32(G::creature_type_headers + 4 * uint32_t(type)) : 0;
    if (h == 0 || !rt.mem.mapped(h))
        return v;
    std::function<void(uint32_t, int, int)> walk = [&](uint32_t a, int parent, int depth) {
        if (a == 0 || depth > 16 || !rt.mem.mapped(a) || v.size() >= 40)
            return;
        Node n;
        n.model = rt.mem.u32(a);
        n.role = rt.mem.at<int32_t>(a + 0x14);
        n.cls = n.role >= 0 && n.role < 31 ? int(rt.mem.at<int8_t>(kPartRoles + uint32_t(type) * 0xF8 + uint32_t(n.role) * 8 + 3)) : 0;
        // MrG (cut, unfinished): his real upper arm (role 6) has no class, a second copy of it hanging from the elbow (9) has it
        if (type == 5 && (n.role == 6 || n.role == 9)) n.cls = n.role == 6 ? 2 : 0;
        // Syndy's sides are the other way round in the files (game/syndy_arms.cpp): her left arm and leg have the classes of the right
        if (type == 10 && ((n.cls >= 2 && n.cls <= 7) || (n.cls >= 10 && n.cls <= 15))) n.cls ^= 1;
        n.parent = parent;
        n.off[0] = rt.mem.f32(a + 4), n.off[1] = rt.mem.f32(a + 8), n.off[2] = -rt.mem.f32(a + 12);
        const int me = int(v.size());
        v.push_back(n);
        const int32_t k = rt.mem.at<int32_t>(a + 0x18);
        for (int32_t i = 0; i >= 0 && i < k && k <= 32; ++i)
            walk(rt.mem.u32(a + 0x1C + 4 * uint32_t(i)), me, depth + 1);
    };
    const int32_t n = rt.mem.at<int32_t>(h + 0x18);
    for (int32_t i = 0; i >= 0 && i < n && n <= 32; ++i)
        walk(rt.mem.u32(h + 0x1C + 4 * uint32_t(i)), -1, 1);
    return v;
}

// what one (human type, zombie type) pair needs, found once
struct Plan {
    uint32_t ha = 0, hb = 0;
    bool ok = false;
    std::vector<Node> h, z;
    std::vector<int> mate;                 // per human node: the zombie node (-1: none)
    std::map<uint32_t, uint32_t> models;   // human part model -> zombie part model (0: not drawn)
    std::map<int, uint32_t> joints;        // human role -> zombie part model
    float scale = 1.0f;                    // the zombie's body scale / the human's
};

Plan& planFor(Runtime& rt, int from, int to)
{
    static std::map<uint64_t, Plan> cache;
    Plan& p = cache[(uint64_t(uint32_t(from)) << 32) | uint32_t(to)];
    const uint32_t ha = rt.mem.u32(G::creature_type_headers + 4 * uint32_t(from)), hb = rt.mem.u32(G::creature_type_headers + 4 * uint32_t(to));
    if (p.ok && p.ha == ha && p.hb == hb)
        return p;
    p = {};
    p.ha = ha, p.hb = hb;
    p.h = readTree(rt, from), p.z = readTree(rt, to);
    if (p.h.size() < 15 || p.z.size() < 8)
        return p;
    p.mate.assign(p.h.size(), -1);
    std::vector<char> used(p.z.size(), 0);
    // pass 1: by class, in tree order (the foot before its toe, side A before side B as both trees list them)
    for (int c = 1; c <= 15; ++c) {
        std::vector<size_t> hi, zi;
        for (size_t i = 0; i < p.h.size(); ++i)
            if (p.h[i].cls == c)
                hi.push_back(i);
        for (size_t i = 0; i < p.z.size(); ++i)
            if (p.z[i].cls == c)
                zi.push_back(i);
        for (size_t k = 0; k < hi.size() && k < zi.size(); ++k)
            p.mate[hi[k]] = int(zi[k]), used[zi[k]] = 1;
    }
    // pass 2: a human part still without one takes the next unused child of its parent's mate (the weapon hands, the
    // iron arm: classes 16 / 17 where the humans have 6 / 3 / 5 / 7)
    for (size_t i = 0; i < p.h.size(); ++i) {
        if (p.mate[i] >= 0 || p.h[i].cls == 0 || p.h[i].parent < 0 || p.mate[size_t(p.h[i].parent)] < 0)
            continue;
        const int pm = p.mate[size_t(p.h[i].parent)];
        for (size_t k = 0; k < p.z.size(); ++k)
            if (!used[k] && p.z[k].parent == pm) {
                p.mate[i] = int(k), used[k] = 1;
                break;
            }
    }
    for (size_t i = 0; i < p.h.size(); ++i) {
        p.models[p.h[i].model] = p.mate[i] >= 0 ? p.z[size_t(p.mate[i])].model : 0u;
        if (p.mate[i] >= 0)
            p.joints[p.h[i].role] = p.z[size_t(p.mate[i])].model;
    }
    // the shadow models by role (the low-polygon dark copies the type draws under it)
    const uint32_t sa = rt.mem.u32(kShadowModels + 4 * uint32_t(from)), sb = rt.mem.u32(kShadowModels + 4 * uint32_t(to));
    if (sa != 0 && sb != 0)
        for (size_t i = 0; i < p.h.size(); ++i)
            if (const uint32_t m = rt.mem.u32(sa + 4 * uint32_t(p.h[i].role)); m != 0 && !p.models.count(m))
                p.models[m] = p.mate[i] >= 0 ? rt.mem.u32(sb + 4 * uint32_t(p.z[size_t(p.mate[i])].role)) : 0u;
    const float sf = rt.mem.f32(kTypeScale + 4 * uint32_t(from)), st = rt.mem.f32(kTypeScale + 4 * uint32_t(to));
    p.scale = sf > 0.01f && st > 0.01f ? st / sf : 1.0f;
    if (to == 5) p.scale = 0.5f / (sf > 0.01f ? sf : 1.0f);   // (MrG's own size, whatever Survival's tables hold now: he is small)
    p.ok = true;
    if (rt.log) {
        int matched = 0;
        for (int m : p.mate)
            matched += m >= 0;
        rt.log("zombieplay: type " + std::to_string(from) + " -> " + std::to_string(to) + ": " + std::to_string(matched) + " of " +
               std::to_string(p.h.size()) + " parts matched by class (" + std::to_string(p.z.size()) + " in the zombie), scale x" +
               std::to_string(p.scale));
    }
    return p;
}
} // namespace

bool isRosterType(int type)
{
    bool is = false;
    port::zp::each([&](const port::zp::Entry& e) { is = is || e.type == type; });
    return is;
}

std::vector<int> pickOrder()
{
    std::vector<int> order;
    for (int c = 1; c <= lastPick(); ++c) order.push_back(c);
    if (!unlocked()) return order;
    // the people keep their places; the creatures by the first chapter they appear in, the cut ones last (user 2026-12-28)
    const size_t creatures = size_t(port::zp::kFirst - 1);
    order.resize(creatures);
    for (int k = port::zp::kMoreFirst; k <= port::zp::kMoreLast; ++k) order.push_back(k);
    for (int c = port::zp::kFirst; c <= lastPick(); ++c) order.push_back(c);
    const auto chapter = [](int ch) { return galleryFirstChapter(port::zp::entryOf(ch)->type); };
    // (inside a chapter: the roster's, then the little ones)
    std::stable_sort(order.begin() + std::ptrdiff_t(creatures), order.end(), [&](int a, int b) {
        const int x = chapter(a), y = chapter(b);
        if (x != y) return x < y;
        return x < 99 && port::zp::isMore(b) && !port::zp::isMore(a);
    });
    return order;
}

bool classMap(Runtime& rt, int from, int to, std::map<uint32_t, uint32_t>& models, std::map<int, uint32_t>& joints)
{
    if (!isRosterType(to) || isRosterType(from) || from < 0 || from >= 100 || to < 0 || to >= 100)
        return false;
    const Plan& p = planFor(rt, from, to);
    if (!p.ok)
        return false;
    models = p.models, joints = p.joints;
    return true;
}

void retarget(Runtime& rt, uint32_t body, int from, int to, std::vector<DrawModel>& d, size_t first)
{
    if (!isRosterType(to) || isRosterType(from) || first >= d.size())
        return;
    const Plan& p = planFor(rt, from, to);
    if (!p.ok)
        return;
    // the human's drawn joint matrices by role (the first non-shadow draw of the body's joint)
    std::map<int, M> hm;
    for (size_t i = first; i < d.size(); ++i)
        if (d[i].body == body && !d[i].shadow && d[i].joint >= 0 && !hm.count(d[i].joint))
            hm[d[i].joint] = load(d[i].m);
    // the body's own matrix (its axes: the roots' offsets are in them)
    float bodyRot[9];
    for (int k = 0; k < 9; ++k)
        bodyRot[k] = rt.mem.f32(body + 0x1E4 + 4 * uint32_t(k));
    // the chest root's place anchors both roots (the zombie's chest and hips are separate roots, the hips 0.9 below)
    const Node* zChest = nullptr;
    for (const Node& n : p.z)
        if (n.cls == 8 && n.parent < 0)
            zChest = &n;
    const M* hChest = nullptr;
    for (const Node& n : p.h)
        if (n.cls == 8 && n.parent < 0 && hm.count(n.role))
            hChest = &hm[n.role];
    if (!hChest || !zChest)
        return;
    std::map<int, M> zm;   // by human role: the zombie part's new matrix
    for (size_t i = 0; i < p.h.size(); ++i) {   // parents come before their children
        const Node& hn = p.h[i];
        if (p.mate[i] < 0 || !hm.count(hn.role))
            continue;
        const Node& zn = p.z[size_t(p.mate[i])];
        const M& H = hm[hn.role];
        M Z;
        if (hn.parent < 0) {
            // a root: the human's turn on the zombie's place for it (the roots hang from the body)
            for (int k = 0; k < 9; ++k)
                Z.r[k] = H.r[k] * p.scale;
            const float o[3] = {zn.off[0] - zChest->off[0], zn.off[1] - zChest->off[1], zn.off[2] - zChest->off[2]};
            float w[3];
            apply3(bodyRot, o, w);
            for (int k = 0; k < 3; ++k)
                Z.t[k] = hChest->t[k] + w[k] * p.scale;
        } else {
            const int pr = p.h[size_t(hn.parent)].role;
            if (!zm.count(pr) || !hm.count(pr)) {
                zm[hn.role] = H;   // (the parent not drawn: as drawn)
                continue;
            }
            const M& HP = hm[pr];
            const M& ZP = zm[pr];
            float inv[9], local[9];
            if (!inv3(HP.r, inv))
                continue;
            mul3(inv, H.r, local);   // the joint's own turn
            mul3(ZP.r, local, Z.r);
            float w[3];
            apply3(ZP.r, zn.off, w);
            for (int k = 0; k < 3; ++k)
                Z.t[k] = ZP.t[k] + w[k];
        }
        zm[hn.role] = Z;
    }
    // the feet stand where the human's did: the zombie's ankles (classes 14 and 15) moved to the human's, on average
    float shift[3] = {0, 0, 0};
    int feet = 0;
    for (int c : {14, 15})
        for (size_t i = 0; i < p.h.size(); ++i)
            if (p.h[i].cls == c && p.mate[i] >= 0 && hm.count(p.h[i].role) && zm.count(p.h[i].role)) {
                for (int k = 0; k < 3; ++k)
                    shift[k] += hm[p.h[i].role].t[k] - zm[p.h[i].role].t[k];
                ++feet;
                break;
            }
    if (feet > 0)
        for (int k = 0; k < 3; ++k)
            shift[k] /= float(feet);
    for (size_t i = first; i < d.size(); ++i) {
        DrawModel& c = d[i];
        if (c.body != body || c.shadow || c.joint < 0)
            continue;
        const auto it = zm.find(c.joint);
        if (it == zm.end())
            continue;
        M z = it->second;
        for (int k = 0; k < 3; ++k)
            z.t[k] += shift[k];
        store(z, c.m);
    }
}

// ---- the unlock ----
namespace {
std::string gPrefDir;
bool gReadOnly = true;
}

void init(const std::string& prefDir, bool readOnly)
{
    gPrefDir = prefDir, gReadOnly = readOnly;
    if (std::getenv("HOTD_UNLOCK_ALL") != nullptr)   // (as the Character Maker reads it: set at all)
        unlocks::setGameClearedForTest(true);
    unlockedFlag() = unlocks::gameCleared(prefDir);
}

void onGameCleared()
{
    if (!gReadOnly && !gPrefDir.empty())
        unlocks::markGameCleared(gPrefDir);
    unlockedFlag() = true;
}

// ---- the typewriter's place on each body's back ----
TypewriterPlace typewriterPlace(int bodyType)
{
    TypewriterPlace p;
    port::zp::each([&](const port::zp::Entry& e) {
        if (e.type == bodyType) p.scale = e.tw[0], p.at[0] = e.tw[1], p.at[1] = e.tw[2], p.at[2] = e.tw[3], p.tiltDeg = e.tw[4];
    });
    return p;
}

} // namespace zp
} // namespace hotd::game
