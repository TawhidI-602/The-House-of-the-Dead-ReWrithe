// Survival's score tables (game/survival_scores.h): ten rows of each arena, All Arenas, the older table's file.
#include "check.h"

#include "game/survival.h"

#include <filesystem>
#include <fstream>
#include <sstream>

using namespace hotd;
namespace fs = std::filesystem;

namespace {
std::string readAll(const fs::path& p)
{
    std::ifstream f(p, std::ios::binary);
    std::ostringstream s;
    s << f.rdbuf();
    return s.str();
}
} // namespace

TEST(survival, scores_per_arena)
{
    game::SurvivalScores s;
    CHECK(game::survivalArenas().size() >= 4);
    // another arena's table is empty: a low score enters it, at its first place, and not All Arenas
    const game::SurvivalScores::Row low{"LOW", 100, 1, 1};
    CHECK_EQ(s.place(low), 0);
    CHECK_EQ(s.insert(low), 0);
    CHECK(!s.isHigh(100));
    CHECK_EQ(s.rows[9].name, std::string("ZOMBIE"));
    // ten of each arena are kept, however high the other arenas' scores are
    for (int i = 0; i < 12; ++i)
        s.insert({"BIG", 100000 + i, 20, 2});
    CHECK_EQ(s.ofArena(2).size(), size_t(10));
    CHECK_EQ(s.ofArena(2)[9].score, 100002);
    CHECK_EQ(s.ofArena(0).size(), size_t(10));
    CHECK_EQ(s.ofArena(1).size(), size_t(1));
    CHECK_EQ(s.rows[0].score, 100011);
    CHECK_EQ(s.place({"X", 100, 1, 1}), 1);      // (below the equal score filed first)
    CHECK_EQ(s.place({"X", 100002, 1, 2}), -1);  // (equal to the arena's tenth)
    CHECK_EQ(s.place({"X", 0, 1, 1}), -1);
    // the file keeps every row
    const std::string f = (fs::path(test::tempDir("survival_arenas")) / game::SurvivalScores::kFile).string();
    CHECK(s.save(f));
    game::SurvivalScores l;
    CHECK(l.load(f));
    for (int a = 0; a < 3; ++a) CHECK_EQ(l.ofArena(a).size(), s.ofArena(a).size());
    CHECK_EQ(l.ofArena(1)[0].name, std::string("LOW"));
    // the High Scores page: All Arenas, then one table an arena
    CHECK_EQ(game::survivalScoreTableNames().size(), game::survivalArenas().size() + 1);
    CHECK_EQ(game::survivalScoreTableNames()[0], std::string("Survival: All Arenas"));
    CHECK_EQ(game::survivalScoreTable(l, 0).size(), size_t(10));
    CHECK_EQ(game::survivalScoreTable(l, 2).size(), size_t(1));
    CHECK_EQ(game::survivalScoreTable(l, 2)[0].name, std::string("LOW"));
}

TEST(survival, scores_old_file)
{
    const fs::path dir = test::tempDir("survival_oldfile");
    fs::remove(dir / game::SurvivalScores::kFile);
    const std::string old = "900 3 1 ONE\n800 2 0 TWO WORDS\n70 1 99 GONE ARENA\n";
    std::ofstream(dir / game::SurvivalScores::kOldFile, std::ios::binary) << old;
    const std::string f = (dir / game::SurvivalScores::kFile).string();
    game::SurvivalScores s;
    CHECK(s.load(f));
    // nothing lost: the three rows in their arenas, the defaults in the other places as before
    CHECK_EQ(s.ofArena(1).size(), size_t(1));
    CHECK_EQ(s.ofArena(1)[0].name, std::string("ONE"));
    CHECK_EQ(s.ofArena(99).size(), size_t(1));
    CHECK_EQ(s.ofArena(0).size(), size_t(8));   // TWO WORDS and the defaults of places 4 .. 10
    CHECK_EQ(s.ofArena(0)[7].name, std::string("TWO WORDS"));
    CHECK_EQ(s.rows[0].name, std::string("THOMAS"));
    // the older version's file is left as it was; the new file is read once it is there
    CHECK(s.insert({"NEW", 5000, 4, 1}) == 0);
    CHECK(s.save(f));
    CHECK_EQ(readAll(dir / game::SurvivalScores::kOldFile), old);
    game::SurvivalScores l;
    CHECK(l.load(f));
    CHECK_EQ(l.ofArena(1).size(), size_t(2));
    CHECK_EQ(l.ofArena(99).size(), size_t(1));
    // the arena goes by its key, not its number (arena mods move the numbers)
    std::ofstream(f, std::ios::binary) << "500 2 0 MOVED\t" << game::survivalArenas()[2].key << "\n600 2 1 OFF\tsome-mod-arena\n";
    game::SurvivalScores k;
    CHECK(k.load(f));
    CHECK_EQ(k.ofArena(2).size(), size_t(1));
    CHECK_EQ(k.ofArena(2)[0].name, std::string("MOVED"));
    CHECK_EQ(k.ofArena(-1).size(), size_t(1));
    CHECK(k.save(f));
    CHECK(readAll(f).find("OFF\tsome-mod-arena") != std::string::npos);
}
