// HOTD2 add-on: InstallShield cabinets (cabinet.h). The layout as read by unshield (David Eriksson, MIT); our own code.
#include "addon/hotd2/cabinet.h"

#include "addon/hotd2/cancel.h"
#include "assets/archive.h"

#include <algorithm>

namespace hotd::hotd2 {

namespace {

constexpr uint32_t kSignature = 0x28635349;          // "ISc("
constexpr uint16_t kSplit = 1, kScrambled = 2, kPacked = 4, kUnused = 8;
constexpr uint8_t kSameAsPrevious = 1;
constexpr size_t kRecord = 0x57, kChunk = 0x10000;   // a file's record; the most one chunk unpacks to

class IsCab : public Cabinet {
public:
    bool open(std::vector<uint8_t> header, std::function<ReadAt(int)> volume)
    {
        h_ = std::move(header);
        volume_ = std::move(volume);
        if (u(0, 4) != kSignature) return false;
        const uint32_t version = uint32_t(u(4, 4));
        const uint32_t major = version >> 24 == 1 ? (version >> 12) & 15 : ((version & 0xFFFF) / 100);
        if (major < 6) return false;
        const size_t cab = size_t(u(12, 4));
        const size_t table = cab + size_t(u(cab + 0x0C, 4));
        const uint32_t dirs = uint32_t(u(cab + 0x1C, 4)), files = uint32_t(u(cab + 0x28, 4));
        records_ = table + size_t(u(cab + 0x2C, 4));
        if (!files || files > 100000 || dirs > 10000 || records_ + uint64_t(files) * kRecord > h_.size()) return false;
        std::vector<std::string> folders;
        for (uint32_t d = 0; d < dirs; ++d) folders.push_back(text(table + size_t(u(table + 4 * size_t(d), 4))));
        for (uint32_t i = 0; i < files; ++i) {
            const size_t r = records_ + size_t(i) * kRecord;
            const size_t dir = size_t(u(r + 0x3E, 2));
            std::string name = text(table + size_t(u(r + 0x3A, 4)));
            if (dir < folders.size() && !folders[dir].empty()) name = folders[dir] + "/" + name;
            names_.push_back(std::move(name));
        }
        return true;
    }

    std::optional<std::vector<uint8_t>> read(size_t i) const override
    {
        if (i >= names_.size()) return std::nullopt;
        size_t r = records_ + i * kRecord;
        // a file stored once: its record points to the one with the data
        for (int hop = 0; hop < 16 && (u(r + 0x54, 1) & kSameAsPrevious); ++hop) {
            const size_t previous = size_t(u(r + 0x4C, 4));
            if (previous >= names_.size()) return std::nullopt;
            r = records_ + previous * kRecord;
        }
        const uint16_t flags = uint16_t(u(r, 2));
        const uint64_t size = u(r + 2, 8), packed = u(r + 10, 8), at = u(r + 18, 8);
        if ((flags & (kSplit | kScrambled | kUnused)) || size > kBiggestCabFile || packed > 2 * kBiggestCabFile)
            return std::nullopt;
        const ReadAt data = volume_ ? volume_(int(u(r + 0x55, 2))) : ReadAt();
        if (!data) return std::nullopt;
        std::vector<uint8_t> out(static_cast<size_t>(size));
        if (!(flags & kPacked)) {
            if (size && !data(at, out.data(), out.size())) return std::nullopt;
            return out;
        }
        // chunks, each {u16 size, a deflate stream of its own}
        std::vector<uint8_t> in, chunk(kChunk);
        size_t have = 0;
        for (uint64_t done = 0; done < packed;) {
            checkCancel();
            uint8_t n[2];
            if (!data(at + done, n, 2)) return std::nullopt;
            const size_t len = size_t(n[0]) | size_t(n[1]) << 8;
            done += 2;
            in.resize(len);
            size_t got = 0;
            if (!len || done + len > packed || !data(at + done, in.data(), len) ||
                !inflateRaw(in.data(), len, chunk.data(), chunk.size(), 0, &got) || have + got > out.size())
                return std::nullopt;
            std::copy_n(chunk.begin(), got, out.begin() + std::ptrdiff_t(have));
            have += got, done += len;
        }
        if (have != out.size()) return std::nullopt;
        return out;
    }

private:
    // n little-endian bytes of the header at `at` (0 outside it)
    uint64_t u(size_t at, int n) const
    {
        uint64_t v = 0;
        if (at > h_.size() || size_t(n) > h_.size() - at) return 0;
        for (int i = 0; i < n; ++i) v |= uint64_t(h_[at + size_t(i)]) << (8 * i);
        return v;
    }
    std::string text(size_t at) const
    {
        std::string s;
        for (; at < h_.size() && h_[at] && s.size() < 260; ++at) {
            const char c = char(h_[at]);
            s += c == '\\' ? '/' : (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c;
        }
        return s;
    }

    std::vector<uint8_t> h_;
    std::function<ReadAt(int)> volume_;
    size_t records_ = 0;
};

} // namespace

std::unique_ptr<Cabinet> openIsCab(std::vector<uint8_t> header, std::function<ReadAt(int volume)> volume)
{
    auto c = std::make_unique<IsCab>();
    if (!c->open(std::move(header), std::move(volume))) return nullptr;
    return c;
}

} // namespace hotd::hotd2
