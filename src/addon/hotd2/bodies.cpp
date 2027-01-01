// HOTD2 add-on: the bodies and their motions (bodies.h).
#include "addon/hotd2/bodies.h"

#include <algorithm>
#include <map>
#include <set>

namespace hotd::hotd2 {

namespace {

const char* const kFamilies[] = {
    "ans", "assb", "bat", "boss1", "boss2", "boss3", "boss4", "boss5", "boss6", "cha", "cibi", "debu", "ebi", 
    "frog", "g", "gold", "hod1", "hzom", "kage", "kame", "katana", "komono", "komono_bridge", "komono_souko", 
    "komono_man", "komono_niwa", "komono_door", "komono_colo", "komono_st2", "komono_st6", "ksei", "lsr", "mol", 
    "nick", "nya", "ono", "people", "player", "player1", "player2", "player3", "player4", "player5", "player6", 
    "playerend", "skag", "szom", "trn", "zom"};

struct Run {
    const char* family;
    int place;
    const char* file;
    int block, count;
};
const Run kRuns[] = {
#include "addon/hotd2/motion_families.inc"
};

bool starts(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }
std::string rstrip(std::string s, const char* any)
{
    while (!s.empty() && std::string(any).find(s.back()) != std::string::npos) s.pop_back();
    return s;
}

} // namespace

std::vector<std::string> motionFamiliesFor(const std::string& body)
{
    static const std::map<std::string, std::string> kAlias = {{"zabat", "bat"},   {"zabat_wing", "bat"}, {"cat", "nya"},
                                                             {"frog_gold", "frog"}, {"zskamere", "kame"}, {"boss3l", "boss3"},
                                                             {"curien", "hod1"},  {"samson", "hod1"},
                                                             {"znkagey", "kage"}};
    std::vector<std::string> picks;
    auto add = [&](const std::string& n) {
        if (std::find(std::begin(kFamilies), std::end(kFamilies), n) != std::end(kFamilies) &&
            std::find(picks.begin(), picks.end(), n) == picks.end())
            picks.push_back(n);
    };
    const std::string stem = body.substr(0, body.find('#'));
    if (const auto a = kAlias.find(stem); a != kAlias.end()) add(a->second);
    if (starts(stem, "b6")) add(rstrip(stem.substr(2), "qz_wing"));
    add(stem);
    std::string s = stem;
    for (const char* pre : {"zn", "zs", "z"})
        if (starts(s, pre)) add(s.substr(std::string(pre).size()));
    const std::string s2 = rstrip(s, "0123456789abx");
    add(s2);
    for (const char* pre : {"zn", "zs"})
        if (starts(s2, pre)) add(s2.substr(2));
    if (starts(stem, "player")) add("player"), add("playerend");
    static const std::set<std::string> kPeople = {"hitoc", "harold", "hou", "logan", "deka_musume", "deka_otoko",
                                                  "tutorial", "curien", "char_adv04"};
    if (starts(stem, "hito_") || kPeople.count(stem)) add("people");
    if (stem == "harold") add("zom");   // (Bob is one of the creatures: user 2026-12-28, "still doing a human animation")
    if (stem.size() >= 5 && stem.compare(stem.size() - 5, 5, "_hod1") == 0) add("hod1");
    // the family HOTD2's program has the body wait and fight in, where its name does not say it (the skeleton's list of
    // waiting motions, Hod2.exe 0x59192C; game/h2idle.cpp)
    static const std::map<std::string, std::string> kFights = {{"harold", "debu"}, {"znchain", "cha"}, {"zndina", "cha"},
                                                               {"znjikken1", "ebi"}, {"znjikken2", "ebi"}, {"znele", "ebi"}, {"znjoe", "ksei"}, {"znkagex", "skag"},
                                                               {"znonoo", "ono"}, {"znonoopa", "ono"}};
    if (const auto f = kFights.find(stem); f != kFights.end()) add(f->second);
    if (starts(stem, "zs")) add("szom");
    if (starts(stem, "zn") || starts(stem, "zs")) add("zom"), add("hzom");
    return picks;
}

std::vector<MotionAt> familyMotions(const std::string& family)
{
    std::vector<MotionAt> out;
    for (const Run& r : kRuns)
        if (family == r.family)
            for (int i = 0; i < r.count; ++i) out.push_back({r.place + i, r.file, r.block + i});
    return out;
}

std::vector<Body> listBodies(const Tables& tables)
{
    const std::map<int, FilePart> models = tables.models();
    std::set<uint32_t> valid = {0};
    for (const auto& [id, p] : models) valid.insert(uint32_t(id));
    const FlatView view = tables.block();
    const std::vector<uint64_t> typed = tables.bodyTypeRoots();
    std::vector<std::pair<uint64_t, int>> roots;
    std::set<uint64_t> known;
    for (size_t t = 0; t < typed.size(); ++t)
        if (known.insert(typed[t]).second) roots.push_back({typed[t], int(t)});
    for (uint64_t va : findNodeTrees(view, view.base(), view.base() + view.size(), valid))
        if (known.insert(va).second) roots.push_back({va, -1});
    std::vector<Body> out;
    std::map<std::string, int> used;
    for (const auto& [root, type] : roots) {
        std::vector<SkelNode> nodes;
        std::string err;
        if (!readSkeleton(view, root, nodes, err)) continue;
        std::vector<std::pair<std::string, int>> files;   // (first seen wins a tie)
        Body b;
        b.root = root, b.type = type;
        for (const SkelNode& n : nodes) {
            b.slots = std::max(b.slots, n.slot + 1);
            const auto m = n.model ? models.find(int(n.model)) : models.end();
            if (m == models.end() || m->second.file.size() < 4) continue;
            const std::string name = m->second.file.substr(0, m->second.file.size() - 4);
            auto f = std::find_if(files.begin(), files.end(), [&](const auto& x) { return x.first == name; });
            if (f == files.end()) files.push_back({name, 1});
            else ++f->second;
        }
        if (files.empty()) continue;
        const auto best = std::max_element(files.begin(), files.end(), [](const auto& a, const auto& c) { return a.second < c.second; });
        const int nth = ++used[best->first];
        b.name = nth == 1 ? best->first : best->first + "_" + std::to_string(nth);
        out.push_back(std::move(b));
    }
    return out;
}

} // namespace hotd::hotd2
