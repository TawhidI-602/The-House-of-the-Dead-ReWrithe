// Unlocks (unlocks.h)
#include "util/save_file.h"
#include "game/unlocks.h"

#include <filesystem>
#include <fstream>
#include <string>

namespace hotd::game::unlocks {

namespace {
int gCleared = -1;   // -1 not read yet
std::string file(const std::string& prefDir)
{
    std::string d = prefDir;
    if (!d.empty() && d.back() != '/' && d.back() != '\\')
        d += '/';
    return d + "unlocks.ini";
}
}   // namespace

bool gameCleared(const std::string& prefDir)
{
    if (gCleared < 0) {
        gCleared = 0;
        std::ifstream f(file(prefDir));
        for (std::string line; std::getline(f, line) && line.size() < 256;) {
            std::string s;
            for (char c : line)
                if (c != ' ' && c != '\t' && c != '\r')
                    s += c;
            if (s == "game_cleared=1")
                gCleared = 1;
        }
    }
    return gCleared == 1;
}

void markGameCleared(const std::string& prefDir)
{
    if (gameCleared(prefDir))
        return;
    gCleared = 1;
    std::error_code ec;
    std::filesystem::create_directories(prefDir, ec);
    util::writeSaveFile(file(prefDir), "; HOTD ReWrithe: what you have unlocked\n[unlocks]\ngame_cleared = 1\n");
}

void setGameClearedForTest(bool on) { gCleared = on ? 1 : 0; }

}   // namespace hotd::game::unlocks
