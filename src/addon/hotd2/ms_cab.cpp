// HOTD2 add-on: Microsoft cabinets (cabinet.h).
#include "addon/hotd2/cabinet.h"

#include "addon/hotd2/cancel.h"
#include "assets/archive.h"

#include <algorithm>
#include <map>

namespace hotd::hotd2 {

namespace {

uint16_t le16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }
uint32_t le32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }

constexpr uint64_t kBiggestFolder = 256ull << 20;
constexpr uint16_t kReserves = 4;   // header flag: reserved areas in the header, the folders and the data blocks

struct Folder {
    uint32_t at = 0;
    uint16_t blocks = 0, type = 0;
};
struct Item {
    uint32_t size = 0, off = 0;
    uint16_t folder = 0;
};

class MsCab : public Cabinet {
public:
    bool open(ReadAt cab)
    {
        cab_ = std::move(cab);
        uint8_t h[36];
        if (!cab_(0, h, sizeof h) || h[0] != 'M' || h[1] != 'S' || h[2] != 'C' || h[3] != 'F') return false;
        const uint32_t files = le32(h + 16);
        const uint16_t folders = le16(h + 26), count = le16(h + 28), flags = le16(h + 30);
        if (flags & ~kReserves) return false;   // (a set of several cabinets)
        uint64_t at = 36;
        uint8_t folderReserve = 0;
        if (flags & kReserves) {
            uint8_t r[4];
            if (!cab_(at, r, 4)) return false;
            folderReserve = r[2];
            blockReserve_ = r[3];
            at += 4ull + le16(r);
        }
        for (int i = 0; i < folders; ++i, at += 8ull + folderReserve) {
            uint8_t f[8];
            if (!cab_(at, f, 8)) return false;
            folders_.push_back({le32(f), le16(f + 4), uint16_t(le16(f + 6) & 15)});
        }
        at = files;
        for (int i = 0; i < count; ++i) {
            uint8_t f[16];
            if (!cab_(at, f, 16)) return false;
            at += 16;
            std::string name;
            for (uint8_t c = 0; name.size() < 256; ++at) {
                if (!cab_(at, &c, 1)) return false;
                if (!c) break;
                name += c == '\\' ? '/' : (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : char(c);
            }
            ++at;
            names_.push_back(std::move(name));
            items_.push_back({le32(f), le32(f + 4), le16(f + 8)});
        }
        return true;
    }

    std::optional<std::vector<uint8_t>> read(size_t i) const override
    {
        if (i >= items_.size()) return std::nullopt;
        const Item& it = items_[i];
        const uint64_t end = uint64_t(it.off) + it.size;
        if (it.folder >= folders_.size() || it.size > kBiggestCabFile || end > kBiggestFolder) return std::nullopt;
        const Folder& f = folders_[it.folder];
        if (f.type > 1) return std::nullopt;   // (0 stored, 1 MSZIP)
        // a folder is unpacked whole (MSZIP looks back into it) and kept: many files share one
        auto have = unpacked_.find(it.folder);
        if (have == unpacked_.end()) {
            std::optional<std::vector<uint8_t>> d = unpack(f);
            if (!d) return std::nullopt;
            if (kept_ + d->size() > kKeep) unpacked_.clear(), kept_ = 0;
            kept_ += d->size();
            have = unpacked_.emplace(it.folder, std::move(*d)).first;
        }
        const std::vector<uint8_t>& out = have->second;
        if (out.size() < end) return std::nullopt;
        return std::vector<uint8_t>(out.begin() + std::ptrdiff_t(it.off), out.begin() + std::ptrdiff_t(end));
    }

private:
    static constexpr size_t kKeep = 96u << 20;
    std::optional<std::vector<uint8_t>> unpack(const Folder& f) const
    {
        std::vector<uint8_t> out, block;
        uint64_t at = f.at;
        for (int b = 0; b < f.blocks; ++b) {
            checkCancel();
            uint8_t h[8];
            if (!cab_(at, h, 8)) return std::nullopt;
            const uint16_t packed = le16(h + 4), plain = le16(h + 6);
            at += 8ull + blockReserve_;
            block.resize(packed);
            if (!cab_(at, block.data(), packed)) return std::nullopt;
            at += packed;
            const size_t have = out.size();
            if (uint64_t(have) + plain > kBiggestFolder) return std::nullopt;
            out.resize(have + plain);
            if (f.type == 0) {
                if (packed != plain) return std::nullopt;
                std::copy(block.begin(), block.end(), out.begin() + std::ptrdiff_t(have));
            } else if (packed < 2 || block[0] != 'C' || block[1] != 'K' ||
                       !inflateRaw(block.data() + 2, packed - 2u, out.data(), out.size(), have)) {
                return std::nullopt;
            }
        }
        return out;
    }

    mutable std::map<uint16_t, std::vector<uint8_t>> unpacked_;   // by folder
    mutable size_t kept_ = 0;
    ReadAt cab_;
    std::vector<Folder> folders_;
    std::vector<Item> items_;
    uint8_t blockReserve_ = 0;
};

} // namespace

std::unique_ptr<Cabinet> openMsCab(ReadAt cab)
{
    auto c = std::make_unique<MsCab>();
    if (!c->open(std::move(cab))) return nullptr;
    return c;
}

} // namespace hotd::hotd2
