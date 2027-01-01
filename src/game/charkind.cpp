// fe2: a mod character's type and chapters (see charkind.h)
#include "game/charkind.h"

#include "game/lang.h"

#include <algorithm>
#include <cctype>
#include <filesystem>

namespace hotd::game::charkind {

const char* name(int kind)
{
    switch (kind) {
    case kPlayer: return "Players";
    case kHuman: return "Human NPCs";
    case kCreature: return "Creatures";
    case kBoss: return "Bosses";
    default: return "";
    }
}

int kindOf(int declared, const std::string& group, const std::string& rigFile)
{
    if (declared >= 0 && declared < kCount)
        return declared;
    std::string stem = std::filesystem::path(rigFile).stem().string();
    for (char& ch : stem)
        ch = char(std::tolower(static_cast<unsigned char>(ch)));
    auto starts = [&](const char* pre) { return stem.rfind(pre, 0) == 0; };
    if (starts("boss") || starts("b6boss"))   // (HOTD2's boss files: boss5, b6boss5, boss4_hod1 ...)
        return kBoss;
    if (group == "creature")
        return kCreature;
    if (starts("player"))   // (HOTD2's player files: player1-4, player_gold)
        return kPlayer;
    return kHuman;
}

int first(const std::vector<int>& chapters)
{
    // (a numbered chapter first: "Players, Chapter 1" for a player who is also in the intro; else the prologue, the
    // ending, Training: the codes are in story order)
    int num = 99, other = 99;
    for (int c : chapters) {
        if (c >= 1 && c <= 9)
            num = std::min(num, c);
        else
            other = std::min(other, c);
    }
    return num < 99 ? num : other < 99 ? other : -1;
}

int orderKey(int kind, int firstChapter)
{
    const int ch = firstChapter < 0 ? 99 : std::min(firstChapter, 98);   // (no chapter: after the others)
    return std::clamp(kind, 0, kCount - 1) * 100 + ch;
}

int selectKey(int order, int kind, int firstChapter)
{
    return order > 0 ? std::min(order, 999) - 1000 : orderKey(kind, firstChapter);
}

std::string chapterName(int chapter)
{
    if (chapter == kPrologue) return "Prologue";
    if (chapter == kEnding) return "Ending";
    if (chapter == kTraining) return "Training";
    return "Chapter " + std::to_string(chapter);
}

std::string groupLine(int kind, int firstChapter)
{
    const std::string type = lang::tr(name(kind));
    if (firstChapter < 0)
        return type;
    const std::string ch = firstChapter >= 1 && firstChapter <= 9
                               ? lang::fmt("Chapter {n}", {{"n", std::to_string(firstChapter)}})
                               : lang::tr(chapterName(firstChapter));
    return lang::fmt("{type}, {chapter}", {{"type", type}, {"chapter", ch}});
}

std::string appears(const std::vector<int>& chapters)
{
    std::vector<int> v = chapters;
    std::sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end()), v.end());
    std::string nums, rest;
    int n = 0;
    for (int c : v) {
        if (c >= 1 && c <= 9)
            nums += (n++ ? ", " : "") + std::to_string(c);
        else
            rest += (rest.empty() ? "" : ", ") + chapterName(c);
    }
    std::string s = n == 0 ? std::string() : (n == 1 ? "Chapter " : "Chapters ") + nums;
    if (!rest.empty())
        s += (s.empty() ? "" : ", ") + rest;
    return s;
}

} // namespace hotd::game::charkind
