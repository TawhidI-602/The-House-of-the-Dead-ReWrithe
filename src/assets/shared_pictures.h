// The picture keys of one stage's custom models (assets/mods.cpp, TexturePacks::build): a picture with the same pixels
// drawn the same way has one key, whichever files it comes from. A pack's many small models (an animation's steps, an
// alphabet) carry the same atlas each; a stage has kMaxVirtual keys in all.
#pragma once

#include "assets/mods.h"

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

namespace hotd {

class SharedPictures {
public:
    // the key given to the same picture drawn the same way before (`how`: the caller's flags; `rows`: its colour rows), -1: none
    int64_t find(const std::shared_ptr<const ReplImage>& img, uint32_t how, const std::vector<uint16_t>& rows);
    void add(const std::shared_ptr<const ReplImage>& img, uint32_t how, const std::vector<uint16_t>& rows, int64_t key);

private:
    struct One {
        std::shared_ptr<const ReplImage> img;
        uint32_t how;
        std::vector<uint16_t> rows;
        int64_t key;
    };
    uint64_t hashOf(const std::shared_ptr<const ReplImage>& img);
    std::unordered_multimap<uint64_t, One> known_;
    std::unordered_map<const ReplImage*, uint64_t> hashes_;   // (known_ holds the pictures: an address stays one picture)
    std::shared_ptr<const ReplImage> asked_;                  // the last one asked for (find, then add)
    uint64_t askedHash_ = 0;
};

} // namespace hotd
