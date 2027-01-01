// HOTD2 add-on: Hod2.exe view (pe_view.h).
#include "addon/hotd2/pe_view.h"

#include "util/file64.h"

#include <cstdio>
#include <cstring>

namespace hotd::hotd2 {

namespace {
uint32_t le32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
uint16_t le16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }
} // namespace

bool PeView::load(const std::string& path, std::string& err)
{
    std::FILE* f = hotd::fopenLong(path);
    if (!f) {
        err = path + ": cannot open";
        return false;
    }
    std::vector<uint8_t> b;
    uint8_t buf[65536];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) b.insert(b.end(), buf, buf + n);
    std::fclose(f);
    if (!parse(std::move(b), err)) {
        err = path + ": " + err;
        return false;
    }
    return true;
}

bool PeView::parse(std::vector<uint8_t> blob, std::string& err)
{
    blob_ = std::move(blob);
    sections_.clear();
    const size_t N = blob_.size();
    if (N < 0x40 || blob_[0] != 'M' || blob_[1] != 'Z') {
        err = "not a PE file";
        return false;
    }
    const uint32_t pe = le32(&blob_[0x3C]);
    if (uint64_t(pe) + 24 + 56 > N || std::memcmp(&blob_[pe], "PE\0\0", 4) != 0) {
        err = "not a PE file";
        return false;
    }
    base_ = le32(&blob_[pe + 52]);
    const uint16_t count = le16(&blob_[pe + 6]), opt = le16(&blob_[pe + 20]);
    for (uint32_t i = 0; i < count; ++i) {
        const uint64_t s = uint64_t(pe) + 24 + opt + 40ull * i;
        if (s + 40 > N) {
            err = "broken section table";
            return false;
        }
        const uint8_t* p = &blob_[size_t(s)];
        Section sec;
        sec.name.assign(reinterpret_cast<const char*>(p), strnlen(reinterpret_cast<const char*>(p), 8));
        sec.vsize = le32(p + 8), sec.va = le32(p + 12), sec.rsize = le32(p + 16), sec.roff = le32(p + 20);
        sections_.push_back(sec);
    }
    return true;
}

std::optional<uint64_t> PeView::off(uint64_t va) const
{
    if (va < base_) return std::nullopt;
    const uint64_t rva = va - base_;
    for (const Section& s : sections_)
        if (s.va <= rva && rva < uint64_t(s.va) + std::max(s.vsize, s.rsize)) {
            if (rva - s.va >= s.rsize) return std::nullopt;   // bss
            return rva - s.va + s.roff;
        }
    return std::nullopt;
}

const uint8_t* PeView::at(uint64_t va, size_t n) const
{
    const auto o = off(va);
    return o && *o + n <= blob_.size() ? blob_.data() + *o : nullptr;
}

uint32_t PeView::u32(uint64_t va) const
{
    const uint8_t* p = at(va, 4);
    return p ? le32(p) : 0;
}
int16_t PeView::s16(uint64_t va) const
{
    const uint8_t* p = at(va, 2);
    return p ? int16_t(le16(p)) : 0;
}
uint16_t PeView::u16(uint64_t va) const
{
    const uint8_t* p = at(va, 2);
    return p ? le16(p) : 0;
}

std::string PeView::cstr(uint64_t va) const
{
    const auto o = off(va);
    if (!o || *o >= blob_.size()) return {};
    const char* s = reinterpret_cast<const char*>(blob_.data() + *o);
    return std::string(s, strnlen(s, blob_.size() - size_t(*o)));
}

std::string PeView::nameAt(uint64_t table, int n) const
{
    const uint32_t p = u32(table + 4 * uint64_t(n));
    if (!p || !off(p)) return {};
    const std::string s = cstr(p);
    const size_t L = s.size();
    return L >= 4 && (s.compare(L - 4, 4, ".bin") == 0 || s.compare(L - 4, 4, ".BIN") == 0) ? s : std::string();
}

} // namespace hotd::hotd2
