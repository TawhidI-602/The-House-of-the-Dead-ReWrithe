// HOTD1 prototype add-on: finding the chips and building the regions (source.h). Our own code.
#include "addon/hotdp/source.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>

namespace hotd::hotdp {

namespace {

namespace fs = std::filesystem;

std::string lower(std::string s)
{
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return s;
}
std::string baseName(const std::string& s)
{
    const size_t at = s.find_last_of("/\\");
    return at == std::string::npos ? s : s.substr(at + 1);
}
std::string utf8(const fs::path& p)
{
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}
fs::path fromUtf8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
bool isZip(const std::string& name) { return lower(name).ends_with(".zip"); }

} // namespace

const Layout& hotdpLayout()
{
    constexpr uint32_t K = 1024, M = 1024 * K;
    static const Layout l{{
        {"prg0.15", 512 * K, 0x548ed10a},  {"prg1.16", 512 * K, 0xf43bb51f},  {"sndpgm0.31", 512 * K, 0x30accd2e},
        {"copro0.29", 2 * M, 0xfc2380f5},  {"copro1.30", 2 * M, 0xe6ae8f3c},
        {"dat0.11", 4 * M, 0x8d40fc82},    {"dat1.12", 4 * M, 0x63e04c15},    {"dat2.9", 4 * M, 0x2aa9e4b9},
        {"dat3.10", 4 * M, 0x356d348b},    {"dat4.7", 4 * M, 0x7ec403f6},     {"dat5.8", 4 * M, 0x592fac50},
        {"sound1.32", 2 * M, 0xe0a8dd56},  {"sound2.33", 2 * M, 0xa517834f},  {"sound3.34", 2 * M, 0xf0c529bb},
        {"sound4.35", 2 * M, 0x3ad48d53},
        {"tex0.25", 4 * M, 0xfb10366a},    {"tex1.27", 4 * M, 0x86ef3ee4, 0xeea00bdf},
        {"tex2.26", 4 * M, 0x84ec2923},    {"tex3.28", 4 * M, 0x9a61d7e8},
        {"tgp0.17", 4 * M, 0xb458ec9b},    {"tgp1.21", 4 * M, 0x4b250500},    {"tgp2.18", 4 * M, 0x17f68d25},
        {"tgp3.22", 4 * M, 0xcaff1d48},    {"tgp4.19", 4 * M, 0x8854f204},    {"tgp5.23", 4 * M, 0x29f311f3},
    }};
    return l;
}

bool Source::offer(const std::string& name, const std::vector<uint8_t>& bytes)
{
    uint32_t crc = 0;
    bool hashed = false;
    for (size_t i = 0; i < layout_->chips.size(); ++i) {
        const ChipSpec& c = layout_->chips[i];
        if (bytes.size() != c.size) continue;
        if (!hashed) crc = hotd::crc32(bytes.data(), bytes.size()), hashed = true;
        if (crc == c.crc || (c.altCrc && crc == c.altCrc)) {
            data_[i] = bytes;
            return true;
        }
    }
    for (const ChipSpec& c : layout_->chips)
        if (lower(baseName(name)) == c.chip) {
            char s[96];
            std::snprintf(s, sizeof s, " is not the prototype's chip (size %zu, CRC %08x)", bytes.size(),
                          unsigned(hashed ? crc : hotd::crc32(bytes.data(), bytes.size())));
            problems_.push_back(std::string(c.chip) + s);
        }
    return false;
}

void Source::offerZip(const ZipFile& zip, int depth)
{
    uint32_t largest = 0;
    for (const ChipSpec& c : layout_->chips) largest = std::max(largest, c.size);
    std::vector<uint8_t> bytes;
    std::string err;
    for (const ZipFile::Entry& e : zip.entries()) {
        const bool inner = isZip(e.name);
        const bool chip = std::any_of(layout_->chips.begin(), layout_->chips.end(),
                                      [&](const ChipSpec& c) { return e.size == c.size || lower(baseName(e.name)) == c.chip; });
        // (nothing else is unpacked; a zip holding the whole set is under 200 MB)
        if (!(inner ? depth < 3 && e.size <= 200u * 1024 * 1024 : chip && e.size <= largest)) continue;
        if (!zip.read(e, bytes, err)) {
            problems_.push_back(err);
            continue;
        }
        if (inner) {
            ZipFile z;
            if (z.openBytes(std::make_shared<const std::vector<uint8_t>>(std::move(bytes)), e.name, err))
                offerZip(z, depth + 1);
            else
                problems_.push_back(err);
        } else
            offer(e.name, bytes);
    }
}

void Source::offerPath(const std::string& path)
{
    std::error_code ec;
    const fs::path p = fromUtf8(path);
    if (fs::is_directory(p, ec)) {
        std::vector<std::string> files;
        for (const auto& e : fs::directory_iterator(p, ec))
            if (e.is_regular_file(ec)) files.push_back(utf8(e.path()));
        std::sort(files.begin(), files.end());
        for (const std::string& f : files) offerPath(f);
        return;
    }
    if (isZip(path)) {
        ZipFile z;
        std::string err;
        if (z.open(path, err))
            offerZip(z, 1);
        else
            problems_.push_back(baseName(path) + " cannot be read as a zip: " + err);
        return;
    }
    const uint64_t size = fs::file_size(p, ec);
    if (ec) return;
    if (std::none_of(layout_->chips.begin(), layout_->chips.end(),
                     [&](const ChipSpec& c) { return size == c.size || lower(baseName(path)) == c.chip; }) ||
        size > 16u * 1024 * 1024)
        return;
    std::ifstream in(p, std::ios::binary);
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    if (in.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(size)))
        offer(path, bytes);
    else
        problems_.push_back(path + ": cannot read");
}

