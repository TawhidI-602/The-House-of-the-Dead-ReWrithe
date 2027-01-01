// A HOTD2 body's standing idle (game/h2idle.h)
#include "check.h"

#include "assets/model_import.h"
#include "game/h2idle.h"

using namespace hotd;

TEST(h2idle, the_bodys_clip_first)
{
    ImportSkin s;
    for (const char* n : {"zom_11_m928", "still_zom_19_m962", "hzom_19_m1", "boss6_14_m163"}) s.clips.push_back({n, 1.0f, {}});
    CHECK(game::h2IdleFirst(s, "rig/znsam2.glb"));
    CHECK_EQ(s.clips.front().name, std::string("still_zom_19_m962"));
    CHECK(game::h2IdleFirst(s, "C:/pack/rig/boss6.glb"));
    CHECK_EQ(s.clips.front().name, std::string("boss6_14_m163"));
    CHECK(!game::h2IdleFirst(s, "rig/hito_man.glb"));   // (not in the table: the card's own)
    CHECK(!game::h2IdleFirst(s, "rig/boss5.glb"));      // (the file lacks the clip)
    CHECK_EQ(s.clips.front().name, std::string("boss6_14_m163"));
    CHECK_EQ(std::string(game::h2IdleClip("boss5.glb")), std::string("boss5_14"));
    CHECK_EQ(std::string(game::h1IdleMotion(30)), std::string("MO_z_kamae"));   // (HOTD1's Samson: not his saw over the head)
    CHECK_EQ(std::string(game::h1IdleMotion(84)), std::string("MO_z_kamae"));
    CHECK(game::h1IdleMotion(11) == nullptr);
}

TEST(h2idle, a_creature_waits_standing_not_walking)
{
    // user 12-27: the creatures' walking / running cycles read as walking backwards: their waiting stances first
    ImportSkin s;
    for (const char* n : {"zom_19_m1219", "still_zom_52_m1268", "szom_05_m335", "szom_01_m330", "kage_14_m496"}) s.clips.push_back({n, 1.0f, {}});
    CHECK(game::h2IdleFirst(s, "rig/znsam2.glb"));
    CHECK_EQ(s.clips.front().name, std::string("still_zom_52_m1268"));
    CHECK(game::h2IdleFirst(s, "rig/zstin.glb"));
    CHECK_EQ(s.clips.front().name, std::string("szom_01_m330"));
    CHECK(game::h2IdleFirst(s, "rig/znkage.glb"));
    CHECK_EQ(s.clips.front().name, std::string("still_zom_52_m1268"));
}

TEST(h2idle, a_creature_waits_as_in_hotd2)
{
    // user 12-28: the motion HOTD2 has them wait for their turn to attack in (Hod2.exe's lists; game/h2idle.cpp)
    const char* const want[][2] = {{"znsam2", "zom_55_m1273"}, {"znchain", "cha_05_m1"}, {"zndina", "cha_13_m1"}, {"znonoo", "ono_12_m1"},
                                   {"znjoe", "ksei_04_m1"}, {"znkagex", "skag_08_m1"}, {"harold", "debu_17_m1"}, {"znele", "ebi_11_m264"},
                                   {"znebi2", "ebi_11_m264"}, {"znnick", "nick_07_m846"}, {"zslman", "lying_szom_13_m343"}};
    for (const auto& w : want) {
        ImportSkin s;
        for (const char* n : {"zom_00_m1149", "still_zom_52_m1268", "szom_01_m330", "ebi_10_m263", "zom_55_m1273", "cha_05_m1", "cha_13_m1",
                              "ono_12_m1", "ksei_04_m1", "skag_08_m1", "debu_17_m1", "ebi_11_m264", "nick_07_m846", "lying_szom_13_m343"})
            s.clips.push_back({n, 1.0f, {}});
        CHECK(game::h2IdleFirst(s, std::string("rig/") + w[0] + ".glb"));
        CHECK_EQ(s.clips.front().name, std::string(w[1]));
    }
}

