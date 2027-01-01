// see horde_mix.h
#include "game/horde_mix.h"

#include <algorithm>

namespace hotd::game {

void HordeMix::saw(int type)
{
    ++turn_;
    for (auto& l : last_)
        if (l.first == type) {
            l.second = turn_;
            return;
        }
    last_.push_back({type, turn_});
}

uint32_t HordeMix::turnOf(int type) const
{
    for (const auto& l : last_)
        if (l.first == type) return l.second;
    return 0;   // (never)
}

int HordeMix::pick(const std::vector<MixKind>& kinds, const std::vector<int>& alive, const std::function<uint32_t()>& random) const
{
    if (kinds.empty()) return -1;
    std::vector<int> order;
    for (size_t i = 0; i < kinds.size(); ++i)
        if (kinds[i].life < kBig || std::find(alive.begin(), alive.end(), int(kinds[i].type)) == alive.end()) order.push_back(int(i));
    if (order.empty())
        for (size_t i = 0; i < kinds.size(); ++i) order.push_back(int(i));
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return turnOf(kinds[size_t(a)].type) < turnOf(kinds[size_t(b)].type); });
    return order[random() % uint32_t((order.size() + 1) / 2)];
}

} // namespace hotd::game