std::vector<std::string> Source::missingChips() const
{
    std::vector<std::string> out;
    for (size_t i = 0; i < data_.size(); ++i)
        if (data_[i].empty()) out.push_back(layout_->chips[i].chip);
    return out;
}

bool Source::finish(std::string& err) const
{
    err.clear();
    std::string missing;
    for (size_t i = 0; i < data_.size(); ++i) {
        if (!data_[i].empty()) continue;
        char s[64];
        std::snprintf(s, sizeof s, "%s (CRC %08x)", layout_->chips[i].chip, unsigned(layout_->chips[i].crc));
        missing += (missing.empty() ? "" : ", ") + std::string(s);
    }
    if (missing.empty()) return true;
    for (const std::string& p : problems_) err += p + "; ";
    err += "Missing: " + missing;
    return false;
}

Regions Source::regions() const
{
    auto chip = [&](const char* name) -> const std::vector<uint8_t>& {
        static const std::vector<uint8_t> none;
        for (size_t i = 0; i < data_.size(); ++i)
            if (std::string(layout_->chips[i].chip) == name) return data_[i];
        return none;
    };
    auto pair = [&](std::vector<uint8_t>& out, const char* even, const char* odd) {
        const std::vector<uint8_t>& a = chip(even);
        const std::vector<uint8_t>& b = chip(odd);
        const size_t n = std::min(a.size(), b.size()) & ~size_t(1);
        for (size_t i = 0; i < n; i += 2) out.insert(out.end(), {a[i], a[i + 1], b[i], b[i + 1]});
    };
    Regions r;
    pair(r.maincpu, "prg0.15", "prg1.16");
    pair(r.main_data, "dat0.11", "dat1.12");
    pair(r.main_data, "dat2.9", "dat3.10");
    pair(r.main_data, "dat4.7", "dat5.8");
    pair(r.copro, "copro0.29", "copro1.30");
    pair(r.polygons, "tgp0.17", "tgp1.21");
    pair(r.polygons, "tgp2.18", "tgp3.22");
    pair(r.polygons, "tgp4.19", "tgp5.23");
    pair(r.textures, "tex1.27", "tex0.25");
    pair(r.textures, "tex3.28", "tex2.26");
    for (const char* n : {"sound1.32", "sound2.33", "sound3.34", "sound4.35"}) {
        const std::vector<uint8_t>& s = chip(n);
        for (size_t i = 0; i + 1 < s.size(); i += 2) r.samples.insert(r.samples.end(), {s[i + 1], s[i]});
    }
    return r;
}

} // namespace hotd::hotdp
