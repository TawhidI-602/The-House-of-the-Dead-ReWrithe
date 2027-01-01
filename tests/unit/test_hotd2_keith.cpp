// HOTD2 add-on: Keith in the monkeys' place (addon/hotd2/keith_part.h): each of the monkey's models goes to its own node.
#include "check.h"

#include "addon/hotd2/keith_part.h"

using namespace hotd;

TEST(h2creatures, the_monkeys_models_by_name)
{
    CHECK_EQ(hotd2::monkeyNode("mon_amune"), 1);
    CHECK_EQ(hotd2::monkeyNode("monff_amune_dam00f"), 1);
    CHECK_EQ(hotd2::monkeyNode("monbb_aasr"), 15);
    CHECK_EQ(hotd2::monkeyNode("monkoshi"), 9);
    CHECK_EQ(hotd2::monkeyNode("monffkoshi"), 9);
    CHECK_EQ(hotd2::monkeyNode("mon_akar_DD"), 0);
    CHECK_EQ(hotd2::monkeyNode("mon_pooo"), 0);
    CHECK_EQ(hotd2::monkeyNode("mol_mobodya_CT000a"), 0);
    CHECK_EQ(hotd2::monkeyNode("mon_aud_dam00a"), 4);
}

TEST(h2creatures, the_monkeys_wounds_by_name)
{
    CHECK_EQ(hotd2::monkeyWound("mon_amune"), 0);
    CHECK_EQ(hotd2::monkeyWound("mon_amune_dam00a"), 1);
    CHECK_EQ(hotd2::monkeyWound("mon_amune_dam00f"), 1);
    CHECK_EQ(hotd2::monkeyWound("monff_aata_dam01a"), 2);
}
