// A body's own blood (game/body_blood.h): the key, and when the default applies (the player's pick wins)
#include "check.h"

#include "assets/mods.h"
#include "game/body_blood.h"
#include "game/charmaker.h"
#include "game/pack_blood.h"
#include "game/packparts.h"

using namespace hotd;
namespace bb = game::bodyblood;
namespace pb = game::packblood;

TEST(body_blood, key_and_picks)
{
    ModPack p;
    p.id = "pack";
    ModPack::CharDef c;
    CHECK(parseCharLine(p, c, "blood", "red") && c.blood == 0xFF0000);
    CHECK(parseCharLine(p, c, "blood", "#1020F0") && c.blood == 0x1020F0);
    CHECK(!parseCharLine(p, c, "blood", "plenty"));
    c.blood = 0xFF0000, c.name = "Recap Samson", c.rig = "rig/samson.glb";
    ModPack::CharDef plain;
    plain.name = "Zombie";
    p.chars = {c, plain};
    bb::setMods({p}, [](const std::string&) { return std::vector<int>(); });
    bb::setOptionPicked(false);
    const pb::Pick keep = pb::creature();
    pb::creature() = {};
    pb::creature().on = true, pb::creature().choice = pb::kDefault;
    CHECK_EQ(bb::ofCard("Recap Samson"), 0xFF0000);
    CHECK_EQ(bb::ofCard("Zombie"), -1);

    game::charmaker::Preset q;
    q.body = 11;   // (a creature: wounds of his own)
    q.pack[game::charmaker::kSlotTop] = game::packparts::idOf("pack/samson");
    CHECK_EQ(bb::ofPreset(q), 0xFF0000);
    CHECK_EQ(game::charmaker::woundColor(q, 0x00FF00, false, 0.0), 0xFF0000);
    CHECK_EQ(game::charmaker::woundColor(q, 0x00FF00, true, 0.0), 0x00FF00);   // (Rainbow Blood wins)
    q.setBlood(0x0000FF);
    CHECK_EQ(game::charmaker::woundColor(q, 0x00FF00, false, 0.0), 0x0000FF);   // (his own pick wins)

    pb::creature().choice = pb::kOptional;
    CHECK_EQ(bb::ofCard("Recap Samson"), -1);
    pb::creature().choice = pb::kCustom;
    CHECK_EQ(bb::ofCard("Recap Samson"), -1);
    pb::creature() = {};   // (no pack: the game's Blood Color)
    CHECK_EQ(bb::ofCard("Recap Samson"), 0xFF0000);
    bb::setOptionPicked(true);
    CHECK_EQ(bb::ofCard("Recap Samson"), -1);
    bb::setOptionPicked(false);
    pb::creature() = keep;
    bb::setMods({}, [](const std::string&) { return std::vector<int>(); });
}

// user 2026-12-25: "why does the hotd1 creatures has such bright green": a pack's Creature Blood is not for HOTD1's creatures
TEST(body_blood, hotd1_creatures_keep_hotd1s_color)
{
    const pb::Pick keep = pb::creature();
    pb::creature() = {};
    pb::creature().on = true, pb::creature().choice = pb::kDefault, pb::creature().rgb = 0x00FF00;
    game::charmaker::Preset q;
    q.body = 11;
    bb::setHotd1Color(-1);   // (Options > Blood Color: Red)
    CHECK_EQ(game::charmaker::woundColor(q, 0x00FF00, false, 0.0), -1);   // (as painted: HOTD1's dark red)
    bb::setHotd1Color(game::charmaker::bloodPreset(1));   // (Green: HOTD1's own, not the pack's neon)
    CHECK_EQ(game::charmaker::woundColor(q, 0x00FF00, false, 0.0), 0x1E8A12);
    q.setBlood(0x0000FF);
    CHECK_EQ(game::charmaker::woundColor(q, 0x00FF00, false, 0.0), 0x0000FF);
    q.setBlood(-1);
    pb::creature() = {};
    CHECK_EQ(game::charmaker::woundColor(q, 0x1E8A12, false, 0.0), 0x1E8A12);   // (no pack: as before)
    bb::setHotd1Color(-1);
    pb::creature() = keep;
}
