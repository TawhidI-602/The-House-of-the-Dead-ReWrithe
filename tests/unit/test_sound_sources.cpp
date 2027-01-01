// Options > Audio: Music Source and Sound Effects Source apart (game/audio.h setSources): the settings, the online byte,
// and the sound itself: in all nine pairs a song comes from the Music Source's side alone and an effect from the Sound
// Effects Source's alone (the mix compared sample for sample with that side's own: nothing doubled, nothing missing).
// The mix checks need the player's own files (HOTD_TEST_ARCADE, HOTD_TEST_PC): without them they are left out.
#include "check.h"

#include "assets/archive.h"
#include "game/audio.h"
#include "game/launcher.h"
#include "net/session.h"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <vector>

using namespace hotd;
using namespace hotd::game;
namespace fs = std::filesystem;

namespace {

constexpr uint32_t kSong = 0xA01001, kEffect = 0xA01342, kMusicOff = 0xA00002;
enum { kAuto = 0, kArcade = 1, kPc = 2 };

std::string env(const char* name)
{
    const char* v = std::getenv(name);
    return v ? v : "";
}

struct Roms { std::vector<uint8_t> prog, samples; };
const Roms& roms()
{
    static const Roms r = [] {
        Roms out;
        ZipFile z;
        std::string err;
        if (!z.open(env("HOTD_TEST_ARCADE"), err))
            return out;
        std::vector<uint8_t> part[3];
        const char* names[3] = {"epr-19720.31", "mpr-19721.32", "mpr-19722.34"};
        for (const auto& e : z.entries())
            for (int i = 0; i < 3; ++i)
                if (e.name.size() >= 12 && e.name.substr(e.name.size() - 12) == names[i])
                    z.read(e, part[i], err);
        out.prog = part[0];
        out.samples = part[1];
        out.samples.insert(out.samples.end(), part[2].begin(), part[2].end());
        return out;
    }();
    return r;
}

// the game's own start (main.cpp audioStart) without a device; the board's program booted. One Audio alive at a time:
// the board's 68000 is one for the process
std::unique_ptr<Audio> start(int music, int sfx, bool pc)
{
    auto a = std::make_unique<Audio>();
    a->pcOptional = true;
    a->setSources(music == kPc, sfx == kPc);
    std::string err;
    CHECK(a->init(pc ? env("HOTD_TEST_PC") : std::string(), false, err));
    if (a->boardNeeded())
        CHECK(a->startBoard(roms().prog, roms().samples, err));
    std::vector<float> boot;
    a->renderTo(boot, 22050);
    return a;
}

std::vector<float> hear(Audio& a, int frames = 44100)
{
    std::vector<float> out;
    a.renderTo(out, frames);
    return out;
}

double rms(const std::vector<float>& v)
{
    double e = 0;
    for (float x : v)
        e += double(x) * x;
    return v.empty() ? 0 : std::sqrt(e / double(v.size()));
}

double apart(const std::vector<float>& a, const std::vector<float>& b)
{
    double e = a.size() == b.size() ? 0 : 1;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i)
        e = std::max(e, double(std::fabs(a[i] - b[i])));
    return e;
}

bool haveData() { return !env("HOTD_TEST_ARCADE").empty() && !env("HOTD_TEST_PC").empty(); }

} // namespace

TEST(sound_sources, an_old_settings_file_sets_both_and_the_new_keys_are_kept)
{
    const fs::path dir = fs::temp_directory_path() / "hotd_unit_sources";
    fs::remove_all(dir), fs::create_directories(dir);
    const std::string file = (dir / "launcher.ini").string();
    for (int s = 0; s < 3; ++s) {
        std::ofstream(file) << "sound=" << s << "\n";
        LaunchConfig c;
        c.load(file);
        CHECK_EQ(c.musicSource, s);
        CHECK_EQ(c.sfxSource, s);
    }
    for (int m = 0; m < 3; ++m)
        for (int s = 0; s < 3; ++s) {
            LaunchConfig c, d;
            c.musicSource = m, c.sfxSource = s;
            c.save(file);
            d.load(file);
            CHECK_EQ(d.musicSource, m);
            CHECK_EQ(d.sfxSource, s);
        }
    std::error_code ec;
    fs::remove_all(dir, ec);
}

