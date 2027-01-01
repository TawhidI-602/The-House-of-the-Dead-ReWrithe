// HOTD2 add-on: HOTD2's bat on HOTD1's (addon/hotd2/bats_part.h) and the joints of its wings' skin (belts.h).
#include "check.h"

#include "addon/hotd2/bats_part.h"
#include "addon/hotd2/belts.h"

#include <algorithm>
#include <cmath>
#include <string>

using namespace hotd;

TEST(bats, every_model_the_game_draws_a_bat_with_is_replaced)
{
    std::vector<uint32_t> ids = hotd2::batModelIds();
    CHECK_EQ(ids.size(), size_t(22));
    for (uint32_t id = 0x54; id <= 0x69; ++id) CHECK_EQ(std::count(ids.begin(), ids.end(), id), 1);   // enemy_bats.cpp
}

TEST(bats, the_wing_beat_goes_once_round_evenly)
{
    CHECK_EQ(hotd2::batBeat(0), 0.0);
    CHECK_EQ(hotd2::batBeat(19), 1.0);   // (HOTD1's last wing frame is its first again)
    for (int i = 1; i < 20; ++i) CHECK(std::abs(hotd2::batBeat(i) - hotd2::batBeat(i - 1) - 1.0 / 19) < 1e-9);
}

// HOTD2's program (0x0C0A14F8) names three body types for the wings' joint table: 38, 75 and 83, here one less each
TEST(bats, wings_of_the_bat_zeal_and_the_emperors_zeal_share_their_joints)
{
    for (const int type : {37, 74, 82}) CHECK_EQ(hotd2::beltJointCase(type), 2);
}

// the Gallery's HOTD2 side: one creature, its poses all wing frames the member writes
TEST(bats, the_gallery_has_an_entry_of_wing_frames)
{
    const std::string s = hotd2::batGalleryEntry();
    CHECK(s.find("[item]") != std::string::npos);
    CHECK(s.find("name = Devilon") != std::string::npos);
    CHECK(s.find("group = creature") != std::string::npos);
    const std::vector<uint32_t> ids = hotd2::batModelIds();
    int poses = 0;
    for (size_t at = 0; (at = s.find("zabat_o", at)) != std::string::npos; at += 7, ++poses) {
        const uint32_t id = uint32_t(std::stoul(s.substr(at + 7), nullptr, 16));
        CHECK_EQ(std::count(ids.begin(), ids.end(), id), 1);
        CHECK(id < 0x68);   // (not a shot one)
    }
    CHECK_EQ(poses, 6);
}
