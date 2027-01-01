// The HOTD2 add-on's PC version from a CD image and its installers' cabinets (addon/hotd2/pc_disc.h, cabinet.h): made-up
// cabinets and images only.
#include "check.h"

#include "addon/hotd2/cabinet.h"
#include "addon/hotd2/pc_disc.h"
#include "addon/hotd2/pc_source.h"
#include "assets/archive.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>

using namespace hotd::hotd2;
namespace fs = std::filesystem;

namespace {

using Bytes = std::vector<uint8_t>;

void put(const fs::path& p, const Bytes& d)
{
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size()));
}
std::string text(const fs::path& p)
{
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}
void le(Bytes& o, uint64_t v, int n)
{
    for (int i = 0; i < n; ++i) o.push_back(uint8_t(v >> (8 * i)));
}
void set(Bytes& o, size_t at, uint64_t v, int n)
{
    if (o.size() < at + size_t(n)) o.resize(at + size_t(n));
    for (int i = 0; i < n; ++i) o[at + size_t(i)] = uint8_t(v >> (8 * i));
}
Bytes some(size_t n, int seed)
{
    Bytes b(n);
    for (size_t i = 0; i < n; ++i) b[i] = uint8_t((i * 37 + size_t(seed)) % 251);
    return b;
}
ReadAt inMemory(const Bytes& b)
{
    return [&b](uint64_t off, uint8_t* out, size_t n) {
        if (off > b.size() || n > b.size() - off) return false;
        std::memcpy(out, b.data() + off, n);
        return true;
    };
}

// one deflate block with the fixed codes: `literals`, then (length > 0) a copy of `length` (3..10) from `back` (1..4)
Bytes fixedBlock(const Bytes& literals, int length, int back)
{
    Bytes out;
    uint32_t buf = 0;
    int count = 0;
    auto bit = [&](uint32_t b) {
        buf |= b << count;
        if (++count == 8) out.push_back(uint8_t(buf)), buf = 0, count = 0;
    };
    auto code = [&](uint32_t c, int n) {   // Huffman codes go most significant bit first
        for (int i = n - 1; i >= 0; --i) bit((c >> i) & 1);
    };
    bit(1), bit(1), bit(0);
    for (uint8_t c : literals) {
        if (c < 144) code(0x30u + c, 8);
        else code(0x190u + c - 144u, 9);
    }
    if (length) code(uint32_t(length - 2), 7), code(uint32_t(back - 1), 5);
    code(0, 7);
    if (count) out.push_back(uint8_t(buf));
    return out;
}
Bytes storedBlock(const Bytes& d)
{
    Bytes out{1};
    le(out, d.size(), 2), le(out, ~d.size() & 0xFFFF, 2);
    out.insert(out.end(), d.begin(), d.end());
    return out;
}

struct Named {
    std::string name;
    Bytes data;
};

// a Microsoft cabinet of one folder; MSZIP: a second block that copies from the first one
Bytes msCab(const std::vector<Named>& files, bool zipped, size_t firstBlock)
{
    Bytes whole;
    for (const Named& f : files) whole.insert(whole.end(), f.data.begin(), f.data.end());
    std::vector<std::pair<Bytes, size_t>> blocks;   // packed, unpacked size
    for (size_t at = 0; at < whole.size();) {
        const size_t n = std::min(at ? whole.size() - at : firstBlock, whole.size() - at);
        Bytes part(whole.begin() + std::ptrdiff_t(at), whole.begin() + std::ptrdiff_t(at + n));
        if (zipped) {
            Bytes packed{'C', 'K'};
            // the bytes that repeat the history are sent as a copy of it
            const bool copies = at >= 4 && n >= 4 && std::equal(part.begin(), part.begin() + 4, whole.begin() + std::ptrdiff_t(at - 4));
            const Bytes block = copies ? fixedBlock({}, 4, 4) : storedBlock(part);
            packed.insert(packed.end(), block.begin(), block.end());
            blocks.push_back({packed, copies ? 4 : n});
            at += copies ? 4 : n;
        } else {
            blocks.push_back({part, n});
            at += n;
        }
    }
    Bytes items;
    size_t off = 0;
    for (const Named& f : files) {
        le(items, f.data.size(), 4), le(items, off, 4), le(items, 0, 2), le(items, 0, 4), le(items, 0, 2);
        items.insert(items.end(), f.name.begin(), f.name.end());
        items.push_back(0);
        off += f.data.size();
    }
    Bytes cab{'M', 'S', 'C', 'F'};
    const size_t filesAt = 36 + 8, dataAt = filesAt + items.size();
    le(cab, 0, 4), le(cab, 0, 4), le(cab, 0, 4), le(cab, filesAt, 4), le(cab, 0, 4), le(cab, 0x0103, 2);
    le(cab, 1, 2), le(cab, files.size(), 2), le(cab, 0, 2), le(cab, 0, 2), le(cab, 0, 2);
    le(cab, dataAt, 4), le(cab, blocks.size(), 2), le(cab, zipped ? 1 : 0, 2);
    cab.insert(cab.end(), items.begin(), items.end());
    for (const auto& [packed, plain] : blocks) {
        le(cab, 0, 4), le(cab, packed.size(), 2), le(cab, plain, 2);
        cab.insert(cab.end(), packed.begin(), packed.end());
    }
    return cab;
}

