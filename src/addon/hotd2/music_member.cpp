// HOTD2 add-on: the music-hotd2 pack member (music_member.h). Which bank holds which song was found by rendering every
// sequence and comparing it with the PC version's recordings of the arcade songs. Names and tracks: the prototype's
// audiopack.py. The recap's intro song is not among them.
#include "addon/hotd2/music_member.h"

#include "addon/hotd2/music.h"
#include "util/file64.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <mutex>
#include <thread>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#elif defined(__linux__)
#include <unistd.h>
#endif

namespace hotd::hotd2 {

namespace {

struct Track {
    const char* bank;        // HOD2DAT_<bank>.bin
    int index;               // the sequence of request 0
    const char* file;        // jukebox\<file>.wav
    const char* title;
    const char* where;
    const char* hotd1[2];    // the HOTD1 tracks it plays on (music\); menu_: the main menu
};

constexpr Track kTracks[] = {
    {"ADVA_PACK", 0, "ADV_AR", "Advertise Intro", "HOTD2's opening and attract", {}},
    {"BGM02", 0, "ST1_AR", "Chapter 1: A Prelude", "Chapter 1, A Prelude", {"track03_Chapter_1"}},
    {"Pack0", 0, "ST2_AR", "Chapter 2: A.M.S. Agent", "Chapter 2, Muddy, and Training", {"track04_Chapter_2"}},
    {"STAGE3_PACK", 0, "ST3_AR", "Chapter 3: Darkness", "Chapter 3, Darkness", {}},
    {"STAGE2_PACK", 0, "ST4_AR", "Chapter 4: Despair", "Chapter 4, Despair", {"track09_Chapter_3"}},
    {"BOSS_PACK", 0, "BOS_AR", "Boss Theme", "the bosses of Chapters 1-4", {"track06_Boss"}},
    {"STAGE4_PACK", 0, "ST5_AR", "Chapter 5: Dawn", "Chapter 5, Dawn", {"menu_Chapter_5_Dawn"}},   // (user 2026-12-27: the main menu's)
    {"BGM03", 0, "ST5_BOS1_AR", "Resurrection of the Magician", "the Magician's entrance, Chapter 5",
     {"ch4_track02_Resurrection_of_the_Magician"}},
    {"ST5_BOSS", 0, "ST5_BOS2_AR", "Theme of the Magician", "the Magician fight, Chapter 5", {"track10_Theme_of_the_Magician"}},
    {"STAGE6_PACK", 0, "ST6_AR", "Chapter 6: Original Sin", "Chapter 6, Original Sin", {"track12_Chapter_4", "track13_Chapter_4_Part_2"}},
    {"FROM_ACT", 0, "ST6_BOS1_AR", "Advent of the Emperor", "the Emperor's entrance, Chapter 6", {}},
    {"ST6_BOSS", 0, "ST6_BOS2_AR", "Theme of the Emperor", "the Emperor fight, Chapter 6", {}},
    {"ENDING", 0, "ENDL_AR", "Credits Theme (long)", "the ending, long version", {"track08_Ending"}},
    {"ENDING", 1, "ENDS_AR", "Credits Theme (short)", "the ending, short version", {}},
    {"CLEAR", 0, "CLR_AR", "Chapter Cleared", "a chapter cleared", {"track07_Chapter_Clear"}},
    {"Game_Over", 0, "OVR_AR", "Game Over", "game over", {"track05_Game_Over"}},
    {"DEAD_PACK", 0, "NAM_AR", "Name Entry", "name entry", {"track11_Name_Entry"}},
};

// the songs only the PC version has (its Original, Boss and Training Mode and rankings; Hod2.exe's song table 0x57F2F0)
constexpr struct {
    const char *file, *title, *where;
} kPcSongs[] = {
    {"ITEM_SELECT", "Item Select", "the PC version's item select"},
    {"TRA_MOD", "Training Mode", "the PC version's Training Mode"},
    {"BOSS_MOD", "Boss Mode", "the PC version's Boss Mode"},
    {"RANK_MOD", "Rankings", "the PC version's rankings"},
};

std::string text(const std::filesystem::path& p)
{
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}

bool writeFile(const std::filesystem::path& path, const std::string& data)
{
    std::FILE* f = hotd::fopenLong(text(path), "wb");
    const bool ok = f && std::fwrite(data.data(), 1, data.size(), f) == data.size();
    return f && std::fclose(f) == 0 && ok;
}

// the songs are rendered beside each other: at most half the cores, at most 4
int songThreads()
{
    return std::clamp(int(std::thread::hardware_concurrency()) / 2, 1, 4);
}

// (the player's other programs come first)
void lowPriority()
{
#if defined(_WIN32)
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#elif defined(__linux__)
    [[maybe_unused]] const int ignored = nice(5);   // (Linux: of this thread)
#endif
}

// HOTD1's track gets the jukebox's file: a hard link (the same bytes, no more disk), a copy where the drive has none
bool linkOrWrite(const std::filesystem::path& from, const std::filesystem::path& to, const std::string& data)
{
    std::error_code ec;
    std::filesystem::remove(to, ec);
    std::filesystem::create_hard_link(from, to, ec);
    return !ec || writeFile(to, data);
}

// 16-bit stereo, a looping song's loop as a "smpl" chunk after the data
std::string wave(const Song& s)
{
    std::string out;
    auto le = [&](uint32_t v, int n) {
        for (int i = 0; i < n; ++i) out += char(v >> (8 * i) & 0xFF);
    };
    const uint32_t bytes = uint32_t(s.pcm.size() * 2), smpl = s.loops ? 8 + 60 : 0;
    out.reserve(44 + bytes + smpl);
    out += "RIFF", le(36 + bytes + smpl, 4), out += "WAVEfmt ", le(16, 4);
    le(1, 2), le(2, 2), le(kMusicRate, 4), le(kMusicRate * 4, 4), le(4, 2), le(16, 2), out += "data", le(bytes, 4);
    for (int16_t v : s.pcm) le(uint16_t(v), 2);
    if (s.loops) {
        out += "smpl", le(60, 4);
        le(0, 4), le(0, 4), le(1000000000 / kMusicRate, 4), le(60, 4), le(0, 4), le(0, 4), le(0, 4), le(1, 4), le(0, 4);
        le(0, 4), le(0, 4), le(uint32_t(s.loopStart), 4), le(uint32_t(s.loopEnd - 1), 4), le(0, 4), le(0, 4);
    }
    return out;
}

} // namespace

bool addPcRecapSong(const PcSource& pc, const std::filesystem::path& member, std::string& err)
{
    const std::optional<std::vector<uint8_t>> wav = pc.read("sound/bgm/HOD1_ADV.wav");
    std::string list;
    {
        std::ifstream f(member / "jukebox" / "songs.ini", std::ios::binary);
        list.assign(std::istreambuf_iterator<char>(f), {});
    }
    list += "HOD1_ADV.wav = Recap Intro | the HOTD1 recap, HOTD2's retelling of HOTD1\r\n";
    const std::string bytes = wav ? std::string(wav->begin(), wav->end()) : std::string();
    // (also on HOTD1's track 02, the recap's own intro)
    if (!wav || !writeFile(member / "jukebox" / "HOD1_ADV.wav", bytes) ||
        !linkOrWrite(member / "jukebox" / "HOD1_ADV.wav", member / "music" / "track02_Recap_Intro.wav", bytes) ||
        !writeFile(member / "jukebox" / "songs.ini", list)) {
        err = "the PC version's recap song cannot be added";
        return false;
    }
    return true;
}

bool addPcModeSongs(const PcSource& pc, const std::filesystem::path& member, std::string& err)
{
    const std::filesystem::path jukebox = member / "jukebox";
    std::string list;
    {
        std::ifstream f(jukebox / "songs.ini", std::ios::binary);
        list.assign(std::istreambuf_iterator<char>(f), {});
    }
    for (const auto& s : kPcSongs) {
        const std::string name = std::string(s.file) + ".wav";
        const std::optional<std::vector<uint8_t>> wav = pc.read("sound/bgm/" + name);
        if (!wav || wav->size() < 44 || std::string(wav->begin(), wav->begin() + 4) != "RIFF") continue;   // (this copy has it not)
        if (!writeFile(jukebox / name, std::string(wav->begin(), wav->end()))) {
            err = "the PC version's songs cannot be added";
            return false;
        }
        list += name + " = " + s.title + " | " + s.where + "\r\n";
    }
    if (writeFile(jukebox / "songs.ini", list)) return true;
    err = "cannot write the music's lists";
    return false;
}

BuildResult musicMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress, std::string& err)
{
    Volume v;
    if (!cart.volume(Cart::kSoundVolume, v, err)) return BuildResult::Failed;
    auto bytes = [&](const std::string& name) {
        const auto f = v.find(name);
        if (f == v.end()) return std::vector<uint8_t>{};
        return std::vector<uint8_t>(cart.bytes(f->second), cart.bytes(f->second) + f->second.size);
    };
    const std::vector<uint8_t> driver = bytes("AICADRV.BIN");
    std::error_code ec;
    std::filesystem::create_directories(root / "music", ec);
    std::filesystem::create_directories(root / "jukebox", ec);
    if (ec) {
        err = "cannot make " + text(root) + ": " + ec.message();
        return BuildResult::Failed;
    }
    constexpr size_t total = std::size(kTracks);
    std::vector<std::vector<uint8_t>> banks;
    for (const Track& t : kTracks) banks.push_back(bytes(std::string("HOD2DAT_") + t.bank + ".bin"));
    // the longest first, so that no long song is left running alone at the end
    std::vector<size_t> order(total);
    std::vector<uint64_t> length(total, 0);
    for (size_t i = 0; i < total; ++i) {
        order[i] = i;
        Sequence seq;
        std::string bad;   // (a bank that cannot be read is reported by its render)
        if (readSequence(banks[i], 0, kTracks[i].index, seq, bad))
            length[i] = uint64_t(seq.ticks) + (seq.loops ? seq.ticks - seq.loopTick : 0);
    }
    std::stable_sort(order.begin(), order.end(), [&](size_t x, size_t y) { return length[x] > length[y]; });

    std::atomic<size_t> next{0};
    std::atomic<bool> stop{false};
    std::mutex m;
    std::condition_variable ended;
    std::string failed;
    int done = 0, running = songThreads();
    auto work = [&] {
        lowPriority();
        for (size_t k; !stop && (k = next++) < total;) {
            const Track& t = kTracks[order[k]];
            std::string why;
            try {
                Song song;
                if (!renderSong(banks[order[k]], driver, 0, t.index, song, why, &stop)) {
                    why = std::string(t.bank) + ": " + why;
                } else {
                    const std::string wav = wave(song), name = std::string(t.file) + ".wav";
                    bool ok = writeFile(root / "jukebox" / name, wav);
                    for (const char* h : t.hotd1)
                        if (h) ok = linkOrWrite(root / "jukebox" / name, root / "music" / (std::string(h) + ".wav"), wav) && ok;
                    if (!ok) why = "cannot write " + name;
                }
            } catch (const std::exception& e) {
                why = std::string(t.bank) + ": " + e.what();
            }
            std::lock_guard<std::mutex> l(m);
            ++done;
            if (!why.empty() && failed.empty()) failed = why;   // (the first: the others then only say "stopped")
            if (!why.empty()) stop = true;
            ended.notify_all();
        }
        std::lock_guard<std::mutex> l(m);
        --running;
        ended.notify_all();
    };
    std::vector<std::thread> pool;
    for (int i = running; i > 0; --i) pool.emplace_back(work);
    bool cancelled = false;
    {
        // progress (and Cancel) on the caller's thread
        std::unique_lock<std::mutex> l(m);
        while (running > 0) {
            if (progress && !cancelled) {
                const int now = std::min(done, int(total) - 1);
                const std::string file = kTracks[order[size_t(now)]].file;
                l.unlock();
                if (!progress(now, int(total), file)) cancelled = stop = true;
                l.lock();
                if (running <= 0) break;
            }
            ended.wait_for(l, std::chrono::milliseconds(200));
        }
    }
    for (std::thread& t : pool) t.join();
    if (cancelled) return BuildResult::Cancelled;
    if (!failed.empty()) {
        err = failed;
        return BuildResult::Failed;
    }
    std::string list = "; HOTD2's arcade songs for the Jukebox\r\n; <file> = <title> | <where HOTD2 plays it>\r\n";
    for (const Track& t : kTracks) list += std::string(t.file) + ".wav = " + t.title + " | " + t.where + "\r\n";
    const std::string ini = "; HOTD2's arcade soundtrack on HOTD1's tracks, built from your own copy\r\n[mod]\r\n"
                            "name = HOTD2 Soundtrack\r\nauthor = ReWrithe\r\nversion = 1\r\ntype = music\r\n";
    if (!writeFile(root / "jukebox" / "songs.ini", list) || !writeFile(root / "mod.ini", ini)) {
        err = "cannot write the music's lists";
        return BuildResult::Failed;
    }
    return BuildResult::Ok;
}

} // namespace hotd::hotd2
