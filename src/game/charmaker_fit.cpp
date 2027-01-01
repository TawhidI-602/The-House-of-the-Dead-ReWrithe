// The Character Creator's joints (charmaker.h fitParts): a part hangs where the part it hangs from has its joint, whatever body
// the motion is played on (game/zombieplay.cpp retarget does this for one whole creature; here each part has its own)
#include "game/charmaker.h"

#include <cmath>

namespace hotd::game::charmaker {

namespace {
using M = std::array<float, 12>;   // the images of the x, y, z axes, then the place (DrawModel::m)

void turn(const float* r, const float v[3], float o[3])
{
    for (int i = 0; i < 3; ++i) o[i] = r[i] * v[0] + r[3 + i] * v[1] + r[6 + i] * v[2];
}
// v in r's axes (r: a turn, at most a mirror and one scale)
void turnBack(const float* r, const float v[3], float o[3])
{
    for (int j = 0; j < 3; ++j) {
        const float* a = r + 3 * j;
        const float n = a[0] * a[0] + a[1] * a[1] + a[2] * a[2];
        o[j] = n > 0 ? (a[0] * v[0] + a[1] * v[1] + a[2] * v[2]) / n : 0;
    }
}
// the node of `t` that is the k-th of its class there, as node i is in `from`; -1 none
int mateOf(const FitTree& from, size_t i, const FitTree& t)
{
    int k = 0;
    for (size_t j = 0; j < i; ++j) k += from[j].cls == from[i].cls ? 1 : 0;
    for (size_t j = 0; j < t.size(); ++j)
        if (t[j].cls == from[i].cls && k-- == 0) return int(j);
    return -1;
}
int chestOf(const FitTree& t)
{
    for (size_t j = 0; j < t.size(); ++j)
        if (t[j].cls == 8) return int(j);
    return -1;
}
}   // namespace

void fitParts(const Preset& p, const FitTree& from, const std::function<const FitTree&(int)>& treeOf, const float body[9], std::map<int, M>& m)
{
    const std::map<int, M> old = m;
    const int chest = chestOf(from);
    // node i's joint on its parent (rot: its axes): from where the body has it (`was`) to where the parent's creature has it
    // (`want`); a joint that is not where the body's tree says (a mirrored motion's feet): moved with its parent only
    auto place = [&](int role, const float* rot, const M& parentOld, const M& parentNew, const float was[3], const float want[3]) {
        const M& o = old.at(role);
        const float d[3] = {o[9] - parentOld[9], o[10] - parentOld[10], o[11] - parentOld[11]};
        float in[3], w[3];
        turnBack(rot, d, in);
        bool same = true;
        float to[3];
        for (int k = 0; k < 3; ++k) {
            same = same && std::fabs(std::fabs(in[k]) - std::fabs(was[k])) < 0.05f;
            to[k] = in[k] * was[k] < 0 ? -want[k] : want[k];   // (a mirrored motion: the other way)
        }
        if (same) turn(rot, to, w);
        M& n = m[role];
        for (int k = 0; k < 3; ++k) n[size_t(9 + k)] = parentNew[size_t(9 + k)] + (same ? w[k] : d[k]);
    };
    for (size_t i = 0; i < from.size(); ++i) {   // (parents come before their children)
        const FitNode& f = from[i];
        if (!m.count(f.role)) continue;
        if (f.parent < 0) {   // the hips under the chest, as far as the top's creature has them
            if (f.cls != 9 || chest < 0 || !old.count(from[size_t(chest)].role)) continue;
            const FitTree& t = treeOf(p.part[kSlotTop]);
            const int a = mateOf(from, i, t), c = chestOf(t);
            if (a < 0 || c < 0 || t[size_t(a)].parent >= 0 || t[size_t(c)].parent >= 0) continue;
            float was[3], want[3];
            for (int k = 0; k < 3; ++k) was[k] = f.off[k] - from[size_t(chest)].off[k], want[k] = t[size_t(a)].off[k] - t[size_t(c)].off[k];
            const M& root = old.at(from[size_t(chest)].role);
            place(f.role, body, root, root, was, want);
            continue;
        }
        const FitNode& par = from[size_t(f.parent)];
        if (!old.count(par.role)) continue;
        const FitTree& t = treeOf(p.part[slotOfPart(p.group(), par.cls)]);
        const int a = mateOf(from, i, t);
        const bool hangs = a >= 0 && t[size_t(a)].parent >= 0 && t[size_t(t[size_t(a)].parent)].cls == par.cls;
        place(f.role, old.at(par.role).data(), old.at(par.role), m.at(par.role), f.off, hangs ? t[size_t(a)].off : f.off);
    }
    // the feet stay where they stood (on average): the whole body moved back
    float shift[3] = {0, 0, 0};
    int feet = 0;
    for (const FitNode& f : from)
        if ((f.cls == 14 || f.cls == 15) && m.count(f.role)) {
            for (int k = 0; k < 3; ++k) shift[k] += old.at(f.role)[size_t(9 + k)] - m.at(f.role)[size_t(9 + k)];
            ++feet;
        }
    if (feet > 0)
        for (auto& [role, x] : m)
            for (int k = 0; k < 3; ++k) x[size_t(9 + k)] += shift[k] / float(feet);
}

}   // namespace hotd::game::charmaker