// an InstallShield 6 header and its volume 1: files in a folder, each packed as two chunks
std::pair<Bytes, Bytes> isCab(const std::string& folder, const std::vector<Named>& files)
{
    const size_t cab = 0x200, table = cab + 0x100, records = 0x400;   // records: from the table
    Bytes h, volume(16, 0);
    set(h, 0, 0x28635349, 4), set(h, 4, 0x0100600c, 4), set(h, 12, cab, 4);
    set(h, cab + 0x0C, table - cab, 4), set(h, cab + 0x1C, 1, 4), set(h, cab + 0x28, files.size(), 4), set(h, cab + 0x2C, records, 4);
    size_t names = 0x40;   // from the table
    auto name = [&](const std::string& s) {
        const size_t at = names;
        for (char c : s) set(h, table + names++, uint8_t(c), 1);
        set(h, table + names++, 0, 1);
        return at;
    };
    set(h, table, name(folder), 4);
    for (size_t i = 0; i < files.size(); ++i) {
        const Bytes& d = files[i].data;
        const size_t r = table + records + i * 0x57, at = volume.size();
        for (size_t from = 0; from < d.size(); from += d.size() / 2 + 1) {
            const Bytes part(d.begin() + std::ptrdiff_t(from), d.begin() + std::ptrdiff_t(std::min(d.size(), from + d.size() / 2 + 1)));
            const Bytes block = storedBlock(part);
            le(volume, block.size(), 2);
            volume.insert(volume.end(), block.begin(), block.end());
        }
        set(h, r, 4, 2), set(h, r + 2, d.size(), 8), set(h, r + 10, volume.size() - at, 8), set(h, r + 18, at, 8);
        set(h, r + 0x3A, name(files[i].name), 4), set(h, r + 0x3E, 0, 2), set(h, r + 0x55, 1, 2);
        set(h, r + 0x56, 0, 1);
    }
    return {h, volume};
}

// an ISO 9660 image (2048-byte sectors) with these files in its root
Bytes iso(const std::vector<Named>& files)
{
    Bytes img(19 * 2048, 0);
    img[16 * 2048] = 1;
    std::memcpy(&img[16 * 2048 + 1], "CD001", 5);
    auto record = [](Bytes& o, const std::string& name, uint32_t lba, uint32_t size, int flags) {
        const size_t len = (33 + name.size() + 1) & ~size_t(1), at = o.size();
        o.resize(at + len, 0);
        o[at] = uint8_t(len), o[at + 25] = uint8_t(flags), o[at + 32] = uint8_t(name.size());
        set(o, at + 2, lba, 4), set(o, at + 10, size, 4);
        std::memcpy(&o[at + 33], name.data(), name.size());
    };
    Bytes root;
    uint32_t lba = 19;
    for (const Named& f : files) {
        record(root, f.name, lba, uint32_t(f.data.size()), 0);
        const size_t at = img.size();
        img.resize(at + (f.data.size() + 2047) / 2048 * 2048, 0);
        std::copy(f.data.begin(), f.data.end(), img.begin() + std::ptrdiff_t(at));
        lba += uint32_t((f.data.size() + 2047) / 2048);
    }
    std::copy(root.begin(), root.end(), img.begin() + 18 * 2048);
    set(img, 16 * 2048 + 156, 34, 1), set(img, 16 * 2048 + 158, 18, 4), set(img, 16 * 2048 + 166, 2048, 4);
    return img;
}

} // namespace

TEST(hotd2, pc_disc_microsoft_cabinet)
{
    Bytes first = some(40, 1), second = some(9, 2);
    std::copy(first.end() - 4, first.end(), second.begin());   // (repeats what came before: a copy across blocks)
    for (bool zipped : {false, true}) {
        const Bytes cab = msCab({{"F1_Tex.BIN", first}, {"F2_b.bin", second}}, zipped, first.size());
        const std::unique_ptr<Cabinet> c = openMsCab(inMemory(cab));
        CHECK(c && c->names() == std::vector<std::string>({"f1_tex.bin", "f2_b.bin"}));
        if (!c) continue;
        CHECK(c->read(0) == std::optional<Bytes>(first));
        CHECK(c->read(1) == std::optional<Bytes>(second));
        Bytes cut(cab.begin(), cab.end() - 3);
        const std::unique_ptr<Cabinet> broken = openMsCab(inMemory(cut));
        CHECK(broken && !broken->read(1));
    }
    CHECK(!openMsCab(inMemory(first)));
}

