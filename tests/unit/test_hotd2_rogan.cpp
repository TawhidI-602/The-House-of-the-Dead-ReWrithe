// Rogan's coat (addon/hotd2/rogan_coat.cpp): only the jacket's one corner that showed through the coat moves, and inward
#include "check.h"

#include "addon/hotd2/character_passes.h"

using namespace hotd::hotd2;

TEST(hotd2, rogans_jacket_corner_goes_under_the_coat)
{
    CharacterModel m;
    for (const char* name : {"logan_t15", "logan_t9"}) {   // the jacket, the coat
        CharMaterial mat;
        mat.name = name;
        m.materials.push_back(mat);
        Triangle t{};
        t.p = {D3{-1.7233, 12.6925, 0.9346}, D3{-1.69, 12.0, 0.9}, D3{-1.0, 12.7, 1.0}};
        m.parts.push_back({t});
    }
    CHECK(tuckRogansJacket(m));
    CHECK(m.parts[0][0].p[0][2] < 0.9346 - 0.05);   // (in by more than the 0.03 it stood out)
    CHECK(m.parts[0][0].p[1][2] == 0.9);
    CHECK(m.parts[1][0].p[0][2] == 0.9346);         // the coat stays

    m.parts[0][0].p[0] = D3{0, 0, 0};
    CHECK(!tuckRogansJacket(m));                     // another model: said, not guessed
}
