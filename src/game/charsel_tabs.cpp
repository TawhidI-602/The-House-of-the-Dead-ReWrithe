// charsel5: Character Select's tabs (see charsel_tabs.h)
#include "game/charsel_tabs.h"

#include "game/charkind.h"
#include "game/charmaker.h"
#include "game/modchars.h"

#include <algorithm>

namespace hotd::game::charsel {

const char* tabName(int tab)
{
    switch (tab) {
    case kTabHotd1: return "HOTD1";
    case kTabHotd2: return "HOTD2";
    case kTabMods: return "Mods";
    case kTabCustom: return "Custom";
    default: return "";
    }
}

int tabOfEntry(int rigFranchise, bool fromMod)
{
    if (rigFranchise == 1) return kTabHotd1;
    if (rigFranchise == 2) return kTabHotd2;
    return rigFranchise >= 0 || fromMod ? kTabMods : kTabCustom;
}

int tabOf(int ch)
{
    if (ch < charmaker::kCharFirst)
        return kTabHotd1;
    const auto& l = charmaker::library().list;
    const size_t i = size_t(ch - charmaker::kCharFirst);
    if (i >= l.size())
        return kTabCustom;
    const charmaker::Entry& e = l[i];
    int f = -1;
    if (e.rigChar >= 0) {
        const auto& d = modchars::list();
        f = e.rigChar < int(d.size()) ? d[size_t(e.rigChar)].c.franchise : 0;
    }
    return tabOfEntry(f, !e.mod.empty());
}

void split(const std::vector<int>& order, std::vector<int> out[kTabCount])
{
    for (int t = 0; t < kTabCount; ++t)
        out[t].clear();
    for (int ch : order)
        out[tabOf(ch)].push_back(ch);
}

bool kindOf(int ch, int& kind, int& chapter)
{
    if (ch < charmaker::kCharFirst)
        return false;
    const auto& l = charmaker::library().list;
    const size_t i = size_t(ch - charmaker::kCharFirst);
    if (i >= l.size() || l[i].rigChar < 0)
        return false;
    const auto& d = modchars::list();
    if (l[i].rigChar >= int(d.size()))
        return false;
    const ModPack::CharDef& c = d[size_t(l[i].rigChar)].c;
    kind = charkind::kindOf(c.kind, c.group, c.rig);
    chapter = charkind::first(c.chapters);
    return true;
}

int orderOf(int ch)
{
    const auto& l = charmaker::library().list;
    const size_t i = ch < charmaker::kCharFirst ? l.size() : size_t(ch - charmaker::kCharFirst);
    const auto& d = modchars::list();
    return i < l.size() && l[i].rigChar >= 0 && l[i].rigChar < int(d.size()) ? d[size_t(l[i].rigChar)].c.order : 0;
}

void orderByKind(std::vector<int>& l, const std::function<int(int)>& key)
{
    std::vector<std::pair<int, int>> k;
    k.reserve(l.size());
    for (int ch : l)
        k.push_back({key(ch), ch});
    std::stable_sort(k.begin(), k.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (size_t i = 0; i < l.size(); ++i)
        l[i] = k[i].second;
}

void orderByKind(std::vector<int>& l)
{
    orderByKind(l, [](int ch) {
        int kind = 0, chapter = -1;
        return kindOf(ch, kind, chapter) ? charkind::selectKey(orderOf(ch), kind, chapter) : charkind::selectKey(0, charkind::kCount, -1);
    });
}

} // namespace hotd::game::charsel

namespace hotd::game::charsel {
bool entryUsable(int rigChar, bool creature, bool unlocked)
{
    return rigChar >= 0 || !creature || unlocked;
}
} // namespace hotd::game::charsel

namespace hotd::game::charsel {
int seatBoxWidth(int players)
{
    return std::clamp((640 - 40) / std::max(players, 1), 150, 300);
}
} // namespace hotd::game::charsel
