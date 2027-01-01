// files: a player's broken or wrong files (a half-downloaded zip, a zip of something else) get the right message
#include "check.h"

#include "assets/mod_log.h"
#include "game/audio.h"
#include "game/files_check.h"
#include "game/frontend.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace hotd;

namespace {
// a zip of one stored entry (its CRC is not read by these checks)
std::string smallZip(const std::string& name)
{
    std::string z, dir;
    auto le = [](std::string& s, uint64_t v, int n) { for (int i = 0; i < n; ++i) s += char(v >> (8 * i)); };
    const std::string data = "not a ROM";
    le(z, 0x04034b50, 4), le(z, 20, 2), le(z, 0, 8), le(z, 0, 4), le(z, data.size(), 4), le(z, data.size(), 4), le(z, name.size(), 2), le(z, 0, 2);
    z += name + data;
    le(dir, 0x02014b50, 4), le(dir, 20, 2), le(dir, 20, 2), le(dir, 0, 8), le(dir, 0, 4), le(dir, data.size(), 4), le(dir, data.size(), 4);
    le(dir, name.size(), 2), le(dir, 0, 12), le(dir, 0, 4), dir += name;
    const size_t at = z.size();
    z += dir;
    le(z, 0x06054b50, 4), le(z, 0, 4), le(z, 1, 2), le(z, 1, 2), le(z, dir.size(), 4), le(z, at, 4), le(z, 0, 2);
    return z;
}
std::string put(const std::string& dir, const std::string& file, const std::string& data)
{
    const std::string p = (std::filesystem::path(dir) / file).string();
    std::ofstream(p, std::ios::binary) << data;
    return p;
}
} // namespace

TEST(files, damaged_zip_is_said)
{
    const std::string whole = smallZip("readme.txt");
    const std::string dir = test::tempDir("badfiles");
    const std::string half = put(dir, "half.zip", whole.substr(0, whole.size() / 2)), good = put(dir, "good.zip", whole);
    const std::string cache = test::tempDir("badfiles_cache");
    std::map<std::string, std::string> found;
    CHECK(game::checkArcade(half, cache + "/regions", false).damagedZip);
    CHECK(game::checkPc(half, cache + "/pc.tsv", found).damagedZip);
    CHECK(!game::checkArcade(good, cache + "/regions", false).damagedZip);
    CHECK(!game::checkPc(good, cache + "/pc.tsv", found).damagedZip);
}

// a zip of another game that happens to hold .bin files is not a "disc image"
TEST(files, small_bin_in_zip_is_no_disc_image)
{
    const std::string z = put(test::tempDir("badfiles_bin"), "other.zip", smallZip("game.bin"));
    CHECK(game::placementHint(z, true).find("disc image") == std::string::npos);
    CHECK(game::placementHint(z, false).find("CD image") == std::string::npos);
}

// good ROMs that cannot be turned into files (a read-only, full or too long folder) are not "no ROMs found"
TEST(files, unwritable_folder_is_said)
{
    const char* roms = std::getenv("HOTD_TEST_ARCADE");
    if (!roms || !*roms) return;   // (needs the player's own ROMs: not in the repository)
    const std::string file = put(test::tempDir("badfiles_ro"), "not_a_folder", "x");
    const game::CheckReport r = game::checkArcade(roms, file + "/regions", false);
    CHECK(!r.ok);
    CHECK(r.cannotWrite);
}

// a mod's damaged song is named in mods.log (it was silent, with only a line in the debug log)
TEST(files, damaged_mod_song_is_logged)
{
    const std::string song = put(test::tempDir("badfiles_song"), "track03.ogg", "OggS but nothing else");
    game::Audio a;
    const int before = modlog::problemCount();
    CHECK(!a.playMusicFile(song, false));
    CHECK(modlog::problemCount() > before);
}

// Options > Mods > Open Mods Log was English in every language
TEST(files, mods_log_row_is_translated)
{
    const char* root = std::getenv("HOTD_UNIT_SOURCE");
    if (!root || !*root) return;
    int files = 0;
    for (const auto& e : std::filesystem::directory_iterator(std::filesystem::path(root) / "languages")) {
        if (e.path().extension() != ".txt") continue;
        std::ifstream f(e.path(), std::ios::binary);
        const std::string all((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        CHECK_MSG(all.find("\nOpen Mods Log = ") != std::string::npos, e.path().filename().string());
        CHECK_MSG(all.find("\nmods.log: every mod, what it changes and what went wrong (a broken file, a conflict) = ") != std::string::npos,
                  e.path().filename().string());
        ++files;
    }
    CHECK_EQ(files, 33);
}

// RawText turns translation off: asking langOn() after it (in the same block) left the Remake settings rows in English
TEST(files, no_translation_asked_after_raw_text)
{
    const char* root = std::getenv("HOTD_UNIT_SOURCE");
    if (!root || !*root) return;
    int seen = 0;
    for (const auto& e : std::filesystem::directory_iterator(std::filesystem::path(root) / "src" / "game")) {
        if (e.path().extension() != ".cpp") continue;
        std::ifstream f(e.path());
        size_t indent = 0;
        bool inside = false;
        std::string line;
        for (int n = 1; std::getline(f, line); ++n) {
            const size_t i = line.find_first_not_of(' ');
            if (i == std::string::npos) continue;
            if (inside && i < indent) inside = false;
            if (inside && line.find("langOn()") != std::string::npos)
                CHECK_MSG(false, e.path().filename().string() + ":" + std::to_string(n));
            if (line.find("const RawText raw(this);") != std::string::npos) inside = true, indent = i, ++seen;
        }
    }
    CHECK(seen > 5);
}

// Japanese / Chinese / Thai have no spaces: a description is wrapped between characters, not cut at its first line
TEST(files, description_without_spaces_wraps)
{
    std::string s;
    for (int i = 0; i < 25; ++i) s += "\xE6\x97\xA5";   // (25 x U+65E5)
    const auto chars = [](const std::string& q) { float n = 0; for (const char c : q) n += (c & 0xC0) != 0x80; return n; };
    const auto lines = game::Frontend::modsWrap(s, 10.0f, chars, 5);
    CHECK_EQ(int(lines.size()), 3);
    std::string back;
    for (const std::string& l : lines) back += l;
    CHECK(back == s);
    const auto two = game::Frontend::modsWrap(s, 10.0f, chars, 2);   // too long for the room: the last line says so
    CHECK_EQ(int(two.size()), 2);
    CHECK(two.back().size() > 3 && two.back().substr(two.back().size() - 3) == "...");
}
