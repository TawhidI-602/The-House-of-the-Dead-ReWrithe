// mods.log's background writer (assets/mod_log.cpp): lines that come while the log is being written are not lost, whoever
// writes them, and flush() returns with every line in the file
#include "check.h"

#include "assets/mod_log.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>

using namespace hotd;
namespace fs = std::filesystem;

TEST(modlog_writer, no_line_is_lost)
{
    const fs::path dir = fs::temp_directory_path() / "hotd_modlog_writer";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir / "m", ec);
    ModPack p;
    p.id = "writer-test", p.dir = (dir / "m").string();
    modlog::clear();
    modlog::setSnapshot(dir.string() + "/", {{&p, true}}, {});
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));   // (past the once-a-second limit: the next line starts the writer)
    const auto lines = [](int who) {
        for (int i = 0; i < 40; ++i) modlog::note("mods: writer-test: line %d.%d", who, i);
    };
    std::thread a(lines, 1);
    lines(2);
    modlog::flushSoon();
    lines(3);
    a.join();
    modlog::flush();
    std::ifstream in(dir / "mods.log");
    std::stringstream ss;
    ss << in.rdbuf();
    const std::string text = ss.str() + "\n";
    int missing = 0;
    for (int who = 1; who <= 3; ++who)
        for (int i = 0; i < 40; ++i) {
            const std::string l = "line " + std::to_string(who) + "." + std::to_string(i);
            const size_t at = text.find(l);
            if (at == std::string::npos) ++missing;
        }
    CHECK_EQ(missing, 0);
    modlog::setSnapshot("", {}, {});   // (nothing more is written here)
    modlog::clear();
    in.close();
    fs::remove_all(dir, ec);
}
