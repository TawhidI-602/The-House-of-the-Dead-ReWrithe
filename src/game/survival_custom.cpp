// Custom Survival arenas (survmenu, user 2026-12-17): an arena mod (mod.ini type = arena) is one more SurvivalArena after the
// built-in four, shown on the Custom tab of the Survival menu. Ini only: it names a stage of the player's own files (chapter,
// event, wait) and the places on it; docs/modding.md "Custom Survival arenas".
#include "game/survival.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace hotd::game {

namespace {

std::string trimmed(const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(uint8_t(s[a]))) ++a;
    while (b > a && std::isspace(uint8_t(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

std::string lowered(std::string s)
{
    for (char& c : s) c = char(std::tolower(uint8_t(c)));
    return s;
}

// "1, 2.5, -3" -> numbers (false: any piece is not a number)
bool numbers(const std::string& v, std::vector<float>& out)
{
    out.clear();
    std::stringstream ss(v);
    std::string piece;
    while (std::getline(ss, piece, ',')) {
        piece = trimmed(piece);
        char* end = nullptr;
        const float f = std::strtof(piece.c_str(), &end);
        if (piece.empty() || *end) return false;
        out.push_back(f);
    }
    return !out.empty();
}

// the strings the arenas' const char* point at (stable for the run)
const char* keep(const std::string& s)
{
    static std::deque<std::string> store;
    store.push_back(s);
    return store.back().c_str();
}


} // namespace

std::string survivalSetCustomArenas(const std::vector<std::string>& modDirs)
{
    std::vector<SurvivalArena>& all = survivalArenaStore();
    all.erase(std::remove_if(all.begin(), all.end(), [](const SurvivalArena& a) { return a.custom; }), all.end());
    std::string said;
    for (const std::string& dir : modDirs) {
        const std::string id = std::filesystem::path(dir).filename().string();
        std::ifstream ini(std::filesystem::path(dir) / "mod.ini");
        SurvivalArena a;
        a.custom = true;
        a.key = keep(id);
        a.name = keep(id);
        a.chapter = -1;
        a.event = -1;
        bool inArena = false, hasStage = false;
        std::string name, why;
        bool lanesSet = false;
        std::vector<float> n;
        std::string line;
        int lineNo = 0;
        auto fail = [&](const std::string& m) { if (why.empty()) why = "line " + std::to_string(lineNo) + ": " + m; };
        while (std::getline(ini, line)) {
            ++lineNo;
            if (const size_t sc = line.find(';'); sc != std::string::npos) line.resize(sc);
            line = trimmed(line);
            if (line.empty() || line[0] == '#') continue;
            if (line[0] == '[') {
                const std::string sec = lowered(trimmed(line.substr(1, line.find(']') - 1)));
                inArena = sec == "arena";
                continue;
            }
            const size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            const std::string k = lowered(trimmed(line.substr(0, eq))), v = trimmed(line.substr(eq + 1));
            if (!inArena) {
                if (k == "name") name = v;
                continue;
            }
            const int iv = std::atoi(v.c_str());
            if (k == "chapter") {
                if (iv < 1 || iv > 4) fail("chapter = 1..4");
                a.chapter = iv - 1;
            } else if (k == "event") {
                if (iv < 0 || iv > 255) fail("event = a number 0..255");
                a.event = iv;
            } else if (k == "wait") {
                a.waitSkip = std::max(0, iv);
            } else if (k == "types") {
                if (!numbers(v, n)) { fail("types = creature type numbers, comma separated"); continue; }
                a.types.clear();
                for (float f : n) a.types.push_back(int(f));
            } else if (k == "takekind") {
                a.takeKind = iv;
            } else if (k == "entrykind") {
                a.entryKind = iv;
            } else if (k == "entryshare") {
                a.entryShare = std::clamp(iv, 0, 100);
            } else if (k == "view") {
                if (!numbers(v, n) || n.size() != 6) { fail("view = eyeX, eyeY, eyeZ, lookX, lookY, lookZ"); continue; }
                for (int i = 0; i < 6; ++i) a.view[size_t(i)] = n[size_t(i)];
            } else if (k == "door") {
                // door = x, y, z   or   door = x, y, z, viaX, viaZ, zLo, zHi (a lane: every door then needs one)
                if (!numbers(v, n) || (n.size() != 3 && n.size() != 7)) { fail("door = x, y, z [, viaX, viaZ, zLo, zHi]"); continue; }
                a.doors.push_back({n[0], n[1], n[2]});
                if (n.size() == 7) a.lanes.push_back({n[3], n[4], n[5], n[6]});
                lanesSet = lanesSet || n.size() == 7;
            } else {
                fail("[arena] " + k + ": not understood");
            }
            hasStage = true;
        }
        if (why.empty() && (!hasStage || a.chapter < 0 || a.event < 0)) why = "[arena] needs chapter = and event =";
        if (why.empty() && a.types.empty()) a.types = {11, 28, 24, 16};   // (Chapter 1's own standard creatures, weakest first)
        if (why.empty() && lanesSet && a.lanes.size() != a.doors.size()) why = "a door with a lane needs every door to have one";
        if (!why.empty()) {
            said += "arena mod " + id + ": " + why + "\n";
            continue;
        }
        if (!name.empty()) a.name = keep(name);
        a.shortName = a.name;
        all.push_back(std::move(a));
    }
    return said;
}

} // namespace hotd::game
