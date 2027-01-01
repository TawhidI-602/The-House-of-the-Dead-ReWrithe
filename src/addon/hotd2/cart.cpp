// HOTD2 add-on: the NAOMI cartridge reader (cart.h). Port of the prototype's naomi.py.
#include "addon/hotd2/cart.h"

#include "assets/archive.h"
#include "util/file64.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>

namespace hotd::hotd2 {

namespace {

uint16_t le16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }
uint32_t le32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }

std::string hex8(uint32_t v)
{
    char b[16];
    std::snprintf(b, sizeof b, "%08x", v);
    return b;
}

std::string lower(std::string s)
{
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// paths are UTF-8 strings here (C++20: u8string is its own type)
std::filesystem::path fsPath(const std::string& s) { return std::filesystem::path(std::u8string(s.begin(), s.end())); }
std::string utf8(const std::filesystem::path& p)
{
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}
// (a zip entry is labeled "<zip path>: <entry>": the space after the colon is not part of the name)
std::string baseName(const std::string& s)
{
    const std::string n = s.substr(s.find_last_of("/\\:") + 1);
    return !n.empty() && n[0] == ' ' ? n.substr(1) : n;
}

bool readFile(const std::string& path, std::vector<uint8_t>& out)
{
    std::FILE* f = hotd::fopenLong(path);
    if (!f) return false;
    std::error_code ec;
    const auto n = std::filesystem::file_size(fsPath(path), ec);
    bool ok = !ec;
    if (ok) {
        out.resize(size_t(n));
        ok = n == 0 || std::fread(out.data(), 1, out.size(), f) == out.size();
    }
    std::fclose(f);
    return ok;
}

} // namespace

const CartLayout& hotd2Layout()
{
    // MAME naomi.cpp, ROM_START( hotd2 / hotd2o / hotd2e / hotd2p ): rom_board 0xa800000 bytes, ERASEFF
    static const CartLayout L = [] {
        CartLayout l;
        l.programSize = 0x200000;
        l.chipSize = 0x800000;
        l.imageSize = 0xA800000;
        l.programBase = 0x0C020000;
        l.data = {
            {"mpr-21386.ic1", 1, 0x88fb0562},   {"mpr-21387.ic2", 2, 0x5f4dd576},   {"mpr-21388.ic3", 3, 0x3e62fca4},
            {"mpr-21389.ic4", 4, 0x6f73a852},   {"mpr-21390.ic5", 5, 0xc7950445},   {"mpr-21391.ic6", 6, 0x5a812247},
            {"mpr-21392.ic7", 7, 0x17e9414a},   {"mpr-21393.ic8", 8, 0x5d2d8134},   {"mpr-21394.ic9", 9, 0xeacaf26d},
            {"mpr-21395.ic10", 10, 0x1e3686be}, {"mpr-21396.ic11", 11, 0x5ada00a2}, {"mpr-21397.ic12s", 12, 0x9eff6247},
            {"mpr-21398.ic13s", 13, 0x8a80b16a}, {"mpr-21399.ic14s", 14, 0x7ae20daf}, {"mpr-21400.ic15s", 15, 0xfbb8641b},
            {"mpr-21401.ic16s", 16, 0x3881ec23}, {"mpr-21402.ic17s", 17, 0x66bff6e4}, {"mpr-21403.ic18s", 18, 0x8cd2f654},
            {"mpr-21404.ic19s", 19, 0x6cf6e705}, {"mpr-21405.ic20s", 20, 0x495e6265},
        };
        // the USA program's tables (HOTD2RE `descriptors` / `source_palettes`: 194 names at 0xD84F4, counts u16 at
        // 0x10AC2C, descriptor pointers at 0x10A920, palette records at 0x0C1401E8)
        ProgramTables usa;
        usa.texNames = 0xD84F4;
        usa.texCounts = 0x10AC2C;
        usa.texDescPtrs = 0x10A920;
        usa.palettes = 0x0C1401E8 - 0x0C020000;
        usa.texFiles = 194;
        usa.motNames = 0xD8800, usa.motFiles = 18;
        usa.idLists = 0xE4D94, usa.idCounts = 0xE50A0;
        usa.motLists = 0xDFC44, usa.motCounts = 0xDFC94, usa.ticks = 0xDA598;
        usa.attach = 0xE9DA0, usa.attachCount = 81;
        usa.damage = 0xCA564, usa.damageCount = 88;
        usa.skeletons = 0x0CB59DFC, usa.skeletonCount = 64;
        usa.bodyTypes = 0x0CB59DD8, usa.beltTypes = 0x0CBF3DCC, usa.bodyTypeCount = 87;
        usa.beltJoints[0] = 0xEE308, usa.beltJoints[1] = 0xEE470, usa.beltJoints[2] = 0xEE5D8, usa.beltJoints[3] = 0xEE740;
        l.blockOffset = 0x4200000, l.blockSize = 0x400000, l.blockBase = 0x0C800000;
        // The House of the Dead (arcade, MAME `hotd`): program chips
        l.hotd1 = {0xe85ca1a3, 0xcd52b461, 0x42adc32e, 0x1e247cd5, 0xe7a7b6ea, 0x8160b3d9};
        l.programs = {
            {CartSet::Hotd2, "hotd2", "epr-21585.ic22", 0xb23d1a0c, true, usa},
            {CartSet::Hotd2o, "hotd2o", "epr-21385.ic22", 0xdedffe5f, false, {}},
            {CartSet::Hotd2e, "hotd2e", "epr-21805.ic22", 0xcc404674, false, {}},
            {CartSet::Hotd2p, "hotd2p", "hotd2proto.ic22", 0x676318a6, false, {}},
        };
        return l;
    }();
    return L;
}

