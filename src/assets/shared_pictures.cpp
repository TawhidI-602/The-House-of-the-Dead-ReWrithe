#include "assets/shared_pictures.h"

#include <cstring>

namespace hotd {

uint64_t SharedPictures::hashOf(const std::shared_ptr<const ReplImage>& img)
{
    if (const auto it = hashes_.find(img.get()); it != hashes_.end()) return it->second;
    if (asked_ == img) return askedHash_;
    // eight bytes a step (the pixels are compared on a match: only a spread is needed)
    uint64_t h = uint64_t(img->width) << 32 | uint32_t(img->height);
    const std::vector<uint8_t>& p = img->rgba;
    size_t i = 0;
    for (; i + 8 <= p.size(); i += 8) {
        uint64_t v;
        std::memcpy(&v, p.data() + i, 8);
        h = (h ^ v) * 0x9E3779B97F4A7C15ull;
        h ^= h >> 32;
    }
    for (; i < p.size(); ++i) h = (h ^ p[i]) * 0x9E3779B97F4A7C15ull;
    asked_ = img, askedHash_ = h;
    return h;
}

int64_t SharedPictures::find(const std::shared_ptr<const ReplImage>& img, uint32_t how, const std::vector<uint16_t>& rows)
{
    const auto [a, b] = known_.equal_range(hashOf(img));
    for (auto it = a; it != b; ++it) {
        const One& o = it->second;
        if (o.how == how && o.rows == rows &&
            (o.img == img || (o.img->width == img->width && o.img->height == img->height && o.img->rgba == img->rgba)))
            return o.key;
    }
    return -1;
}

void SharedPictures::add(const std::shared_ptr<const ReplImage>& img, uint32_t how, const std::vector<uint16_t>& rows, int64_t key)
{
    const uint64_t h = hashOf(img);
    hashes_[img.get()] = h;
    known_.emplace(h, One{img, how, rows, key});
}

} // namespace hotd
