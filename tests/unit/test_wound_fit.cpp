// HOTD2 add-on: one body's wounds on another (addon/hotd2/wound_fit.h): square made-up bodies, the target twice as wide and long
#include "check.h"

#include "addon/hotd2/wound_fit.h"

#include <algorithm>
#include <cmath>
#include <string>

using namespace hotd::hotd2;

namespace {
// the four sides of a post from y0 to y1, `half` thick, on `node`
void post(Groups& g, int material, int node, double y0, double y1, double half)
{
    if (g.size() <= size_t(material)) g.resize(size_t(material) + 1);
    const double c[5][2] = {{-half, -half}, {half, -half}, {half, half}, {-half, half}, {-half, -half}};
    for (int s = 0; s < 4; ++s) {
        const D3 q[4] = {{c[s][0], y0, c[s][1]}, {c[s + 1][0], y0, c[s + 1][1]}, {c[s + 1][0], y1, c[s + 1][1]}, {c[s][0], y1, c[s][1]}};
        for (const auto& k : {std::array<int, 3>{0, 1, 2}, std::array<int, 3>{0, 2, 3}}) {
            Triangle t{};
            for (size_t i = 0; i < 3; ++i) t.p[i] = q[size_t(k[i])], t.n[i] = {c[s][0], 0, c[s][1]}, t.joint[i] = node;
            g[size_t(material)].push_back(t);
        }
    }
}
CharacterModel body(const char* name, double size)
{
    CharacterModel m;
    m.body = name;
    m.world.assign(16, D3{0, 0, 0});
    m.world[1] = {0, 4 * size, 0};
    CharMaterial skin;
    skin.name = std::string(name) + "_t1";
    m.materials = {skin};
    post(m.parts, 0, 1, 4 * size, 8 * size, size);
    return m;
}
struct Seen {
    double lo = 1e9, hi = -1e9, wide = 0;
    int count = 0;
};
Seen seen(const CharacterModel& m, const ExtraMesh& x, const std::string& material)
{
    Seen s;
    for (size_t g = 0; g < x.groups.size(); ++g)
        for (const Triangle& t : x.groups[g]) {
            if (m.materials[g].name != material) continue;
            ++s.count;
            for (const D3& p : t.p) s.lo = std::min(s.lo, p[1]), s.hi = std::max(s.hi, p[1]), s.wide = std::max({s.wide, std::fabs(p[0]), std::fabs(p[2])});
        }
    return s;
}
}

TEST(woundfit, skin_where_the_donor_kept_his_and_his_flesh_on_it)
{
    CharacterModel donor = body("harold", 1), giant = body("boss4", 2);
    CharMaterial kept, gore;
    kept.name = "dmg_harold_t1", gore.name = "dmg_harold_t13";
    donor.materials.push_back(kept), donor.materials.push_back(gore);
    ExtraMesh hurt;
    hurt.node = "damage2_chest";
    post(hurt.groups, 1, 1, 4, 7, 1);      // his lower three quarters whole
    post(hurt.groups, 2, 1, 7, 8, 0.8);    // torn flesh above, a little under the skin
    donor.extra.push_back(hurt);
    std::string err;
    CHECK(fitWounds(donor, giant, {{1, 2, 1}}, err));
    CHECK_EQ(giant.extra.size(), size_t(1));
    CHECK(giant.extra[0].node == "damage_chest");
    const Seen skin = seen(giant, giant.extra[0], "boss4_t1"), flesh = seen(giant, giant.extra[0], "dmg_harold_t13");
    CHECK(skin.count > 0 && flesh.count > 0 && seen(giant, giant.extra[0], "dmg_harold_t1").count == 0);
    CHECK(std::fabs(skin.lo - 8) < 0.01 && std::fabs(skin.hi - 14) < 0.5 && std::fabs(skin.wide - 2) < 0.01);
    CHECK(flesh.lo > 13.5 && flesh.hi < 16.5 && std::fabs(flesh.wide - 1.6) < 0.1);   // (as deep in the giant as in him)
    CHECK(!fitWounds(donor, giant, {{1, 3, 1}}, err));   // no such stage
}

TEST(woundfit, a_torn_part_is_closed)
{
    CharacterModel donor = body("harold", 1), giant = body("boss4", 2);
    CharMaterial flesh, spikes;
    flesh.name = "dmg_harold_t16", spikes.name = "dmg_harold_t17";
    donor.materials.push_back(flesh), donor.materials.push_back(spikes);
    std::string err;
    CHECK(tearOff(donor, giant, {1, 3, 0.5, "_t16", "_t17"}, err));
    CHECK(giant.extra.size() == 1 && giant.extra[0].node == "damage3_chest");
    const Seen skin = seen(giant, giant.extra[0], "boss4_t1"), top = seen(giant, giant.extra[0], "dmg_harold_t16"), ring = seen(giant, giant.extra[0], "dmg_harold_t17");
    CHECK(std::fabs(skin.hi - 12) < 0.4);
    CHECK(top.count == 48 && top.lo > 11.5 && top.hi < 13);    // over all of it, seen from both sides
    CHECK(ring.lo < 11.5 && ring.hi > 12.5);
    CHECK(!tearOff(donor, giant, {1, 3, 0.5, "_t99", "_t17"}, err));
}
