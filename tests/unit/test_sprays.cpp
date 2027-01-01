// sprays (user 2026-12-23: HOTD2's blood spray in the pack): how big HOTD2 draws each effect (port/blood_sizes.h) and what a pack with
// blood_effect = hotd2 takes over (game/hotd2blood.h)
#include "check.h"

#include "assets/mods.h"
#include "game/hotd2blood.h"
#include "port/blood_sizes.h"

#include <cmath>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace hotd;

TEST(sprays, size_by_the_hit)
{
    using B = port::BloodSizes;
    CHECK_EQ(B::ofHit(false, false), 0.5f);
    CHECK_EQ(B::ofHit(true, false), 0.75f);
    CHECK_EQ(B::ofHit(true, true), 1.0f);
    CHECK_EQ(B::ofHit(false, true), 1.0f);
}

TEST(sprays, each_effect_keeps_its_size)
{
    port::BloodSizes b;
    CHECK_EQ(b.of(0x5000, 1, 9.0f), 9.0f);   // (nothing noted)
    b.note(0x5000, 1, 0.5f), b.note(0x5000, 2, 0.75f), b.note(0x6000, 1, 3.0f);
    CHECK_EQ(b.of(0x5000, 1, 9.0f), 0.5f);   // (the slot used again: by its serial)
    CHECK_EQ(b.of(0x5000, 2, 9.0f), 0.75f);
    CHECK_EQ(b.of(0x6000, 1, 9.0f), 3.0f);
    for (uint32_t k = 0; k < 256; ++k) b.note(0x9000 + k, k, float(k));
    CHECK_EQ(b.of(0x5000, 1, 9.0f), 9.0f);   // (the last 256)
    CHECK_EQ(b.of(0x9000, 0, 9.0f), 0.0f);
    b.next = 2.0f;
    CHECK_EQ(b.take(0.5f), 2.0f);
    CHECK_EQ(b.take(0.5f), 0.5f);            // (taken once)
}

TEST(sprays, only_a_pack_that_says_so)
{
    auto drawn = [&](const std::string& name, const std::string& models, uint32_t id) {
        const fs::path root = test::tempDir(name), dir = root / "sp";
        fs::create_directories(dir / "models");
        std::ofstream(dir / "models" / "q.obj") << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
        std::ofstream(dir / "mod.ini", std::ios::binary) << "[mod]\nname = S\ntype = models\n" << models;
        texturePacks().setActive(findModPacks({root.string()}));
        const bool is = game::packBlood(id);
        texturePacks().setActive({});
        return is;
    };
    CHECK(drawn("sprays_on", "[model]\nid = 7\nfile = models\\q.obj\nblood_effect = hotd2\n", 0x12));
    CHECK(!drawn("sprays_on2", "[model]\nid = 7\nfile = models\\q.obj\nblood_effect = hotd2\n", 0x2D));   // (not a spray)
    CHECK(!drawn("sprays_plain", "[model]\nid = 7\nfile = models\\q.obj\n", 0x12));
    CHECK(!drawn("sprays_chunk", "[model]\nid = 46b\nfile = models\\q.obj\nblood_effect = hotd2\n", 0x12));   // (each its own)
    CHECK(drawn("sprays_chunk2", "[model]\nid = 46b\nfile = models\\q.obj\nblood_effect = hotd2\n", 0x4A3));
}