TEST(h2idle, the_creator_shows_a_creature_upright)
{
    for (const char* body : {"znjoe", "harold", "znchain"}) {
        ImportSkin s;
        for (const char* n : {"ksei_04_m568", "debu_17_m314", "cha_05_m276", "szom_13_m343", "zom_55_m1273"}) s.clips.push_back({n, 1.0f, {}});
        CHECK(game::h2StandFirst(s, std::string("rig/") + body + ".glb"));
        CHECK_EQ(s.clips.front().name, std::string("zom_55_m1273"));
    }
    ImportSkin l;
    for (const char* n : {"szom_13_m343", "zom_55_m1273", "szom_01_m330"}) l.clips.push_back({n, 1.0f, {}});
    CHECK(game::h2StandFirst(l, "rig/zslman.glb"));   // (a little one: as it stood there before)
    CHECK_EQ(l.clips.front().name, std::string("szom_01_m330"));
    ImportSkin b;
    for (const char* n : {"zom_55_m1", "boss6_14_m163"}) b.clips.push_back({n, 1.0f, {}});
    CHECK(game::h2StandFirst(b, "rig/boss6.glb"));   // (a boss: its own stance)
    CHECK_EQ(b.clips.front().name, std::string("boss6_14_m163"));
}

TEST(h2idle, the_zombie_goldman_stands_as_in_the_ending)
{
    // user 12-28: "goldman zombie is not a enemy/creature. he only shows via cutscene"; "has a idle pose in the cutscene, just use that"
    for (const bool creator : {false, true}) {
        ImportSkin s;
        for (const char* n : {"zom_55_m1273", "gold_05_m338", "still_zom_51_m1267", "zom_72_m1"}) s.clips.push_back({n, 1.0f, {}});
        CHECK(creator ? game::h2StandFirst(s, "rig/zngold.glb") : game::h2IdleFirst(s, "rig/zngold.glb"));
        game::h2WalksNext(s, "rig/zngold.glb");   // (no walk up to the player: no enemy)
        CHECK_EQ(s.clips[0].name, std::string("still_zom_51_m1267"));
        CHECK_EQ(s.clips[1].name, std::string("zom_55_m1273"));
    }
}

TEST(h2idle, then_the_walks_up_to_the_player)
{
    const char* const want[][3] = {{"znsam2", "zom_72_m1", "zom_25_m1"}, {"znchain", "cha_02_m1", "zom_00_m1"}, {"harold", "debu_19_m1", "debu_11_m1"},
                                   {"znnick", "nick_01_m1", "nick_03_m1"}, {"zstin", "szom_31_m1", "zom_00_m1"}, {"znjoe", "ksei_07_m1", "zom_25_m1"}};
    for (const auto& w : want) {
        ImportSkin s;
        for (const char* n : {"zom_55_m1", "nick_07_m1", "zom_00_m1", "szom_13_m1", "zom_25_m1", "nick_03_m1", "nick_01_m1", "debu_11_m1", "debu_19_m1", "cha_02_m1",
                              "szom_31_m1", "ksei_07_m1", "zom_72_m1"}) s.clips.push_back({n, 1.0f, {}});
        CHECK(game::h2IdleFirst(s, std::string("rig/") + w[0] + ".glb"));
        const std::string first = s.clips[0].name;
        game::h2WalksNext(s, std::string("rig/") + w[0] + ".glb");
        CHECK_EQ(s.clips[0].name, first);
        CHECK_EQ(s.clips[1].name, std::string(w[1]));
        if (std::string(w[2]) != "zom_00_m1") CHECK_EQ(s.clips[2].name, std::string(w[2]));
        CHECK_EQ(s.clips.size(), size_t(13));
    }
}

TEST(h2idle, the_gallery_opens_on_the_walk)
{
    // user 12-28: "i think the walking paused should be the default"
    const auto order = [](const char* rig) {
        ImportSkin s;
        for (const char* n : {"boss6_14_m1", "zom_55_m1", "szom_31_m1", "zom_00_m1", "szom_13_m1", "zom_25_m1", "zom_51_m1", "zom_72_m1"}) s.clips.push_back({n, 1.0f, {}});
        game::h2WalkFirst(s, rig);
        CHECK_EQ(s.clips.size(), size_t(8));
        return s.clips[0].name + " " + s.clips[1].name + " " + s.clips[2].name;
    };
    CHECK_EQ(order("rig/znsam2.glb"), std::string("zom_72_m1 zom_25_m1 zom_55_m1"));   // walk, run, wait
    CHECK_EQ(order("rig/zslman.glb").substr(0, 21), std::string("szom_31_m1 szom_13_m1"));
    CHECK_EQ(order("rig/zngold.glb").substr(0, 9), std::string("zom_51_m1"));   // no enemy: his idle
    CHECK_EQ(order("rig/boss6.glb").substr(0, 11), std::string("boss6_14_m1"));
}
