// The Character Creator's pack characters audited (packparts.h): --creator-gaps <mods folder> <regions> <out.tsv> [group] [motion prefix,...]
// The seats' bodies in HOTD1's own motions (Rogan's; the creatures too: they play a seat): for every head on every top and every top on
// every bottom of a family, how tall an opening is seen from inside the neck / the waist, over what the two own bodies have in that frame.
// Rays every 3 degrees from a point in the neck (the waist); the tallest run that meets nothing. Units of the game's body (23 a man)
#include "assets/arcade_anim.h"
#include "assets/mods.h"
#include "assets/rig_mix.h"
#include "game/modchars.h"
#include "game/packparts.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

namespace hotd::game::packparts {
namespace {
using rig::V3;
constexpr float kPi = 3.14159265f, kLimit = 0.25f;
V3 sub(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 cross(const V3& a, const V3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
float dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 unit(const V3& a)
{
    const float l = std::sqrt(dot(a, a));
    return l > 0 ? V3{a[0] / l, a[1] / l, a[2] / l} : a;
}
struct Tri { V3 a, e1, e2; };

// the tallest run of open rays round `up`, from elevation e0 to e1 (degrees), 1.5 units from the axis
float openRun(const std::vector<Tri>& tris, const V3& o, const V3& up, const V3& front, int e0, int e1, float unitLen)
{
    const V3 s = unit(cross(up, front)), f = cross(s, up);
    float worst = 0;
    for (int az = 0; az < 360; az += 3) {
        const float ca = std::cos(float(az) * kPi / 180), sa = std::sin(float(az) * kPi / 180);
        int run = 0;
        for (int el = e0; el <= e1; el += 3) {
            const float ce = std::cos(float(el) * kPi / 180), se = std::sin(float(el) * kPi / 180);
            V3 d;
            for (size_t i = 0; i < 3; ++i) d[i] = ce * (ca * f[i] + sa * s[i]) + se * up[i];
            bool hit = false;
            for (const Tri& t : tris) {
                const V3 p = cross(d, t.e2);
                const float det = dot(t.e1, p);
                if (std::fabs(det) < 1e-9f) continue;
                const V3 q = sub(o, t.a), r = cross(q, t.e1);
                const float u = dot(q, p) / det, v = dot(d, r) / det;
                if (u >= -0.004f && v >= -0.004f && u + v <= 1.004f && dot(t.e2, r) / det > 1e-4f) { hit = true; break; }
            }
            run = hit ? 0 : run + 1;
            worst = std::max(worst, float(run) * 3 * kPi / 180 * 1.5f * unitLen);
        }
    }
    return worst;
}

struct Frame { int motion, frame; rig::GamePose pose; };
struct Gaps { std::vector<float> neck, waist, poke; };

// the share (percent) of the rays out from the hips that meet the bottom outside the top's cloth (a coat with trousers through it)
float poking(const std::vector<Tri>& coat, const std::vector<Tri>& under, const V3& o, const V3& up, const V3& front)
{
    const V3 s = unit(cross(up, front)), f = cross(s, up);
    int over = 0, all = 0;
    auto far2 = [&](const std::vector<Tri>& tris, const V3& d) {
        float best = -1;
        for (const Tri& t : tris) {
            const V3 p = cross(d, t.e2);
            const float det = dot(t.e1, p);
            if (std::fabs(det) < 1e-9f) continue;
            const V3 q = sub(o, t.a), r = cross(q, t.e1);
            const float u = dot(q, p) / det, v = dot(d, r) / det, w = dot(t.e2, r) / det;
            if (u >= 0 && v >= 0 && u + v <= 1 && w > best) best = w;
        }
        return best;
    };
    for (int az = 0; az < 360; az += 5)
        for (int el = -60; el <= 15; el += 5) {
            const float ca = std::cos(float(az) * kPi / 180), sa = std::sin(float(az) * kPi / 180), ce = std::cos(float(el) * kPi / 180), se = std::sin(float(el) * kPi / 180);
            V3 d;
            for (size_t i = 0; i < 3; ++i) d[i] = ce * (ca * f[i] + sa * s[i]) + se * up[i];
            const float c = far2(coat, d);
            if (c <= 0) continue;
            ++all;
            const float b = far2(under, d);
            over += b > c + 0.9f * rig::MixedRig::kOver && b < c + 2.0f;   // (nearer: the coat is drawn over it; further out: a lifted leg)
        }
    return all ? 100.0f * float(over) / float(all) : 0.0f;
}

Gaps measure(const rig::MixedRig& mx, const rig::GameRig& g, const std::vector<Frame>& frames, bool neck, bool waist)
{
    const rig::RigModel& m = mx.model;
    std::vector<char> top(m.triRegion.size(), 0);
    for (const auto& d : mx.draws)
        if (d.slot == rig::kMixTop) std::fill_n(top.begin() + std::ptrdiff_t(mx.firstTri[size_t(d.mesh)] + d.first), d.count, char(1));
    Gaps out;
    const rig::Fit fit = rig::fitRig(m, g);
    std::vector<float> mats, pos;
    const int hb = m.boneOfRole[rig::kHead], cb = m.boneOfRole[rig::kChest], hips = m.boneOfRole[rig::kHips];
    for (const Frame& fr : frames) {
        out.neck.push_back(0), out.waist.push_back(0), out.poke.push_back(0);
        if (!rig::poseRig(m, fit, g, fr.pose, mats)) continue;
        rig::skinRig(m, mats, pos);
        auto at = [&](int b, const V3& p) {
            const float* q = &mats[size_t(b) * 12];
            return V3{q[0] * p[0] + q[1] * p[1] + q[2] * p[2] + q[9], q[3] * p[0] + q[4] * p[1] + q[5] * p[2] + q[10], q[6] * p[0] + q[7] * p[1] + q[8] * p[2] + q[11]};
        };
        auto joint = [&](int b, float up) { V3 p = m.bones[size_t(b)].rest; p[1] += up; return at(b, p); };
        auto collect = [&](std::initializer_list<int> roles, int slotTop = -1, bool whole = false) {
            std::vector<Tri> t;
            for (size_t i = 0; i < m.triRegion.size(); ++i) {
                if (slotTop >= 0 && top[i] != slotTop) continue;
                if (m.triVariant[i] >= 0 || (i < m.triHeld.size() && m.triHeld[i])) continue;
                bool in = whole;   // (whole: every corner on those parts: not the waist belt of a tucked shirt)
                for (size_t c = i * 3; c < i * 3 + 3 && in == whole; ++c) in = std::find(roles.begin(), roles.end(), m.boneRegion[m.corners[c].j[0]]) != roles.end();
                if (!in) continue;
                const V3 a{pos[i * 9], pos[i * 9 + 1], pos[i * 9 + 2]}, b{pos[i * 9 + 3], pos[i * 9 + 4], pos[i * 9 + 5]}, c{pos[i * 9 + 6], pos[i * 9 + 7], pos[i * 9 + 8]};
                t.push_back({a, sub(b, a), sub(c, a)});
            }
            return t;
        };
        const float k = fit.k * fr.pose.scale;
        const V3 cu = unit(sub(joint(cb, 1), joint(cb, 0))), hu = unit(sub(joint(hips, 1), joint(hips, 0)));
        V3 fp = m.bones[size_t(cb)].rest;
        fp[2] += 1;
        const V3 front = unit(sub(at(cb, fp), joint(cb, 0)));
        if (neck) {
            const auto t = collect({rig::kChest, rig::kHead, rig::kUpperArmL, rig::kUpperArmR});
            const V3 h = joint(hb, 0);
            V3 o = h, o2 = h;
            for (size_t i = 0; i < 3; ++i) o[i] -= 0.15f * k * cu[i], o2[i] += 0.25f * k * cu[i];
            out.neck.back() = std::max(openRun(t, o, cu, front, -30, 45, 1), openRun(t, o2, cu, front, -45, 30, 1));
        }
        if (waist) {
            const auto t = collect({rig::kChest, rig::kHips, rig::kThighL, rig::kThighR});
            const V3 up = unit({cu[0] + hu[0], cu[1] + hu[1], cu[2] + hu[2]}), c = joint(cb, 0), h = joint(hips, 0);
            V3 mid, low = h, high = c;
            for (size_t i = 0; i < 3; ++i) mid[i] = (c[i] + h[i]) / 2, low[i] -= 0.6f * k * hu[i], high[i] += 0.3f * k * cu[i];
            out.poke.back() = poking(collect({rig::kHips, rig::kThighL, rig::kThighR}, 1, true), collect({rig::kHips, rig::kThighL, rig::kThighR}, 0), h, hu, front);
            out.waist.back() = std::max({openRun(t, low, up, front, -10, 60, 1), openRun(t, mid, up, front, -45, 45, 1), openRun(t, high, up, front, -60, 10, 1)});
        }
    }
    return out;
}
// how the legs stand: the drawn height, the legs' height (thigh joint over ankle), the knees' and the feet's width apart.
// `stance`: HOTD1's standing pose (as the Creator stood them before), else the mix's own idle clip
struct Stand { float v[4] = {0, 0, 0, 0}; };
Stand standing(const rig::MixedRig& mx, const rig::GameRig& g, const rig::GamePose* stance)
{
    const rig::RigModel& m = mx.model;
    const rig::Fit fit = rig::fitRig(m, g);
    std::vector<float> mats, pos;
    Stand out;
    if (stance) {
        if (!rig::poseRig(m, fit, g, *stance, mats)) return out;
    } else {
        if (!m.skin || m.skin->clips.empty()) return out;
        const ImportSkin::Clip& c = m.skin->clips.front();
        rig::poseClip(m, c, 0.0f, rig::clipBody(m, fit, c), rig::V3{0, 0, 0}, fit.k, mats);
    }
    rig::skinRig(m, mats, pos);
    const V3 up = unit(g.up), side = unit(cross(up, g.fwd));
    auto joint = [&](int role) {
        const int b = m.boneOfRole[size_t(role)];
        const V3& p = m.bones[size_t(b)].rest;
        const float* q = &mats[size_t(b) * 12];
        return V3{q[0] * p[0] + q[1] * p[1] + q[2] * p[2] + q[9], q[3] * p[0] + q[4] * p[1] + q[5] * p[2] + q[10], q[6] * p[0] + q[7] * p[1] + q[8] * p[2] + q[11]};
    };
    float lo = 1e9f, hi = -1e9f;
    for (size_t t = 0; t < m.triRegion.size(); ++t) {
        if (m.triVariant[t] >= 0 || (t < m.triHeld.size() && m.triHeld[t])) continue;
        for (size_t c = t * 3; c < t * 3 + 3; ++c) {
            const float y = dot(V3{pos[c * 3], pos[c * 3 + 1], pos[c * 3 + 2]}, up);
            lo = std::min(lo, y), hi = std::max(hi, y);
        }
    }
    out.v[0] = hi - lo;
    out.v[1] = (dot(sub(joint(rig::kThighL), joint(rig::kFootL)), up) + dot(sub(joint(rig::kThighR), joint(rig::kFootR)), up)) / 2;
    out.v[2] = std::fabs(dot(sub(joint(rig::kShinL), joint(rig::kShinR)), side));
    out.v[3] = std::fabs(dot(sub(joint(rig::kFootL), joint(rig::kFootR)), side));
    return out;
}
}   // namespace

int auditGaps(const std::string& root, const std::string& regions, const std::string& file, int onlyGroup, const std::string& prefixes)
{
    CreatureAnimations anim;
    std::string err;
    if (!anim.load(regions, err)) { std::fprintf(stderr, "--creator-gaps: %s\n", err.c_str()); return -1; }
    modchars::load(findModPacks(std::vector<std::string>{root}));
    FILE* f = std::fopen(file.c_str(), "w");
    if (!f) return -1;
    std::fprintf(f, "place\tgroup\tone\tother\tgap\tmotion\tframe\tframes_over\tframes\n");
    const rig::GameRig g = rig::buildGameRig(anim, 2);
    // the frames: of every motion named so, those where the head turns furthest on the chest, the chest and the thighs on the hips
    std::vector<Frame> all, frames;
    std::vector<Xform> xf;
    for (int m = 0; m < anim.motionCount(); ++m) {
        if (anim.motionJoints(m) != anim.skeleton(2).joints) continue;
        bool in = false;
        for (size_t a = 0; a < prefixes.size() && !in;) {
            const size_t e = std::min(prefixes.find(',', a), prefixes.size());
            in = anim.motionName(m).rfind(prefixes.substr(a, e - a), 0) == 0;
            a = e + 1;
        }
        const int n = anim.motionFrames(m);
        for (int k = 1; in && k <= n; k += std::max(1, n / 24)) {
            anim.pose(2, m, k, xf);
            all.push_back({m, k, rig::gamePoseOf(g, xf)});
        }
    }
    if (all.empty()) { std::fprintf(stderr, "--creator-gaps: no motion named %s\n", prefixes.c_str()); std::fclose(f); return -1; }
    std::map<size_t, bool> pick;
    for (const auto& [parent, child] : {std::pair<int, int>{rig::kChest, rig::kHead}, {rig::kHips, rig::kChest}, {rig::kHips, rig::kThighL}, {rig::kHips, rig::kThighR}})
        for (int e = 0; e < 9; ++e)
            for (float sign : {1.0f, -1.0f}) {
                size_t best = 0;
                float most = -1e9f;
                for (size_t i = 0; i < all.size(); ++i) {
                    const rig::M3 &p = all[i].pose.rot[size_t(parent)], &c = all[i].pose.rot[size_t(child)];
                    float v = 0;
                    for (int q = 0; q < 3; ++q) v += p[size_t(q * 3 + e / 3)] * c[size_t(q * 3 + e % 3)];
                    if (v * sign > most) most = v * sign, best = i;
                }
                pick[best] = true;
            }
    for (size_t i = 0; i < all.size(); i += std::max<size_t>(1, all.size() / 16)) pick[i] = true;
    for (const auto& [i, y] : pick) frames.push_back(all[i]);
    std::printf("creator-gaps: %zu frames of %zu (%s)\n", frames.size(), all.size(), prefixes.c_str());
    int bad = 0;
    for (int gr = 0; gr < charmaker::kGroups; ++gr) {
        if (onlyGroup >= 0 && gr != onlyGroup) continue;
        std::map<int, Gaps> own;
        const bool stand = std::getenv("HOTD_CREATOR_STAND") != nullptr;   // (only the standing proportions)
        auto preset = [&](int h, int t, int b) {
            charmaker::Preset p;
            p.body = charmaker::bodiesOf(gr).front().type;
            p.pack[charmaker::kSlotBody] = p.pack[charmaker::kSlotTop] = idOf(nameOf(t));
            p.pack[charmaker::kSlotHead] = idOf(nameOf(h)), p.pack[charmaker::kSlotBottom] = idOf(nameOf(b));
            return p;
        };
        if (stand) {
            const int type = charmaker::bodiesOf(gr).front().type, idle = [&] {
                for (int m = 0; m < anim.motionCount(); ++m)
                    if (anim.motionName(m) == (gr == charmaker::kCreature ? "MO_z_kamae_a" : "MO_p_l_tomari")) return m;
                return 0;
            }();
            const rig::GameRig gg = rig::buildGameRig(anim, type);
            anim.pose(type, idle, 1, xf);
            const rig::GamePose before = rig::gamePoseOf(gg, xf);
            for (int t : bodies(gr))
                for (int b : bodies(gr)) {
                    if (wholeOnly(t) || wholeOnly(b) || !sameFamily(t, b) || !pairWorks(t, b)) continue;
                    const auto m = mixed(preset(t, t, b)), mine = mixed(preset(b, b, b));
                    if (!m || !mine) continue;
                    const Stand a = standing(*m, gg, nullptr), o = standing(*mine, gg, nullptr), was = standing(*m, gg, &before);
                    std::fprintf(f, "stand\t%s\t%s\t%s", charmaker::groupName(gr), nameOf(t).c_str(), nameOf(b).c_str());
                    for (const Stand* q : {&was, &a, &o})
                        for (float v : q->v) std::fprintf(f, "\t%.3f", v);
                    std::fprintf(f, "\n");
                }
            continue;
        }
        for (int i : bodies(gr))
            if (const auto m = mixed(preset(i, i, i)); m && !wholeOnly(i)) own[i] = measure(*m, g, frames, true, true);
        int pairs[2] = {0, 0}, over[3] = {0, 0, 0};
        for (const auto& [a, ga] : own)
            for (const auto& [b, gb] : own) {
                if (a == b || !sameFamily(a, b)) continue;
                for (int place = 0; place < 2; ++place) {   // (0: the head a on the top b; 1: the top a on the bottom b)
                    if (place && !pairWorks(a, b)) continue;
                    const auto m = place ? mixed(preset(a, a, b)) : mixed(preset(a, b, b));
                    if (!m) continue;
                    const Gaps q = measure(*m, g, frames, !place, place != 0);
                    const std::vector<float>&v = place ? q.waist : q.neck, &va = place ? ga.waist : ga.neck, &vb = place ? gb.waist : gb.neck;
                    float worst = 0;
                    size_t at = 0;
                    int n = 0;
                    for (size_t i = 0; i < frames.size(); ++i) {
                        const float d = v[i] - std::max(va[i], vb[i]);
                        n += d > kLimit;
                        if (d > worst) worst = d, at = i;
                    }
                    ++pairs[place], over[place] += worst > kLimit;
                    if (place) {
                        float most = 0;
                        size_t when = 0;
                        for (size_t i = 0; i < frames.size(); ++i)
                            if (const float d = q.poke[i] - std::max(ga.poke[i], gb.poke[i]); d > most) most = d, when = i;
                        over[2] += most > 2.0f;
                        std::fprintf(f, "poke\t%s\t%s\t%s\t%.1f\t%s\t%d\t0\t%zu\n", charmaker::groupName(gr), nameOf(a).c_str(), nameOf(b).c_str(), most, anim.motionName(frames[when].motion).c_str(), frames[when].frame, frames.size());
                    }
                    std::fprintf(f, "%s\t%s\t%s\t%s\t%.2f\t%s\t%d\t%d\t%zu\n", place ? "waist" : "neck", charmaker::groupName(gr), nameOf(a).c_str(), nameOf(b).c_str(), worst,
                                 anim.motionName(frames[at].motion).c_str(), frames[at].frame, n, frames.size());
                }
            }
        std::printf("creator-gaps: %s: %zu bodies; necks %d of %d pairs over %.2f, waists %d of %d, trousers through a coat %d\n", charmaker::groupName(gr), own.size(), over[0], pairs[0], kLimit, over[1], pairs[1], over[2]);
        bad += over[0] + over[1];
    }
    std::fclose(f);
    return bad;
}

} // namespace hotd::game::packparts
