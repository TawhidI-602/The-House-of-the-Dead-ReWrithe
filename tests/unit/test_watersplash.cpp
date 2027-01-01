// around (B8): a pack's water splash (models f2b10200..): the frames' own ids, HOTD2's sizes
#include "check.h"

#include "assets/assets.h"
#include "assets/mods.h"
#include "game/hotd2splash.h"

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace hotd;

namespace {
bool given(const std::string& name, const std::string& id)
{
    const fs::path root = test::tempDir(name), dir = root / "ws";
    fs::create_directories(dir / "models");
    std::ofstream(dir / "models" / "q.obj") << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    std::ofstream(dir / "mod.ini", std::ios::binary) << "[mod]\nname = W\ntype = models\n[model]\nid = " << id << "\nfile = models\\q.obj\n";
    texturePacks().setActive(findModPacks({root.string()}));
    const bool on = game::packWaterSplash();
    texturePacks().setActive({});
    return on;
}
} // namespace

TEST(watersplash, only_a_pack_with_the_frames)
{
    CHECK(!game::packWaterSplash());
    CHECK(given("watersplash_first", "f2b10200"));
    CHECK(given("watersplash_last", "f2b1021c"));
    CHECK(!given("watersplash_past", "f2b1021d"));
    CHECK(!given("watersplash_h1", "416"));
    CHECK(!game::packWaterSplash());   // (no pack again)
}

TEST(watersplash, own_ids_are_copies)
{
    StageData stage;
    Model m;
    m.key = 0x420, m.name = "mizuzuzu", m.boundsMax[0] = 7.0f;
    stage.models.emplace(m.key, m);
    game::hotd2splashAddModels(stage);
    CHECK(stage.models.size() == 2);   // (only the frames the stage has)
    const Model& own = stage.models.at(game::kSplashModel + (0x420 - game::kSplashFirst));
    CHECK(own.key == game::kSplashModel + 10 && own.name == "mizuzuzu" && own.boundsMax[0] == 7.0f);
    game::hotd2splashAddModels(stage);
    CHECK(stage.models.size() == 2);
    CHECK(game::kSplashFrames == 29 && game::splashSize(true) == 0.6f && game::splashSize(false) == 1.0f);
}
