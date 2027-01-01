// gunflash (user 2026-12-23: HOTD2's gun flash in the pack): a [model]'s gun_flash = hotd2 (game/gunflash.h), and the balls of shots
// that hit something (port/shot_balls.h: HOTD2 draws only a miss's)
#include "check.h"

#include "assets/mods.h"
#include "game/gunflash.h"
#include "port/shot_balls.h"

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace hotd;

namespace {
bool given(const std::string& name, const std::string& models)
{
    const fs::path root = test::tempDir(name), dir = root / "gf";
    fs::create_directories(dir / "models");
    std::ofstream(dir / "models" / "q.obj") << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    std::ofstream(dir / "mod.ini", std::ios::binary) << "[mod]\nname = F\ntype = models\n" << models;
    texturePacks().setActive(findModPacks({root.string()}));
    const bool on = game::packGunFlash();
    texturePacks().setActive({});
    return on;
}
} // namespace

TEST(gunflash, only_a_pack_that_says_so)
{
    CHECK(!game::packGunFlash());
    CHECK(given("gunflash_on", "[model]\nid = 2d\nfile = models\\q.obj\ngun_flash = hotd2\n"));
    CHECK(!given("gunflash_plain", "[model]\nid = 2d\nfile = models\\q.obj\n"));
    CHECK(!given("gunflash_h1", "[model]\nid = 2d\nfile = models\\q.obj\ngun_flash = hotd1\n"));
    CHECK(!given("gunflash_other", "[model]\nid = 719\nfile = models\\q.obj\ngun_flash = hotd2\n"));   // (not the flash)
    CHECK(!game::packGunFlash());   // (no pack again)
}

TEST(gunflash, the_ball_of_a_hit)
{
    port::ShotBalls b;
    b.hit(0);   // (no shot yet)
    CHECK(!b.ofAHit(0, 0));
    b.shot(0, 0x5000, 7), b.shot(1, 0x6000, 8);
    b.hit(1);
    CHECK(!b.ofAHit(0x5000, 7) && b.ofAHit(0x6000, 8));   // (each seat its own)
    b.hit(1);                                                // (one shot hits once)
    b.shot(1, 0x6000, 9);
    CHECK(b.ofAHit(0x6000, 8) && !b.ofAHit(0x6000, 9));     // (the same slot, a later shot: a miss)
    for (uint32_t k = 0; k < 16; ++k) b.shot(2, 0x7000 + k, 20 + k), b.hit(2);
    CHECK(b.ofAHit(0x7000, 20) && b.ofAHit(0x700F, 35) && !b.ofAHit(0x6000, 8));   // (the last 16)
}