TEST(hotd2, pc_disc_installshield_cabinet)
{
    const Bytes data = some(501, 3);
    const auto [header, volume] = isCab("Game\\Tex", {{"Scr.bin", data}});
    const std::unique_ptr<Cabinet> c = openIsCab(header, [&volume](int n) { return n == 1 ? inMemory(volume) : ReadAt(); });
    CHECK(c && c->names() == std::vector<std::string>({"game/tex/scr.bin"}));
    CHECK(c && c->read(0) == std::optional<Bytes>(data));
    const std::unique_ptr<Cabinet> gone = openIsCab(header, [](int) { return ReadAt(); });
    CHECK(gone && !gone->read(0));
}

TEST(hotd2, pc_version_from_a_cd_image)
{
    const fs::path d(hotd::test::tempDir("h2disc"));
    fs::remove_all(d);
    const Bytes program = some(3000, 4), tex = some(700, 5);
    const auto [header, volume] = isCab("tex", {{"scr.bin", tex}});
    put(d / "ms.iso", iso({{"HOD2.EXE", program}, {"DATA.CAB", msCab({{"F12_scr.bin", tex}}, true, 300)}}));
    put(d / "is.iso", iso({{"HOD2.EXE", program}, {"DATA1.HDR", header}, {"DATA1.CAB", volume}}));
    for (const char* name : {"ms.iso", "is.iso"}) {
        PcSource pc;
        std::string err;
        CHECK_MSG(pc.open(text(d / name), err), err);
        CHECK(pc.read("Hod2.exe") == std::optional<Bytes>(program));
        CHECK(pc.read("tex/scr.bin") == std::optional<Bytes>(tex));
        CHECK(!pc.read("tex/none.bin"));
    }
    // two different files of one name in a cabinet that does not say folders: neither is taken
    put(d / "two.iso", iso({{"HOD2.EXE", program}, {"DATA.CAB", msCab({{"F1_common.bin", tex}, {"F2_common.bin", program}}, false, 90000)}}));
    PcSource two;
    std::string err;
    CHECK(two.open(text(d / "two.iso"), err) && !two.read("tex/common.bin"));
    // ... but one whose content is named is picked out of the two
    put(d / "named.iso", iso({{"HOD2.EXE", program}, {"DATA.CAB", msCab({{"F1_common.bin", tex}, {"F2_common.bin", program}}, false, 90000)}}));
    PcDisc disc;
    CHECK(disc.open(text(d / "named.iso"), err));
    CHECK(disc.read("tex/common.bin", {hotd::crc32(program.data(), program.size())}) == std::optional<Bytes>(program));
    CHECK(!disc.read("tex/common.bin", {0u}));
    put(d / "other.iso", iso({{"HOTD.EXE", program}}));
    CHECK(!two.open(text(d / "other.iso"), err));
    CHECK(!two.zippedImage());
}

TEST(hotd2, pc_version_zipped_cd_image)
{
    const fs::path d(hotd::test::tempDir("h2zipimg"));
    fs::remove_all(d);
    put(d / "zipped.zip", [] {   // a zip that holds a CD image
        const std::string name = "Game.ISO";
        Bytes z, dir;
        le(z, 0x04034b50, 4), le(z, 20, 2), le(z, 0, 8), le(z, 0, 12), le(z, name.size(), 2), le(z, 0, 2);
        z.insert(z.end(), name.begin(), name.end());
        const size_t at = z.size();
        le(dir, 0x02014b50, 4), le(dir, 20, 2), le(dir, 20, 2), le(dir, 0, 8), le(dir, 0, 12), le(dir, name.size(), 2);
        le(dir, 0, 8), le(dir, 0, 4), le(dir, 0, 4);
        dir.insert(dir.end(), name.begin(), name.end());
        z.insert(z.end(), dir.begin(), dir.end());
        le(z, 0x06054b50, 4), le(z, 0, 4), le(z, 1, 2), le(z, 1, 2), le(z, dir.size(), 4), le(z, at, 4), le(z, 0, 2);
        return z;
    }());
    PcSource pc;
    std::string err;
    CHECK(!pc.open(text(d / "zipped.zip"), err));
    CHECK(pc.zippedImage());
}
