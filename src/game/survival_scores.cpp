#include "game/survival_scores.h"

#include "game/survival.h"
#include "util/save_file.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

namespace hotd::game {

namespace {

// the arena of a key (or an old key); -1 none
int arenaOfKey(const std::string& key)
{
    const auto& a = survivalArenas();
    for (size_t i = 0; i < a.size(); ++i) {
        if (key == a[i].key)
            return int(i);
        for (const char* old : a[i].aliases)
            if (key == old)
                return int(i);
    }
    return -1;
}

// a row with its key and its number agreeing
SurvivalScores::Row placed(SurvivalScores::Row r)
{
    if (r.key.empty()) {
        if (r.arena >= 0 && r.arena < int(survivalArenas().size()))
            r.key = survivalArenas()[size_t(r.arena)].key;
    } else
        r.arena = arenaOfKey(r.key);
    return r;
}

// what rows of one arena have in common
std::string group(const SurvivalScores::Row& r) { return r.key.empty() ? "#" + std::to_string(r.arena) : r.key; }

} // namespace

SurvivalScores::SurvivalScores()
{
    static const char* kNames[kKept] = {"TAWHID", "ROGAN", "G", "THOMAS", "SOPHIE", "CURIEN", "KAGEO", "HERMIT", "CHARIOT", "ZOMBIE"};
    for (int i = 0; i < kKept; ++i) {
        Row r;
        r.name = kNames[i];
        r.wave = 12 - i;              // (round 12 .. 3: about where a decent player gets on Normal)
        r.score = (12 - i) * 2500;
        all_.push_back(placed(r));
    }
    settle();
}

void SurvivalScores::settle()
{
    std::stable_sort(all_.begin(), all_.end(), [](const Row& a, const Row& b) { return a.score > b.score; });
    std::map<std::string, int> count;
    all_.erase(std::remove_if(all_.begin(), all_.end(), [&](const Row& r) { return ++count[group(r)] > kKept; }), all_.end());
    for (int i = 0; i < kKept; ++i)
        rows[i] = i < int(all_.size()) ? all_[size_t(i)] : Row{};
}

bool SurvivalScores::load(const std::string& path)
{
    std::ifstream f(path);
    if (!f) {
        const std::filesystem::path p(path);
        if (p.filename() != kFile)
            return false;
        f.clear();
        f.open(p.parent_path() / kOldFile);
        if (!f)
            return false;
    }
    std::vector<Row> got;
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream s(line);
        Row r;
        if (!(s >> r.score >> r.wave >> r.arena))
            continue;
        std::getline(s >> std::ws, r.name);
        if (const size_t tab = r.name.rfind('\t'); tab != std::string::npos) {
            r.key = r.name.substr(tab + 1);
            r.name.resize(tab);
        }
        got.push_back(placed(r));
    }
    if (got.empty())
        return false;
    const SurvivalScores defaults;   // (a short table: the defaults fill its places, as before)
    for (size_t i = got.size(); i < size_t(kKept); ++i)
        got.push_back(defaults.rows[i]);
    all_ = std::move(got);
    settle();
    return true;
}

bool SurvivalScores::save(const std::string& path) const
{
    std::ostringstream f;
    for (const Row& r : all_)
        f << r.score << ' ' << r.wave << ' ' << r.arena << ' ' << r.name << '\t' << r.key << '\n';
    return util::writeSaveFile(path, f.str());
}

bool SurvivalScores::isHigh(int score) const { return score > 0 && score > rows[kKept - 1].score; }

int SurvivalScores::place(const Row& r) const
{
    if (r.score <= 0)
        return -1;
    const std::string g = group(placed(r));
    int at = 0;
    for (const Row& o : all_)
        at += group(o) == g && o.score >= r.score ? 1 : 0;   // (an equal score stays above the new one)
    return at < kKept ? at : -1;
}

int SurvivalScores::insert(const Row& r)
{
    const int at = place(r);
    if (at < 0)
        return -1;
    all_.push_back(placed(r));   // (last among its equals: the stable sort leaves it there)
    settle();
    return at;
}

std::vector<SurvivalScores::Row> SurvivalScores::ofArena(int arena) const
{
    std::vector<Row> v;
    for (const Row& r : all_)
        if (r.arena == arena)
            v.push_back(r);
    return v;
}

std::vector<std::string> survivalScoreTableNames()
{
    std::vector<std::string> v{"Survival: All Arenas"};
    for (const SurvivalArena& a : survivalArenas())
        v.push_back(std::string("Survival: ") + a.shortName);
    return v;
}

std::vector<SurvivalScores::Row> survivalScoreTable(const SurvivalScores& t, int page)
{
    if (page > 0)
        return t.ofArena(page - 1);
    std::vector<SurvivalScores::Row> v;
    for (const SurvivalScores::Row& r : t.rows)
        if (r.score > 0)
            v.push_back(r);
    return v;
}

} // namespace hotd::game
