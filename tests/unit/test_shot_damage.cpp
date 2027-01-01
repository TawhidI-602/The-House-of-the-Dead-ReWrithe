// Shot Damage (port/shot_damage.h, GitHub #65): the sum itself and the setting in launcher.ini. That the game uses it
// is checked by the module tests (module.shot_damage_*) and nettest (the host's value).
#include "check.h"

#include "game/launcher.h"
#include "port/shot_damage.h"

#include <fstream>

using namespace hotd;

TEST(shotdamage, sum)
{
    for (int d = -5; d <= 2000; ++d)
        CHECK_EQ(port::shot_damage(d, 100), d);   // (the default: nothing changes)
    CHECK_EQ(port::shot_damage(40, 25), 10);
    CHECK_EQ(port::shot_damage(40, 400), 160);
    CHECK_EQ(port::shot_damage(1, 25), 1);    // (a hit that did damage keeps at least 1)
    CHECK_EQ(port::shot_damage(10, 25), 3);   // (rounded)
    CHECK_EQ(port::shot_damage(0, 400), 0);
    CHECK_EQ(port::shot_damage(20000, 400), 30000);
}

TEST(shotdamage, setting)
{
    game::LaunchConfig::readOnly = false;
    const std::string f = test::tempDir("shotdamage") + "/launcher.ini";
    game::LaunchConfig a;
    CHECK_EQ(a.shotDamage, 100);
    a.shotDamage = 25;
    a.save(f);
    game::LaunchConfig b;
    CHECK(b.load(f));
    CHECK_EQ(b.shotDamage, 25);
    for (const auto& [in, out] : {std::pair<const char*, int>{"999", 400}, {"1", 25}}) {
        std::ofstream(f) << "shotdamage=" << in << "\n";
        game::LaunchConfig c;
        CHECK(c.load(f));
        CHECK_EQ(c.shotDamage, out);
    }
}