TEST(sound_sources, online_the_hosts_pair_arrives)
{
    for (int m = 0; m < 3; ++m)
        for (int s = 0; s < 3; ++s) {
            net::Settings t, u;
            t.sound = net::soundByte(m, s);
            if (m == s)
                CHECK_EQ(int(t.sound), s);   // (the same byte as the one setting sent)
            const std::vector<uint8_t> v = net::encodeSettings(t);
            CHECK(net::decodeSettings(v.data(), v.size(), u));
            CHECK_EQ(net::soundByteMusic(u.sound), m);
            CHECK_EQ(u.sound % 3, s);
        }
}

TEST(sound_sources, nine_pairs_each_from_one_side)
{
    if (!haveData())
        return;   // (needs the player's own files: not in the repository)
    // each side's own: both sources the board, both the PC
    const auto board = [&](uint32_t code) {
        auto a = start(kArcade, kArcade, true);
        a->cue(code);
        return hear(*a);
    };
    const auto pc = [&](uint32_t code) {
        auto a = start(kPc, kPc, true);
        CHECK(!a->boardOn());   // (a full PC copy and both on PC: the board is off, as before)
        a->cue(code);
        return hear(*a);
    };
    const std::vector<float> bSong = board(kSong), bFx = board(kEffect), pSong = pc(kSong), pFx = pc(kEffect);
    CHECK(rms(bSong) > 0.005 && rms(bFx) > 0.002 && rms(pSong) > 0.005 && rms(pFx) > 0.002);
    CHECK(apart(bSong, pSong) > 0.01 && apart(bFx, pFx) > 0.01);   // (the two sides can be told apart)
    for (int m = 0; m < 3; ++m)
        for (int s = 0; s < 3; ++s) {
            const auto one = [&](uint32_t code) {
                auto a = start(m, s, true);
                a->cue(code);
                return hear(*a);
            };
            const std::vector<float> song = one(kSong), fx = one(kEffect);
            std::printf("  music %d sfx %d: song rms %.4f off its side %.6f, effect rms %.4f off its side %.6f\n", m, s, rms(song),
                        apart(song, m == kPc ? pSong : bSong), rms(fx), apart(fx, s == kPc ? pFx : bFx));
            CHECK_MSG(apart(song, m == kPc ? pSong : bSong) < 0.002, "song " + std::to_string(m) + std::to_string(s));
            CHECK_MSG(apart(fx, s == kPc ? pFx : bFx) < 0.002, "effect " + std::to_string(m) + std::to_string(s));
        }
}

TEST(sound_sources, without_a_pc_copy_every_pair_plays_from_the_board)
{
    if (!haveData())
        return;
    auto song = [&](int m, int s, uint32_t code) {
        auto a = start(m, s, false);
        CHECK(a->boardOn());
        a->cue(code);
        return hear(*a);
    };
    const std::vector<float> ref = song(kArcade, kArcade, kSong), refFx = song(kArcade, kArcade, kEffect);
    CHECK(rms(ref) > 0.005 && rms(refFx) > 0.002);
    for (int m = 0; m < 3; ++m)
        for (int s = 0; s < 3; ++s) {
            CHECK_MSG(apart(song(m, s, kSong), ref) < 0.002, "song " + std::to_string(m) + std::to_string(s));
            CHECK_MSG(apart(song(m, s, kEffect), refFx) < 0.002, "effect " + std::to_string(m) + std::to_string(s));
        }
}