const char* setName(CartSet s)
{
    switch (s) {
    case CartSet::Hotd2: return "hotd2 (USA)";
    case CartSet::Hotd2o: return "hotd2o";
    case CartSet::Hotd2e: return "hotd2e (export)";
    case CartSet::Hotd2p: return "hotd2p (prototype)";
    default: return "none";
    }
}

bool Cart::offer(const std::string& name, const uint8_t* data, size_t size, std::string& why)
{
    const CartLayout& L = *layout_;
    if (size != L.chipSize && size != L.programSize) {
        why = name + ": not a HOTD2 chip (size " + std::to_string(size) + ")";
        return false;
    }
    const uint32_t crc = hotd::crc32(data, size);
    auto place = [&](uint32_t at) {
        if (image_.empty()) image_.assign(L.imageSize, 0xFF);
        std::memcpy(image_.data() + at, data, size);
    };
    if (size == L.programSize)
        for (const ProgramSpec& p : L.programs)
            if (p.crc == crc) {
                if (!program_ || (p.supported && !program_->supported)) {
                    place(0);
                    place(L.programSize);
                    program_ = &p;
                }
                why = name + ": program of " + setName(p.set) + (p.supported ? "" : " (not supported yet)");
                return true;
            }
    if (size == L.chipSize)
        for (size_t i = 0; i < L.data.size(); ++i)
            if (L.data[i].crc == crc) {
                place(uint32_t(L.data[i].slot) * L.chipSize);
                have_.resize(L.data.size());
                have_[i] = true;
                why = name + ": " + L.data[i].chip;
                return true;
            }
    if (std::count(L.hotd1.begin(), L.hotd1.end(), crc)) hotd1_ = true;
    wrongChip(name, size, crc, true);
    why = name + ": not a HOTD2 chip (CRC " + hex8(crc) + ")";
    return false;
}

// a file named like a HOTD2 chip whose bytes are not it: say so (a bad or other dump), not just "missing"
void Cart::wrongChip(const std::string& entry, uint64_t size, uint32_t crc, bool haveCrc)
{
    const CartLayout& L = *layout_;
    const std::string n = lower(baseName(entry));
    auto say = [&](const char* chip, uint32_t want, uint32_t wantSize) {
        problems_.push_back(std::string(chip) + " is wrong: " +
                            (size != wantSize ? "size " + std::to_string(size) + ", want " + std::to_string(wantSize)
                             : haveCrc       ? "CRC " + hex8(crc) + ", want " + hex8(want)
                                             : "unreadable") +
                            " (a damaged or different dump)");
    };
    for (const ChipSpec& d : L.data)
        if (n == d.chip) say(d.chip, d.crc, L.chipSize);
    for (const ProgramSpec& p : L.programs)
        if (n == p.chip) say(p.chip, p.crc, L.programSize);
}

