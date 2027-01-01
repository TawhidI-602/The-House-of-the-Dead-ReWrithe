// what the player keeps: a write that cannot happen is noted (the game then says so once), and the old file is left as it
// was. A folder where "<file>.new" must go stands for a read-only folder or a full disk (the same write fails)
#include "check.h"

#include "game/bossmode.h"
#include "game/charmaker.h"
#include "game/launcher.h"
#include "game/pcmode_scores.h"
#include "game/survival.h"
#include "game/typing.h"
#include "util/save_file.h"

#include <filesystem>
#include <fstream>
#include <string>

using namespace hotd;
namespace fs = std::filesystem;

namespace {
std::string read(const std::string& p)
{
    std::ifstream f(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}
std::string blocked(const std::string& dir, const std::string& name)   // a file "old" whose next write fails
{
    const std::string p = (fs::path(dir) / name).string();
    std::ofstream(p, std::ios::binary) << "old";
    fs::create_directories(p + ".new");
    return p;
}
} // namespace

TEST(savefail, write_failure_noted_and_old_file_kept)
{
    const std::string dir = test::tempDir("savefail");
    const std::string ok = (fs::path(dir) / "ok.txt").string();
    util::gSaveFailed = false;
    CHECK(util::writeSaveFile(ok, "new"));
    CHECK(!util::saveFailed());
    const std::string p = blocked(dir, "a.txt");
    CHECK(!util::writeSaveFile(p, "new"));
    CHECK(util::saveFailed());
    CHECK_EQ(read(p), std::string("old"));
}

TEST(savefail, settings_and_score_tables)
{
    const std::string dir = test::tempDir("savefail_tables");
    auto noted = [&](const char* name, auto save) {
        const std::string p = blocked(dir, name);
        util::gSaveFailed = false;
        save(p);
        CHECK_MSG(util::saveFailed(), std::string(name) + ": not noted");
        CHECK_MSG(read(p) == "old", std::string(name) + ": the old file changed");
    };
    noted("launcher.ini", [](const std::string& p) { game::LaunchConfig().save(p); });
    noted("bosstimes.cfg", [](const std::string& p) { game::BossTimes().save(p); });
    noted("pcmode_scores.txt", [](const std::string& p) { game::PcModeScores().save(p); });
    noted("survival_scores.txt", [](const std::string& p) { game::SurvivalScores().save(p); });
    noted("totd_stats.txt", [](const std::string& p) { game::TypingRecord().save(p); });
}
