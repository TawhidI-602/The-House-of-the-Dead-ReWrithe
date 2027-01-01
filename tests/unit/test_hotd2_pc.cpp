// The HOTD2 add-on's PC version reader (addon/hotd2/pc_source.h): made-up folders and zips only.
#include "check.h"

#include "addon/hotd2/music_member.h"
#include "addon/hotd2/pc_source.h"
#include "addon/hotd2/prs.h"
#include "addon/hotd2/source_probe.h"

#include <filesystem>
#include <fstream>

using namespace hotd::hotd2;
namespace fs = std::filesystem;

namespace {

void write(const fs::path& p, const std::vector<uint8_t>& d)
{
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size()));
}
std::string str(const fs::path& p)
{
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}

// a zip of stored entries
std::vector<uint8_t> zipOf(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files)
{
    std::vector<uint8_t> z, dir;
    auto le = [](std::vector<uint8_t>& o, uint32_t v, int n) {
        for (int i = 0; i < n; ++i) o.push_back(uint8_t(v >> (8 * i)));
    };
    for (const auto& [name, data] : files) {
        const uint32_t at = uint32_t(z.size()), crc = hotd::crc32(data.data(), data.size()), n = uint32_t(data.size());
        le(z, 0x04034b50, 4), le(z, 20, 2), le(z, 0, 2), le(z, 0, 2), le(z, 0, 4), le(z, crc, 4), le(z, n, 4), le(z, n, 4);
        le(z, uint32_t(name.size()), 2), le(z, 0, 2);
        z.insert(z.end(), name.begin(), name.end());
        z.insert(z.end(), data.begin(), data.end());
        le(dir, 0x02014b50, 4), le(dir, 20, 2), le(dir, 20, 2), le(dir, 0, 2), le(dir, 0, 2), le(dir, 0, 4), le(dir, crc, 4);
        le(dir, n, 4), le(dir, n, 4), le(dir, uint32_t(name.size()), 2), le(dir, 0, 2), le(dir, 0, 2), le(dir, 0, 2);
        le(dir, 0, 2), le(dir, 0, 4), le(dir, at, 4);
        dir.insert(dir.end(), name.begin(), name.end());
    }
    const uint32_t dirAt = uint32_t(z.size());
    z.insert(z.end(), dir.begin(), dir.end());
    le(z, 0x06054b50, 4), le(z, 0, 4), le(z, uint32_t(files.size()), 2), le(z, uint32_t(files.size()), 2);
    le(z, uint32_t(dir.size()), 4), le(z, dirAt, 4), le(z, 0, 2);
    return z;
}

} // namespace

TEST(hotd2, pc_version_checked_by_content)
{
    const fs::path d(hotd::test::tempDir("h2pc"));
    fs::remove_all(d);
    const std::vector<uint8_t> whole{1, 2, 3, 4, 5, 6, 7, 8}, decoded{9, 9, 9, 9, 7, 6, 5, 4};
    const std::vector<uint8_t> packed = prsCompressSimple(decoded.data(), decoded.size());   // (with its size in front)
    const std::vector<PcNeed> needs{{"evt/a.bin", hotd::crc32(whole.data(), whole.size()), 0},
                                    {"tex/b.bin", hotd::crc32(decoded.data() + 4, 4), 4}};
    // a folder a level down, other letter case, with a file of its own the player changed
    write(d / "got/SEGA/Game/Hod2.exe", {1});
    write(d / "got/SEGA/Game/EVT/A.BIN", whole);
    write(d / "got/SEGA/Game/tex/b.bin", packed);
    write(d / "got/SEGA/Game/tex/other.bin", {0});
    write(d / "pc.zip", zipOf({{"Game/Hod2.exe", {1}}, {"Game/Evt/a.bin", whole}, {"Game/tex/B.bin", packed}}));
    for (const fs::path& at : {d / "got", d / "pc.zip"}) {
        PcSource pc;
        std::string err;
        CHECK(pc.open(str(at), err));
        CHECK(looksPcVersion(str(at)));
        CHECK(checkPc(pc, needs).ok());
        CHECK(!pc.read("evt/none.bin"));
    }
    std::vector<uint8_t> other = whole;
    other[0] ^= 1;
    write(d / "bad/Hod2.exe", {1});
    write(d / "bad/evt/a.bin", other);
    PcSource pc;
    std::string err;
    CHECK(pc.open(str(d / "bad"), err));
    const PcCheck c = checkPc(pc, needs);
    CHECK(c.changed.size() == 1 && c.changed[0] == "evt/a.bin");
    CHECK(c.missing.size() == 1 && c.missing[0] == "tex/b.bin");
    CHECK(!pc.open(str(d / "got/SEGA/Game/tex"), err));
    CHECK(!pc.open(str(d / "no such"), err));
}

// the songs of the PC version's own modes join the pack's song list; one the copy lacks (or that is no WAV) is left out
TEST(hotd2, pc_mode_songs_join_the_list)
{
    const fs::path d(hotd::test::tempDir("h2pcsongs"));
    fs::remove_all(d);
    std::vector<uint8_t> wav(60, 0);
    wav[0] = 'R', wav[1] = 'I', wav[2] = 'F', wav[3] = 'F';
    write(d / "pc/Hod2.exe", {1});
    write(d / "pc/sound/BGM/item_select.wav", wav);
    write(d / "pc/sound/bgm/RANK_MOD.wav", wav);
    write(d / "pc/sound/bgm/BOSS_MOD.wav", std::vector<uint8_t>(60, 7));
    const std::string before = "ST1_AR.wav = One | Chapter 1\r\n";
    write(d / "m/jukebox/songs.ini", std::vector<uint8_t>(before.begin(), before.end()));
    PcSource pc;
    std::string err;
    CHECK(pc.open(str(d / "pc"), err));
    CHECK(addPcModeSongs(pc, d / "m", err));
    std::ifstream f(d / "m/jukebox/songs.ini", std::ios::binary);
    const std::string list((std::istreambuf_iterator<char>(f)), {});
    CHECK_EQ(list, before + "ITEM_SELECT.wav = Item Select | the PC version's item select\r\n" +
                       "RANK_MOD.wav = Rankings | the PC version's rankings\r\n");
    CHECK(fs::file_size(d / "m/jukebox/ITEM_SELECT.wav") == 60 && !fs::exists(d / "m/jukebox/BOSS_MOD.wav"));
}
