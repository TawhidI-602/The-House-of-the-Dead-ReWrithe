// HOTD2 add-on: HOTD2's belts (belts.h)
#include "check.h"

#include "addon/hotd2/belts.h"

using namespace hotd::hotd2;

// the arcade's body types: player_gold (69), boss2 (75), znkagex (13) use the common table; only these five have their own
// (15, the wings 37, 74 and 82, and 80: HOTD2's program, 0x0C0A14F0 on)
TEST(hotd2, belt_joint_tables_go_by_the_arcades_body_types)
{
    for (int type = 0; type < 87; ++type) CHECK(beltJointCase(type) == (type == 15 ? 1 : type == 37 || type == 74 || type == 82 ? 2 : type == 80 ? 3 : 0));
}

TEST(hotd2, a_belt_corner_takes_the_tables_place_or_its_own_vertex)
{
    const std::array<double, 3> world[2] = {{0, 0, 0}, {0, 2, 0}};
    BeltPoint v;
    v.joint = 1, v.ownJoint = 0;
    v.own[1] = 2.5f, v.ownNormal[0] = 1;
    v.place[1] = 3, v.normal[2] = 1;
    double at[3], n[3];
    beltPlace(v, world, false, at, n);
    CHECK(at[1] == 5 && n[2] == 1);
    beltPlace(v, world, true, at, n);
    CHECK(at[1] == 2.5 && n[0] == 1);
    CHECK(beltRowsAstray("b6boss2") && !beltRowsAstray("boss2") && !beltRowsAstray("boss2_hod1"));
}
