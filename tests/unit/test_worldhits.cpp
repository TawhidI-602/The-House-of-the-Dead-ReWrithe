// worldhits (user 2026-12-23: HOTD2's shot hits on the world in the pack): a [model]'s world_hits = hotd2 (game/hotd2hits.h),
// HOTD2's near size and the sound codes only a pack has files for
#include "check.h"

#include "assets/mods.h"
#include "game/hotd2hits.h"

#include <cmath>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace hotd;

namespace {
bool given(const std::string& name, const std::string& models)
{
    const fs::path root = test::tempDir(name), dir = root / "wh";
    fs::create_directories(dir / "models");
    std::ofstream(dir / "models" / "q.obj") << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    std::ofstream(dir / "mod.ini", std::ios::binary) << "[mod]\nname = W\ntype = models\n" << models;
    texturePacks().setActive(findModPacks({root.string()}));
    const bool on = game::packWorldHits();
    texturePacks().setActive({});
    return on;
}
} // namespace

TEST(worldhits, only_a_pack_that_says_so)
{
    CHECK(!game::packWorldHits());
    CHECK(given("worldhits_on", "[model]\nid = 74\nfile = models\\q.obj\nworld_hits = hotd2\n"));
    CHECK(!given("worldhits_plain", "[model]\nid = 74\nfile = models\\q.obj\n"));
    CHECK(!given("worldhits_h1", "[model]\nid = 74\nfile = models\\q.obj\nworld_hits = hotd1\n"));
    CHECK(!game::packWorldHits());   // (no pack again)
}

TEST(worldhits, water_only_with_its_own_pictures)
{
    const fs::path root = test::tempDir("worldhits_water"), dir = root / "wh";
    fs::create_directories(dir / "models");
    std::ofstream(dir / "models" / "q.obj") << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    const auto with = [&](const char* id) {
        std::ofstream(dir / "mod.ini", std::ios::binary) << "[mod]\nname = W\ntype = models\n[model]\nid = " << id << "\nfile = models\\q.obj\nworld_hits = hotd2\n";
        texturePacks().setActive(findModPacks({root.string()}));
        return int(game::packWorldHits()) | int(game::packWaterHits()) << 1;
    };
    CHECK_EQ(with("74"), 1);    // (walls only: water stays the game's)
    CHECK_EQ(with("414"), 2);
    texturePacks().setActive({});
    CHECK(!game::packWaterHits());
}

TEST(worldhits, size_and_sounds)
{
    CHECK(game::hitNearSize(30.0f) == 1.0f && game::hitNearSize(15.0f) == 1.0f);
    CHECK(std::fabs(game::hitNearSize(12.0f) - 0.8004f) < 1e-4f);   // (12 x 0.0667)
    CHECK(game::hitNearSize(1.0f) == 0.25f);
    CHECK(game::isHitCue(game::kHitCueOther) && game::isHitCue(game::kHitCueMetal) && game::isHitCue(game::kHitCueWater));
    CHECK(!game::isHitCue(0xA0120A) && !game::isHitCue(0xA0125F) && !game::isHitCue(0xA0F000));
}

// what bounces off a creature is HOTD2's effect 3 / 53, not its hit on a metal wall (user 2026-12-31)
TEST(worldhits, bounce_sparks)
{
    CHECK_EQ(game::bounceSpark(0x8B, 1), 0x75u);   // (the Magician and the Chariot: a frame a draw)
    CHECK_EQ(game::bounceSpark(0x99, 1), 0x83u);   // (HOTD2's fifteenth, the last)
    CHECK_EQ(game::bounceSpark(0x9F, 1), 0x84u);   // (nothing any more)
    CHECK_EQ(game::bounceSpark(0x8D, 2), 0x75u);   // (armored zombies: two a draw, ten draws)
    CHECK_EQ(game::bounceSpark(0x9F, 2), 0x82u);
    for (uint32_t m = 0x8A; m <= 0x9F; ++m)
        for (int step = 1; step <= 2; ++step) CHECK(game::bounceSpark(m, step) >= 0x75 && game::bounceSpark(m, step) <= 0x84);
    CHECK_EQ(game::bounceSpark(0x74, 1), 0x74u);   // (a wall's and the water's stay)
    CHECK_EQ(game::bounceSpark(0x88, 1), 0x88u);
    CHECK_EQ(game::bounceSpark(0xA0, 1), 0xA0u);
    CHECK_EQ(game::bounceSpark(0x414, 1), 0x414u);
}