int Cart::offerPath(const std::string& path, std::vector<std::string>& log)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path p = fsPath(path);
    int n = 0;
    std::string why;
    if (fs::is_directory(p, ec)) {
        std::vector<std::string> files;
        for (const auto& e : fs::directory_iterator(p, ec))
            if (e.is_regular_file(ec)) files.push_back(utf8(e.path()));
        std::sort(files.begin(), files.end());
        for (const std::string& f : files) n += offerPath(f, log);
        return n;
    }
    if (lower(utf8(p.extension())) == ".zip") {
        ZipFile z;
        std::string err;
        if (!z.open(path, err)) {
            log.push_back(err);
            problems_.push_back(baseName(path) + " cannot be read as a zip (truncated or damaged download?): " + err);
            return 0;
        }
        std::vector<uint8_t> buf;
        for (const ZipFile::Entry& e : z.entries()) {
            if (std::count(layout_->hotd1.begin(), layout_->hotd1.end(), e.crc)) hotd1_ = true;
            if (e.size != layout_->chipSize && e.size != layout_->programSize) {
                wrongChip(e.name, e.size, e.crc, true);
                continue;
            }
            if (!z.read(e, buf, err)) {
                log.push_back(err);
                wrongChip(e.name, e.size, e.crc, false);
                continue;
            }
            n += offer(path + ": " + e.name, buf.data(), buf.size(), why);
            log.push_back(why);
        }
        return n;
    }
    const auto size = fs::file_size(p, ec);
    if (ec) return 0;
    if (size != layout_->chipSize && size != layout_->programSize) {
        wrongChip(path, size, 0, false);
        return 0;
    }
    std::vector<uint8_t> buf;
    if (!readFile(path, buf)) {
        log.push_back(path + ": cannot read");
        return 0;
    }
    n += offer(path, buf.data(), buf.size(), why);
    log.push_back(why);
    return n;
}

bool Cart::finish(std::string& err)
{
    const CartLayout& L = *layout_;
    ready_ = false;
    err.clear();
    have_.resize(L.data.size());
    auto add = [&](const std::string& t) { err += (err.empty() ? "" : "; ") + t; };
    const bool anyData = std::count(have_.begin(), have_.end(), true) != 0;
    if (hotd1_ && !anyData && !program_) {
        add(std::string("This is The House of the Dead (the first game), not The House of the Dead 2: add your ") + L.programs[0].id +
            " set");
        return false;
    }
    for (const std::string& p : problems_) {
        // (a chip that is wrong in one file but right in another is fine)
        bool have = false;
        for (size_t i = 0; i < L.data.size(); ++i) have = have || (have_[i] && p.rfind(std::string(L.data[i].chip) + " ", 0) == 0);
        if (!have && !(program_ && p.rfind(std::string(program_->chip) + " ", 0) == 0)) add(p);
    }
    std::string missing;
    int nMissing = 0;
    for (size_t i = 0; i < L.data.size(); ++i)
        if (!have_[i]) {
            ++nMissing;
            missing += std::string(missing.empty() ? "" : ", ") + L.data[i].chip + " (CRC " + hex8(L.data[i].crc) + ")";
        }
    if (nMissing && nMissing == int(L.data.size()) && !program_)
        add("no HOTD2 chips found: add your MAME hotd2.zip");
    else {
        if (nMissing) add(std::to_string(nMissing) + " files are missing: " + missing);
        if (!program_)
            add(std::string("no program chip (") + L.programs[0].chip + ", CRC " + hex8(L.programs[0].crc) + ")");
        else if (!program_->supported)
            add(std::string("the set is ") + setName(program_->set) + ": not supported yet (drop the " + L.programs[0].id + " set's " +
                L.programs[0].chip + ")");
    }
    ready_ = err.empty();
    return ready_;
}