// a PC copy without its music files (the music is optional in the setup): the board plays the songs
TEST(sound_sources, a_pc_copy_without_music_plays_the_songs_from_the_board)
{
    if (!haveData())
        return;
    const fs::path from(env("HOTD_TEST_PC")), dir = fs::temp_directory_path() / "hotd_unit_nomusic";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir / "SOUND");
    fs::copy_file(from / "THOTD.EXE", dir / "THOTD.EXE", ec);
    for (const auto& e : fs::directory_iterator(from / "SOUND", ec))
        if (e.is_regular_file())
            fs::copy_file(e.path(), dir / "SOUND" / e.path().filename(), ec);
    std::vector<float> ref, got;
    {
        auto a = start(kArcade, kArcade, true);
        a->cue(kSong);
        ref = hear(*a);
    }
    {
        Audio a;
        a.setSources(true, true);
        std::string err;
        CHECK(a.init(dir.string(), false, err));
        CHECK(a.boardNeeded());
        CHECK(a.startBoard(roms().prog, roms().samples, err));
        hear(a, 22050);
        a.cue(kSong);
        got = hear(a);
    }
    CHECK(rms(got) > 0.005);
    CHECK(apart(got, ref) < 0.002);
    fs::remove_all(dir, ec);
}

TEST(sound_sources, music_off_on_and_the_stop_code_in_the_mixed_pairs)
{
    if (!haveData())
        return;
    for (int m : {kArcade, kPc}) {
        const int s = m == kArcade ? kPc : kArcade;
        auto a = start(m, s, true);
        a->cue(kSong);
        CHECK(rms(hear(*a)) > 0.005);
        a->cue(kMusicOff);
        hear(*a);
        CHECK_MSG(rms(hear(*a)) < 0.001, "after music off, music " + std::to_string(m));
        a->cue(kSong);
        CHECK(rms(hear(*a)) > 0.005);
        a->setMusicOn(false);
        hear(*a);
        CHECK_MSG(rms(hear(*a)) < 0.001, "Music Off, music " + std::to_string(m));
        a->setMusicOn(true);
        hear(*a, 22050);
        CHECK_MSG(rms(hear(*a)) > 0.005, "Music On again, music " + std::to_string(m));
        a->pause(true);
        CHECK_MSG(rms(hear(*a)) < 0.001, "paused, music " + std::to_string(m));
        a->pause(false);
        CHECK_MSG(rms(hear(*a)) > 0.005, "after the pause, music " + std::to_string(m));
        a->cue(kMusicOff);
        hear(*a);
        CHECK_MSG(rms(hear(*a)) < 0.001, "one song only after Music On, music " + std::to_string(m));
    }
}

TEST(sound_sources, a_menu_or_jukebox_board_song_ignores_the_sources)
{
    if (!haveData())
        return;
    const auto one = [](int music, bool direct) {
        auto a = start(music, kArcade, true);
        if (direct)
            a->boardCue(kSong);
        else
            a->cue(kSong);
        return hear(*a);
    };
    CHECK(apart(one(kPc, true), one(kArcade, false)) < 0.002);
}

// the clear music stops the effects that sound, on the PC side too
TEST(sound_sources, the_clear_music_stops_the_pc_effects)
{
    if (!haveData())
        return;
    constexpr uint32_t kClear = 0xA01005;
    // (the music off: the clear's song is left out, so what is heard is the effect alone)
    const auto one = [](bool clear) {
        auto a = start(kArcade, kPc, true);
        a->setMusicOn(false);
        a->cue(kEffect);
        hear(*a, 4410);
        if (clear)
            a->cue(kClear);
        hear(*a, 4410);   // (past the stop's short ramp)
        return rms(hear(*a, 11025));
    };
    const double on = one(false), off = one(true);
    std::printf("  effect still sounding rms %.4f, after the clear %.6f\n", on, off);
    CHECK(on > 0.002);
    CHECK(off < 0.001);
}

// a picked game song follows the Music Source
TEST(sound_sources, a_picked_game_song_follows_the_music_source)
{
    if (!haveData())
        return;
    const auto picked = [](int music, int sfx) {
        auto a = start(music, sfx, true);
        CHECK(a->playPick(SongTarget{9, {}, false}));
        return hear(*a);
    };
    const std::vector<float> b = picked(kArcade, kArcade), p = picked(kPc, kPc);
    CHECK(apart(b, p) > 0.01);
    CHECK(apart(picked(kPc, kArcade), p) < 0.002);
    CHECK(apart(picked(kArcade, kPc), b) < 0.002);
}
