// HOTD2 add-on: the background zombies' part turns (petit_turn.h)
#include "check.h"

#include "addon/hotd2/petit_turn.h"

#include <cmath>

using namespace hotd::hotd2;

TEST(hotd2, petit_parts_turn_by_their_shape_and_mirror)
{
    for (int r = 0; r < kRoles; ++r) {
        const Role role = Role(r);
        M3 m;
        const bool end = role == kHandL || role == kHandR || role == kFootL || role == kFootR;
        CHECK(petitTurn(role, m) == !end);
        if (end) continue;
        // a quarter turn with HOTD2's mirror: each row and column one +-1, determinant -1
        CHECK(std::fabs(det(m) + 1) < 1e-12);
        for (int i = 0; i < 3; ++i) {
            double row = 0, col = 0;
            for (int j = 0; j < 3; ++j) row += std::fabs(m.m[i][j]), col += std::fabs(m.m[j][i]);
            CHECK(row == 1 && col == 1);
        }
    }
    // the prototype's decisions: the chest's length (+y) runs along HOTD1's +x, a limb's (+x) along +z
    M3 chest, hips, limb;
    CHECK(petitTurn(kChest, chest) && petitTurn(kHips, hips) && petitTurn(kShinL, limb));
    CHECK((chest * V3{0, 1, 0})[0] == 1);
    CHECK((hips * V3{0, 1, 0})[0] == -1);
    CHECK((limb * V3{1, 0, 0})[2] == 1);
}
