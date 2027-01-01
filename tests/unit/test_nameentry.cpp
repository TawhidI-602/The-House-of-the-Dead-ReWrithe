// around (B9): a pack's name entry laid out as HOTD2's (game/hotd2nameentry.h; [model] name_entry = hotd2)
#include "check.h"

#include "assets/mods.h"
#include "game/hotd2nameentry.h"

#include <cmath>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace hotd;

namespace {
bool given(const std::string& name, const std::string& keys)
{
    const fs::path root = test::tempDir(name), dir = root / "ne";
    fs::create_directories(dir / "models");
    std::ofstream(dir / "models" / "q.obj") << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    std::ofstream(dir / "mod.ini", std::ios::binary) << "[mod]\nname = N\ntype = models\n[model]\nid = adb\nfile = models\\q.obj\n" << keys;
    texturePacks().setActive(findModPacks({root.string()}));
    const bool on = game::packNameEntry();
    texturePacks().setActive({});
    return on;
}
bool near(const game::NamePlace& p, float x, float y) { return std::fabs(p.x - x) < 0.6f && std::fabs(p.y - y) < 0.6f; }
} // namespace

TEST(nameentry, only_a_pack_that_says_so)
{
    CHECK(!game::packNameEntry());
    CHECK(given("nameentry_on", "name_entry = hotd2\n"));
    CHECK(!given("nameentry_plain", ""));
    CHECK(!given("nameentry_h1", "name_entry = hotd1\n"));
    CHECK(!game::packNameEntry());
}

TEST(nameentry, hotd2_places)
{
    // HOTD2's x -1.9 / -0.4 / 0.4 / 1.9 and y 1.05 / -0.3 five units away, on 496 x 384 (99.23 and 102.43 pixels a unit)
    CHECK(near(game::namePageKey(0), -188.5f, 107.6f));    // A
    CHECK(near(game::namePageKey(3), -39.7f, 107.6f));     // D
    CHECK(near(game::namePageKey(4), 39.7f, 107.6f));      // E, the right page
    CHECK(near(game::namePageKey(30), 138.9f, -30.7f));    // back
    CHECK(near(game::namePageKey(32), 188.5f, -30.7f));    // END
    CHECK(near(game::namePageKey(31), -39.7f, -76.8f));    // forward, under -
    // clear of both players' photos, places and letters (half widths: arrow 19, photo 26, place 25, letter 9)
    for (int p = 0; p < 2; ++p) {
        CHECK(std::fabs(game::namePageKey(31).x - game::namePagePhoto(p).x) > 45.0f);
        CHECK(std::fabs(game::namePageKey(31).x - game::namePageRank(p).x) > 44.0f);
    }
    // no two keys within one key's hit box (20 x 15 either way)
    int close = 0;
    for (int a = 0; a < 33; ++a)
        for (int b = a + 1; b < 33; ++b) {
            const game::NamePlace p = game::namePageKey(a), q = game::namePageKey(b);
            close += std::fabs(p.x - q.x) < 40.0f && std::fabs(p.y - q.y) < 30.0f;
        }
    CHECK(close == 0);
    CHECK(near(game::namePageSlot(0, 0), -129.0f, -122.9f) && near(game::namePageSlot(0, 2), -69.5f, -122.9f));
    CHECK(near(game::namePageSlot(1, 0), 129.0f, -122.9f));
    CHECK(near(game::namePageLine(0, 1), -99.2f, -120.8f));
    CHECK(near(game::namePageTimer(), 188.5f, 144.4f));   // over H (HOTD2: 0, -1.2, on the dark fold)
    CHECK(near(game::namePagePhoto(0), -175.7f, -106.7f) && near(game::namePagePhoto(1), 82.5f, -106.4f));
    CHECK(near(game::namePageRank(0), -97.2f, -84.5f) && near(game::namePageRank(1), 163.7f, -84.5f));
}