bool Cart::volume(uint32_t base, Volume& out, std::string& err) const
{
    out.clear();
    const size_t N = image_.size();
    auto in = [&](uint64_t off, uint64_t len) { return off + len <= N; };
    if (!in(uint64_t(base) + 0x8000, 0x800) || std::memcmp(&image_[base + 0x8001], "CD001", 5) != 0) {
        err = "no ISO9660 volume at " + hex8(base);
        return false;
    }
    const uint8_t* pvd = &image_[base + 0x8000];
    const uint64_t extent = uint64_t(le32(pvd + 158)) * 2048, size = le32(pvd + 166);
    struct Rec {
        std::string name;
        uint64_t off, size;
    };
    std::vector<Rec> recs;
    for (uint64_t at = extent; at < extent + size;) {
        if (!in(base + at, 1)) break;
        const uint8_t n = image_[size_t(base + at)];
        if (!n) {
            at = (at / 2048 + 1) * 2048;
            continue;
        }
        if (!in(base + at, n) || n < 34) {
            err = "broken directory record at " + hex8(uint32_t(base + at));
            return false;
        }
        const uint8_t* r = &image_[size_t(base + at)];
        const size_t nl = r[32];
        if (33 + nl > n) {
            err = "broken directory record at " + hex8(uint32_t(base + at));
            return false;
        }
        std::string name(reinterpret_cast<const char*>(r + 33), nl);
        at += n;
        if (name == std::string(1, '\0') || name == std::string(1, '\1')) continue;
        recs.push_back({name, uint64_t(le32(r + 2)) * 2048, le32(r + 10)});
    }
    std::map<std::string, std::string> trans;   // ISO name -> long name
    for (const Rec& r : recs) {
        if (r.name.rfind("TRANS.TBL", 0) != 0 || !in(base + r.off, r.size)) continue;
        const char* t = reinterpret_cast<const char*>(&image_[size_t(base + r.off)]);
        const std::string text(t, size_t(r.size));
        size_t pos = 0;
        while (pos < text.size()) {
            size_t e = text.find_first_of("\r\n", pos);
            if (e == std::string::npos) e = text.size();
            const std::string line = text.substr(pos, e - pos);
            pos = e + 1;
            // "F <iso name> <long name>" (re.match(r'F (\S+)\s+(\S+)'))
            if (line.size() < 3 || line[0] != 'F' || line[1] != ' ') continue;
            size_t a = 2, b = a;
            while (b < line.size() && !std::isspace(static_cast<unsigned char>(line[b]))) ++b;
            if (b == a) continue;
            size_t c = b;
            while (c < line.size() && std::isspace(static_cast<unsigned char>(line[c]))) ++c;
            if (c == b) continue;
            size_t d = c;
            while (d < line.size() && !std::isspace(static_cast<unsigned char>(line[d]))) ++d;
            if (d == c) continue;
            trans[line.substr(a, b - a)] = line.substr(c, d - c);
        }
    }
    for (const Rec& r : recs) {
        if (r.name.rfind("TRANS.TBL", 0) == 0) continue;
        if (!in(base + r.off, r.size)) {
            err = r.name + ": outside the cartridge";
            return false;
        }
        auto t = trans.find(r.name);
        const std::string name = t != trans.end() ? t->second : lower(r.name.substr(0, r.name.find(';')));
        out[name] = {uint32_t(base + r.off), uint32_t(r.size)};
    }
    return true;
}

std::vector<uint32_t> Cart::findVolumes() const
{
    std::vector<uint32_t> v;
    if (image_.size() < 0x8800) return v;
    for (size_t b = 0; b < image_.size() - 0x8800; b += 0x100000)
        if (std::memcmp(&image_[b + 0x8001], "CD001", 5) == 0) v.push_back(uint32_t(b));
    return v;
}

std::map<std::string, std::vector<TexDesc>> Cart::textureDescriptors() const
{
    std::map<std::string, std::vector<TexDesc>> banks;
    if (!program_ || !program_->supported) return banks;
    const ProgramTables& T = program_->tables;
    const uint32_t P = layout_->programSize, base = layout_->programBase;
    const uint8_t* prog = image_.data();
    auto ok = [&](uint64_t off, uint64_t n) { return off + n <= P; };
    for (int i = 0; i < T.texFiles; ++i) {
        if (!ok(T.texNames + 4ull * i, 4) || !ok(T.texCounts + (i + 1) * 2ull, 2) || !ok(T.texDescPtrs + (i + 1) * 4ull, 4)) break;
        const uint32_t np = le32(prog + T.texNames + 4 * i) - base;
        if (!ok(np, 1)) continue;
        const uint8_t* end = static_cast<const uint8_t*>(std::memchr(prog + np, 0, P - np));
        if (!end) continue;
        const std::string name(reinterpret_cast<const char*>(prog + np), size_t(end - (prog + np)));
        const uint16_t count = le16(prog + T.texCounts + (i + 1) * 2);
        const uint32_t at = le32(prog + T.texDescPtrs + (i + 1) * 4) - base;
        if (!count || !ok(at, 16ull * count)) continue;
        if (banks.count(name)) continue;   // (the first listing wins)
        std::vector<TexDesc>& ds = banks[name];
        for (int j = 0; j < count; ++j) {
            const uint8_t* d = prog + at + 16 * j;
            ds.push_back({le16(d), le16(d + 2), le32(d + 4), le32(d + 8), le32(d + 12)});
        }
    }
    return banks;
}

std::vector<std::vector<uint16_t>> Cart::palettes() const
{
    std::vector<std::vector<uint16_t>> out(2);
    if (!program_ || !program_->supported) return out;
    const uint32_t P = layout_->programSize, base = layout_->programBase;
    const uint8_t* prog = image_.data();
    for (int k = 0; k < 2; ++k) {
        const uint32_t r = program_->tables.palettes + 12 * k;
        if (uint64_t(r) + 12 > P) break;
        const uint32_t ptr = le32(prog + r + 4) - base, cnt = le32(prog + r + 8);
        if (uint64_t(ptr) + 2ull * cnt > P) continue;
        for (uint32_t c = 0; c < cnt; ++c) out[size_t(k)].push_back(le16(prog + ptr + 2 * c));
    }
    return out;
}

} // namespace hotd::hotd2
