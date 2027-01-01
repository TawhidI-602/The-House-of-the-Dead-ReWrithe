// HOTD2 add-on: a limb rolled about its own bone in the bind mesh (character_passes.h). The prototype's warpcheck.py
// fix_rolls; the angles are in the member that uses it.
#include "addon/hotd2/character_passes.h"

#include <cmath>

namespace hotd::hotd2 {

bool rollLimb(CharacterModel& model, int root, double degrees)
{
    const size_t a = size_t(root), b = a + 1;   // upper part, lower part, end: three nodes in a row
    if (root < 0 || a + 2 >= model.world.size()) return false;
    const D3 pivot = model.world[a];
    D3 u{model.world[b][0] - pivot[0], model.world[b][1] - pivot[1], model.world[b][2] - pivot[2]};
    const double len = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
    if (len < 1e-9) return false;
    for (double& x : u) x /= len;
    const double t = degrees * 3.14159265358979323846 / 180.0, c = std::cos(t), s = std::sin(t);
    auto turn = [&](D3 v) {
        const double d = u[0] * v[0] + u[1] * v[1] + u[2] * v[2];
        const D3 x{u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
        D3 out;
        for (int i = 0; i < 3; ++i) out[size_t(i)] = v[size_t(i)] * c + x[size_t(i)] * s + u[size_t(i)] * d * (1 - c);
        return out;
    };
    auto groups = [&](Groups& g) {
        for (auto& list : g)
            for (Triangle& tri : list)
                for (size_t k = 0; k < 3; ++k) {
                    const int j = tri.joint[k];
                    if (j < root || j > root + 2 || !(tri.weight[k] > 0.99f)) continue;
                    // (from the position as the file holds it, 32-bit: the same corners the prototype turned)
                    D3 p;
                    for (size_t i = 0; i < 3; ++i) p[i] = double(float(tri.p[k][i])) - pivot[i];
                    p = turn(p);
                    for (size_t i = 0; i < 3; ++i) tri.p[k][i] = p[i] + pivot[i];
                    tri.n[k] = turn(tri.n[k]);
                }
    };
    groups(model.parts), groups(model.belt), groups(model.gun);
    for (ExtraMesh& x : model.extra) groups(x.groups);
    return true;
}

} // namespace hotd::hotd2
