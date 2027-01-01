// The player's own music for the chapters and the ending credits (game/song_pick.h): which codes it replaces, what each
// value plays, the list's order, launcher.ini's keys, and the sound itself (test tones made here; the PC sound's mix).
#include "check.h"

#include "game/audio.h"
#include "game/jukebox.h"
#include "game/launcher.h"
#include "game/song_pick.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <vector>

using namespace hotd;
using namespace hotd::game;
namespace fs = std::filesystem;

namespace {

fs::path path8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string utf8(const fs::path& p)
{
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}

// a 16-bit mono 44.1 kHz WAV of a sine at hz, seconds long
void tone(const fs::path& file, double hz, double seconds)
{
    const uint32_t frames = uint32_t(seconds * 44100), bytes = frames * 2;
    std::ofstream f(file, std::ios::binary);
    auto u32 = [&](uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
    auto u16 = [&](uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
    f << "RIFF", u32(36 + bytes), f << "WAVEfmt ", u32(16), u16(1), u16(1), u32(44100), u32(88200), u16(2), u16(16);
    f << "data", u32(bytes);
    for (uint32_t i = 0; i < frames; ++i)
        u16(uint16_t(int16_t(12000 * std::sin(6.283185307179586 * hz * i / 44100.0))));
}

// the mix's frequency by its upward zero crossings (0: silence)
double frequency(Audio& a)
{
    std::vector<float> out;
    a.renderTo(out, 44100);
    int up = 0;
    float peak = 0;
    for (size_t i = 2; i < out.size(); i += 2) {
        up += out[i - 2] < 0 && out[i] >= 0;
        peak = std::max(peak, std::fabs(out[i]));
    }
    return peak < 0.01f ? 0.0 : double(up);
}

struct Folder {
    fs::path dir = fs::temp_directory_path() / "hotd_unit_songpick";
    fs::path songs = dir / kSongFolder;
    Folder() { fs::remove_all(dir), fs::create_directories(songs); }
    ~Folder() { std::error_code ec; fs::remove_all(dir, ec); }
    std::string music() const { return utf8(songs); }
};

} // namespace

TEST(song_pick, only_the_chapters_own_song_and_the_endings)
{
    // chapter 1-4 and the ending: each code with its slot, in play
    CHECK_EQ(songSlotOfCode(0xA01001, 1), 0);
    CHECK_EQ(songSlotOfCode(0xA01002, 2), 1);
    CHECK_EQ(songSlotOfCode(0xA01008, 3), 2);
    CHECK_EQ(songSlotOfCode(0xA0100E, 4), 3);
    CHECK_EQ(songSlotOfCode(0xA01006, 0), 4);
    CHECK_EQ(songSlotOfCode(0xA01006, 4), 4);
    // outside play (the menus' Chapter 4 song) no chapter's pick
    CHECK_EQ(songSlotOfCode(0xA0100E, 0), -1);
    CHECK_EQ(songSlotOfCode(0xA01001, 0), -1);
    // title, game over, clear, name entry, music off, an effect: never
    for (uint32_t code : {0xA01000u, 0xA01003u, 0xA01005u, 0xA0100Du, 0xA00002u, 0xA0120Au})
        CHECK_EQ(songSlotOfCode(code, 1), -1);
    // the bosses, the Magician's intro (the title's song, Chapter 4 alone) and the Magician (user 2026-12-26: "yes
    // please do that"; before, they could not be picked)
    CHECK_EQ(songSlotOfCode(0xA01004, 1), 5);
    CHECK_EQ(songSlotOfCode(0xA01004, 4), 5);
    CHECK_EQ(songSlotOfCode(0xA01000, 4), 6);
    CHECK_EQ(songSlotOfCode(0xA0100B, 4), 7);
    CHECK_EQ(songSlotOfCode(0xA0100C, 4), 7);
    for (uint32_t code : {0xA01000u, 0xA01004u, 0xA0100Bu})
        CHECK_EQ(songSlotOfCode(code, 0), -1);   // (the title, the Jukebox)
    bool listed[kSongSlots] = {};
    for (const int s : kSongSlotOrder) listed[s] = true;
    for (int s = 0; s < kSongSlots; ++s)
        CHECK(listed[s] && *songSlotName(s) && *songSlotKey(s) && songSlotDefaultCue(s) >= 8);
    CHECK_EQ(songSlotDefaultCue(0), 9);
    CHECK_EQ(songSlotDefaultCue(4), 14);
}

TEST(song_pick, the_list_and_what_each_value_plays)
{
    Folder f;
    const std::string jp = "\xE6\x97\xA5\xE6\x9C\xAC tone two.wav";   // non-Latin, with spaces
    tone(f.songs / "beta.wav", 440, 0.1);
    tone(f.songs / path8(jp), 660, 0.1);
    std::ofstream(f.songs / "README.txt") << "no song";
    fs::create_directories(f.songs / "An Album" / "Deeper");
    tone(f.songs / "An Album" / "02.wav", 440, 0.1);
    tone(f.songs / "An Album" / "Deeper" / "no.wav", 440, 0.1);   // one level of folders only
    fs::create_directories(f.dir / "mod" / "jukebox");
    tone(f.dir / "mod" / "jukebox" / "one.wav", 500, 0.1);
    SongSources from{f.music(), {}};
    from.hotd2Mods.push_back({utf8(f.dir / "mod"), "A mod"});
    const auto list = songList(from);
    CHECK_EQ(int(list.size()), 15 + 1 + 3);
    CHECK_EQ(list[0].value, std::string("game:8"));
    CHECK_EQ(list[1].name, std::string(Jukebox::songName(9)));
    CHECK_EQ(list[15].value, std::string("hotd2:one.wav"));
    CHECK_EQ(list[16].value, std::string("own:An Album/02.wav"));
    CHECK_EQ(list[16].name, std::string("An Album / 02"));
    CHECK_EQ(list[17].value, std::string("own:beta.wav"));
    CHECK_EQ(list[18].value, "own:" + jp);
    CHECK(songTarget("", from).file.empty() && !songTarget("", from).missing && !songTarget("", from).cue);
    CHECK_EQ(songTarget("game:16", from).cue, 16);
    CHECK(!songTarget("own:beta.wav", from).file.empty());
    CHECK(!songTarget("own:An Album/02.wav", from).file.empty());
    CHECK(!songTarget("own:" + jp, from).file.empty());
    CHECK(!songTarget("hotd2:one.wav", from).file.empty());
    CHECK(songTarget("own:gone.wav", from).missing);
    CHECK(songTarget("hotd2:gone.wav", from).missing);
    CHECK(songTarget("game:99", from).missing);
    CHECK_EQ(songShownName("own:gone.wav", from), std::string("gone"));
    CHECK_EQ(songShownName("own:Lost/gone.wav", from), std::string("Lost / gone"));
}

TEST(song_pick, each_song_in_its_games_tab_with_its_place)
{
    Folder f;
    tone(f.songs / "mine.wav", 440, 0.1);
    fs::create_directories(f.dir / "mod" / "jukebox");
    for (const char* n : {"a.wav", "b.wav"}) tone(f.dir / "mod" / "jukebox" / n, 500, 0.1);
    std::ofstream(f.dir / "mod" / "jukebox" / "songs.ini") << "a.wav = Dawn | Chapter 5, Dawn\n";
    const auto list = songList({f.music(), {{utf8(f.dir / "mod"), "A mod"}}});
    CHECK_EQ(list.size(), size_t(18));
    for (size_t i = 0; i < list.size(); ++i)
        CHECK_EQ(list[i].tab, i < 15 ? 0 : i < 17 ? 1 : 2);
    CHECK_EQ(list[2].where, std::string("Chapter 2"));
    CHECK_EQ(list[1].name, std::string("Chapter 1: Tragedy"));
    CHECK_EQ(list[11].name, std::string("Theme of the Magician"));
    CHECK_EQ(list[15].name, std::string("Dawn"));
    CHECK_EQ(list[15].where, std::string("Chapter 5, Dawn"));
    CHECK(list[16].where.empty() && list[17].where.empty());
}

TEST(song_pick, the_menus_order)
{
    Folder f;
    tone(f.songs / "a.wav", 440, 0.1);
    fs::create_directories(f.dir / "mod" / "jukebox");
    for (const char* n : {"a.wav", "b.wav", "c.wav", "d.wav"}) tone(f.dir / "mod" / "jukebox" / n, 500, 0.1);
    std::ofstream(f.dir / "mod" / "jukebox" / "songs.ini")
        << "a.wav = Name Entry | x\nb.wav = Theme of the Emperor | x\nc.wav = Boss Theme | x\nd.wav = Chapter 6: Original Sin | x\n";
    const char* const want[] = {"Attract", "Attract (Alternate)", "Chapter 1: Tragedy", "Chapter 2: Revenge", "Chapter 3: Truth", "Chapter 4: The House of the Dead", "Boss Theme",
                                "Theme of the Magician", "Theme of the Magician (Alternate)", "Chapter Clear",
                                "Game Over", "Staff Roll", "High Score", "Unused Theme #1", "Unused Theme #2",
                                "Chapter 6: Original Sin", "Boss Theme", "Theme of the Emperor", "Name Entry", "a"};
    const auto list = songMenuList({f.music(), {{utf8(f.dir / "mod"), "A mod"}}});
    CHECK_EQ(list.size(), std::size(want));
    for (size_t i = 0; i < std::min(list.size(), std::size(want)); ++i)
        CHECK_EQ(list[i].name, std::string(want[i]));
}

TEST(song_pick, launcher_ini_round_trip)
{
    Folder f;
    const std::string file = (f.dir / "launcher.ini").string();
    LaunchConfig c;
    const std::string values[kSongSlots] = {"own:my song = 1.mp3", "own:\xE6\x97\xA5/a b.ogg", "game:9", "hotd2:x.wav", ""};
    for (int i = 0; i < kSongSlots; ++i)
        c.songPick[i] = values[i];
    c.save(file);
    LaunchConfig d;
    d.songPick[4] = "game:8";
    d.load(file);
    for (int i = 0; i < kSongSlots; ++i)
        CHECK_EQ(d.songPick[i], values[i]);
}

TEST(song_pick, the_picked_file_is_what_plays)
{
    Folder f;
    tone(f.songs / "chapter.wav", 440, 2);
    tone(f.songs / "credits.wav", 1000, 2);
    std::ofstream(f.songs / "broken.wav") << "not a song";
    const SongSources from{f.music(), {}};
    Audio a;
    a.songPick = [&](uint32_t code, int chapter) {
        const int slot = songSlotOfCode(code, chapter);
        return slot == 0 ? songTarget("own:chapter.wav", from) : slot == 4 ? songTarget("own:credits.wav", from)
               : slot == 1 ? songTarget("own:broken.wav", from) : slot == 2 ? songTarget("own:gone.wav", from) : SongTarget{};
    };
    a.chapter = 1;
    a.gameCue(0xA01001);
    CHECK_NEAR(frequency(a), 440.0, 3.0);
    a.gameCue(0xA0100B);   // the boss's song ends the pick
    CHECK_EQ(frequency(a), 0.0);
    a.gameCue(0xA01006);
    CHECK_NEAR(frequency(a), 1000.0, 3.0);
    a.gameCue(0xA00002);   // music off
    CHECK_EQ(frequency(a), 0.0);
    // unreadable and missing: the game's own (none here: silent); the unreadable one remembered for the menu's row
    a.chapter = 2;
    a.gameCue(0xA01002);
    CHECK_EQ(frequency(a), 0.0);
    CHECK(a.songFailed(songTarget("own:broken.wav", from).file));
    a.chapter = 3;
    a.gameCue(0xA01008);
    CHECK_EQ(frequency(a), 0.0);
    // the menus' own cue() is never replaced
    a.chapter = 1;
    a.cue(0xA01001);
    CHECK_EQ(frequency(a), 0.0);
    // the PC sound without that song's file: the default, not silence by the pick
    CHECK(!a.playPick(SongTarget{15, {}, false}));
}

TEST(song_pick, the_folder_is_made_with_the_packaged_note)
{
    Folder f;
    const fs::path made = f.dir / "new" / kSongFolder;
    CHECK(ensureSongFolder(utf8(made)));
    std::ifstream a(made / "README.txt"), b(path8(HOTD_UNIT_SOURCE_DIR) / kSongFolder / "README.txt");
    CHECK(a.good() && b.good());
    std::string x((std::istreambuf_iterator<char>(a)), {}), y((std::istreambuf_iterator<char>(b)), {});
    x.erase(std::remove(x.begin(), x.end(), '\r'), x.end()), y.erase(std::remove(y.begin(), y.end(), '\r'), y.end());
    CHECK_EQ(x, y);
    CHECK_EQ(x, std::string(kSongFolderReadme));
    CHECK(songList({utf8(made), {}}).size() == 15);   // the note is no song
}

TEST(song_pick, menu_music_is_a_pick_and_an_older_settings_file_keeps_its_song)
{
    CHECK_EQ(kSongSlotOrder[0], kMenuSongSlot);
    CHECK_EQ(std::string(songSlotName(kMenuSongSlot)), std::string("Menu Music"));
    CHECK_EQ(songSlotDefaultCue(kMenuSongSlot), 22);
    for (uint32_t code = 0xA01000; code <= 0xA0100E; ++code)   // (no code in play is the menu's)
        for (int ch = 0; ch <= 4; ++ch) CHECK(songSlotOfCode(code, ch) != kMenuSongSlot);
    Folder f;
    const std::string file = (f.dir / "launcher.ini").string();
    const auto loaded = [&](const std::string& text) {
        std::ofstream(file) << text;
        LaunchConfig c;
        CHECK(c.load(file));
        const int cue = c.menuSongCue();   // (what plays before the page was opened)
        const bool picked = !c.songPick[kMenuSongSlot].empty();
        c.menuMusicToPick();
        CHECK_EQ(c.menuMusic, 12);
        const std::string v = c.songPick[kMenuSongSlot];
        if (!picked && !v.empty()) CHECK_EQ("game:" + std::to_string(cue >= kArcadeSongCue ? cue - kArcadeSongCue + 8 : cue), v);
        return v;
    };
    CHECK_EQ(loaded("menumusic=12\n"), std::string());               // the default stays the default
    CHECK_EQ(loaded("menumusic=3\n"), std::string("game:9"));       // Chapter 1
    CHECK_EQ(loaded("menumusic=102\n"), std::string("game:17"));    // the arcade's second unused song (0xA01009)
    CHECK_EQ(loaded("menumusic=3\nsongmenu=own:a.mp3\n"), std::string("own:a.mp3"));   // a pick made since wins
}

TEST(song_pick, a_mods_menu_song_plays_on_default_only)
{
    Folder f;
    std::ofstream(f.songs / "mine.mp3") << "x";
    const SongSources from{f.music(), {}};
    CHECK_EQ(menuSongTarget("", "pack/menu_dawn.wav", from).file, std::string("pack/menu_dawn.wav"));
    CHECK(menuSongTarget("", "", from).file.empty() && menuSongTarget("", "", from).cue == 0);   // no mod: the game's own
    CHECK_EQ(menuSongTarget("game:22", "pack/menu_dawn.wav", from).cue, 22);                      // a pick wins
    CHECK(menuSongTarget("game:22", "pack/menu_dawn.wav", from).file.empty());
    CHECK_EQ(fs::path(menuSongTarget("own:mine.mp3", "pack/menu_dawn.wav", from).file).filename().string(), std::string("mine.mp3"));
    CHECK_EQ(menuSongTarget("own:gone.mp3", "pack/menu_dawn.wav", from).file, std::string("pack/menu_dawn.wav"));   // gone: as Default
}

TEST(song_pick, a_picked_song_goes_out_where_the_arcade_stops_its_own)
{
    Folder f;
    tone(f.songs / "chapter.wav", 440, 6);
    const SongSources from{f.music(), {}};
    Audio a;
    a.songPick = [&](uint32_t code, int chapter) { return songSlotOfCode(code, chapter) == 3 ? songTarget("own:chapter.wav", from) : SongTarget{}; };
    a.chapter = 4;
    a.gameCue(0xA0100E);
    CHECK_NEAR(frequency(a), 440.0, 3.0);
    a.gameCue(0xA00301);   // the door to Dr. Curien (user 2026-12-27: "the music was still playing")
    CHECK(a.musicPlaying());   // (going out, not cut)
    for (int i = 0; i < 4; ++i) frequency(a);
    CHECK(!a.musicPlaying());
    a.gameCue(0xA0100E);   // the next song at its full level
    CHECK_NEAR(frequency(a), 440.0, 3.0);
    CHECK(a.musicPlaying());
}
