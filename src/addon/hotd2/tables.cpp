// HOTD2 add-on: the program's tables (tables.h). Port of the step 2a research reader.
#include "addon/hotd2/tables.h"

#include <cstring>

namespace hotd::hotd2 {

namespace {
uint32_t le32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
int le16s(const uint8_t* p) { return int16_t(uint16_t(p[0] | p[1] << 8)); }
} // namespace

Tables::Tables(const Cart& cart)
{
    const CartLayout& L = cart.layout();
    image_ = cart.image().data();
    imageSize_ = cart.image().size();
    if (cart.program() && cart.program()->supported && imageSize_ >= L.programSize) {
        t_ = cart.program()->tables;
        programSize_ = L.programSize;
    }
    programBase_ = L.programBase;
    if (uint64_t(L.blockOffset) + L.blockSize <= imageSize_) {
        blockOffset_ = L.blockOffset;
        blockSize_ = L.blockSize;
        blockBase_ = L.blockBase;
    }
}

const uint8_t* Tables::prog(uint64_t off, uint64_t n) const
{
    return off <= programSize_ && n <= programSize_ - off && programSize_ ? image_ + off : nullptr;
}

bool Tables::pointer(uint64_t off, uint64_t& target) const
{
    const uint8_t* p = prog(off, 4);
    if (!p || le32(p) < programBase_ || le32(p) - programBase_ >= programSize_) return false;
    target = le32(p) - programBase_;
    return true;
}

std::vector<std::string> Tables::names(uint32_t table, int n) const
{
    std::vector<std::string> out(size_t(n > 0 ? n : 0));
    for (int i = 0; i < n; ++i) {
        uint64_t at;
        if (!pointer(table + 4ull * i, at)) continue;
        std::string s;
        while (const uint8_t* c = prog(at + s.size(), 1)) {
            if (!*c || s.size() > 64) break;
            s += char(*c);
        }
        // a plain file name only: it becomes a path
        if (s.size() <= 64 && s.find_first_of("/\\:") == std::string::npos && s.find("..") == std::string::npos) out[size_t(i)] = s;
    }
    return out;
}

std::vector<std::string> Tables::polNames() const { return names(t_.texNames, t_.texFiles); }
std::vector<std::string> Tables::motNames() const { return names(t_.motNames, t_.motFiles); }

std::vector<int> Tables::list(uint32_t lists, uint32_t counts, int n, int files) const
{
    std::vector<int> out;
    if (n < 1 || n > files) return out;
    const uint8_t* c = prog(counts + 2ull * n, 2);
    if (!c) return out;
    const int count = le16s(c);
    uint64_t at;
    if (count <= 0 || !pointer(lists + 4ull * n, at)) return out;
    const uint8_t* p = prog(at, 2ull * count);
    if (!p) return out;
    for (int i = 0; i < count; ++i) out.push_back(le16s(p + 2 * i));
    return out;
}

std::vector<int> Tables::modelIdsOfFile(int n) const { return list(t_.idLists, t_.idCounts, n, t_.texFiles); }
std::vector<int> Tables::motionIdsOfFile(int n) const { return list(t_.motLists, t_.motCounts, n, t_.motFiles); }

std::map<int, FilePart> Tables::models() const
{
    std::map<int, FilePart> out;
    const std::vector<std::string> names = polNames();
    for (size_t n = 0; n < names.size(); ++n) {
        const std::vector<int> ids = modelIdsOfFile(int(n) + 1);
        for (size_t i = 0; i < ids.size(); ++i)
            if (ids[i] > 0) out.emplace(ids[i], FilePart{names[n], int(i)});   // (the first file listing an id)
    }
    return out;
}

std::map<int, FilePart> Tables::motions() const
{
    std::map<int, FilePart> out;
    const std::vector<std::string> names = motNames();
    for (size_t n = 0; n < names.size(); ++n) {
        const std::vector<int> ids = motionIdsOfFile(int(n) + 1);
        for (size_t i = 0; i < ids.size(); ++i)
            if (ids[i] >= 0) out[ids[i]] = FilePart{names[n], int(i)};
    }
    return out;
}

int Tables::ticks(int motionId) const
{
    if (motionId < 0 || motionId > 0x7FFF) return 0;
    const uint8_t* p = prog(t_.ticks + 2ull * motionId, 2);
    return p ? le16s(p) : 0;
}

std::vector<Attachment> Tables::attachments() const
{
    std::vector<Attachment> out;
    for (int i = 0; i < t_.attachCount; ++i) {
        uint64_t at;
        const uint8_t* r;
        if (!pointer(t_.attach + 4ull * i, at) || !(r = prog(at, 8))) return {};
        out.push_back({le16s(r + 4), le16s(r)});
    }
    return out;
}

std::vector<DamageBlock> Tables::damage() const
{
    std::vector<DamageBlock> out;
    for (int i = 0; i < t_.damageCount; ++i) {
        uint64_t at;
        const uint8_t* r;
        if (!pointer(t_.damage + 4ull * i, at) || !(r = prog(at, 16 * 6 * 2))) return {};
        DamageBlock b;
        for (int n = 0; n < 16; ++n)
            for (int s = 0; s < 6; ++s) b[size_t(n)][size_t(s)] = int16_t(le16s(r + 2 * (6 * n + s)));
        out.push_back(b);
    }
    return out;
}

FlatView Tables::block() const { return FlatView(image_ + blockOffset_, blockSize_, blockBase_); }

std::vector<uint64_t> Tables::typedRoots() const
{
    std::vector<uint64_t> out;
    const FlatView v = block();
    for (int i = 0; i < t_.skeletonCount; ++i) {
        const uint8_t* p = v.at(t_.skeletons + 4ull * i, 4);
        if (!p) return {};
        out.push_back(le32(p));
    }
    return out;
}

std::vector<uint64_t> Tables::bodyTypeRoots() const
{
    std::vector<uint64_t> out;
    const FlatView v = block();
    for (int i = 0; i < t_.bodyTypeCount; ++i) {
        const uint8_t* p = v.at(t_.bodyTypes + 4ull * i, 4);
        if (!p) return {};
        out.push_back(le32(p));
    }
    return out;
}

} // namespace hotd::hotd2
