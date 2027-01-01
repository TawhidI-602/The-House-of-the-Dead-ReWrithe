// Survival's score table (docs/survival.md "Scores"): points, round, arena and name, the 10 best of EACH arena, and the
// High Scores page's tables over them (All Arenas, then one per arena).
// File: survival_arena_scores.txt in the settings folder, a row a line: "points round arena name<TAB>arena-key". The
// key names the arena whatever its number is (a player's arena mods move the numbers). Older versions' table
// (survival_scores.txt, 10 rows in all) is read once, while the new file is not there, and never written: an older
// version keeps its own.
#pragma once

#include <string>
#include <vector>

namespace hotd::game {

struct SurvivalScores {
    static constexpr int kKept = 10;                       // rows kept per arena, and rows a table shows
    static constexpr const char* kFile = "survival_arena_scores.txt";
    static constexpr const char* kOldFile = "survival_scores.txt";
    struct Row {
        std::string name;
        int score = 0, wave = 0, arena = 0;                // arena: index into survivalArenas(); -1 its mod is off
        std::string key;                                   // the arena's key (empty: from the index)
    };
    Row rows[kKept];                                       // the best of all arenas
    SurvivalScores();
    // path not there and named kFile: the older versions' kOldFile beside it
    bool load(const std::string& path);
    bool save(const std::string& path) const;
    bool isHigh(int score) const;                          // would it enter the All Arenas table
    int place(const Row& r) const;                         // the place (0-based) it would take in its arena, or -1
    int insert(const Row& r);                              // files it: its place in its arena, or -1 (not kept)
    std::vector<Row> ofArena(int arena) const;             // that arena's rows, best first

private:
    std::vector<Row> all_;                                 // every kept row, best first
    void settle();                                         // sorted, cut to kKept per arena, rows rebuilt
};

// the High Scores page's Survival tables: page 0 All Arenas, page 1 + i the arena i
std::vector<std::string> survivalScoreTableNames();
std::vector<SurvivalScores::Row> survivalScoreTable(const SurvivalScores& t, int page);

} // namespace hotd::game
