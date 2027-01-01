// the Burner's blowtorch without his fist (game/held_weapon.h)
#include "check.h"

#include "assets/assets.h"
#include "game/held_weapon.h"

using namespace hotd;

namespace {
void triangles(Mesh& m, int count, uint16_t rectX)
{
    for (int i = 0; i < count * 3; ++i) {
        Vertex v{};
        v.pos[0] = float(rectX);
        v.rect[0] = rectX, v.rect[2] = v.rect[3] = 32;
        v.flags = kTextured;
        m.vertices.push_back(v);
    }
}
StageData stageWith(int fist, int torch)
{
    StageData s;
    Model hand, both;
    hand.key = 0x1765, both.key = 0x1770;
    hand.meshes.emplace_back(), both.meshes.emplace_back();
    triangles(hand.meshes[0], 4, 64);
    triangles(both.meshes[0], fist, 64);
    triangles(both.meshes[0], torch, 128);
    both.meshes[0].sortKeys.push_back({0, {}, 1});
    both.meshes[0].sortKeys.push_back({uint32_t(fist), {}, 2});
    s.models.emplace(hand.key, hand), s.models.emplace(both.key, both);
    return s;
}
} // namespace

TEST(held_weapon, the_fist_goes_the_torch_stays)
{
    StageData s = stageWith(3, 7);
    game::heldWeaponAddModels(s);
    const auto it = s.models.find(game::kHeldWeapon + 0x1770);
    CHECK(it != s.models.end());
    if (it == s.models.end()) return;
    const Mesh& m = it->second.meshes[0];
    CHECK_EQ(m.vertices.size(), size_t(21));
    for (const Vertex& v : m.vertices) CHECK_EQ(int(v.rect[0]), 128);
    CHECK_EQ(m.sortKeys.size(), size_t(1));   // (the torch's first triangle, now number 0)
    if (!m.sortKeys.empty()) CHECK_EQ(m.sortKeys[0].tri, 0u);
    CHECK_EQ(s.models.at(0x1770).meshes[0].vertices.size(), size_t(30));   // the game's own as it was
}

TEST(held_weapon, whole_when_the_pictures_are_shared)
{
    StageData s = stageWith(8, 2);
    game::heldWeaponAddModels(s);
    CHECK_EQ(s.models.at(game::kHeldWeapon + 0x1770).meshes[0].vertices.size(), size_t(30));
}

TEST(held_weapon, only_the_burners_hand)
{
    CHECK_EQ(game::heldWeaponOf(0x1770), game::kHeldWeapon + 0x1770);
    CHECK_EQ(game::heldWeaponOf(0x17A0), game::kHeldWeapon + 0x17A0);
    CHECK_EQ(game::heldWeaponOf(0x17A1), 0x17A1u);   // (his upper arm)
    CHECK_EQ(game::heldWeaponOf(0x1765), 0x1765u);
}
