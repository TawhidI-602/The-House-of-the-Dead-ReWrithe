// One stretch of a vertex buffer shared by things that need their place only while they are drawn: the posed copies of the
// rigs' meshes (Renderer::sendRig; a place for each of a pack's 32 rigs x 16 bodies was 220 MB, a scene draws a few)
#pragma once

#include <algorithm>
#include <cstdint>
#include <map>
#include <vector>

namespace hotd {

class SlotRoom {
public:
    void reset(int first, int size) { first_ = first, size_ = size, at_.clear(); }
    int size() const { return size_; }
    // `key`'s place for `count` vertices in the picture `now` (a number that grows from picture to picture): the one it has,
    // else the first gap; when there is none, the places not asked for since the last picture are given up. -1: no room
    int take(uint32_t key, int count, uint64_t now)
    {
        if (const auto it = at_.find(key); it != at_.end()) {
            if (it->second.count == count) {
                it->second.now = now;
                return it->second.first;
            }
            at_.erase(it);
        }
        int at = gap(count);
        if (at < 0) {
            std::erase_if(at_, [now](const auto& p) { return p.second.now < now; });
            at = gap(count);
        }
        if (at >= 0) at_[key] = {at, count, now};
        return at;
    }

private:
    struct Place { int first = 0, count = 0; uint64_t now = 0; };
    int gap(int count) const
    {
        std::vector<std::pair<int, int>> used;   // first, end
        for (const auto& [k, p] : at_) used.emplace_back(p.first, p.first + p.count);
        std::sort(used.begin(), used.end());
        int from = first_;
        for (const auto& [a, b] : used) {
            if (a - from >= count) return from;
            from = std::max(from, b);
        }
        return first_ + size_ - from >= count ? from : -1;
    }
    int first_ = 0, size_ = 0;
    std::map<uint32_t, Place> at_;
};

} // namespace hotd
