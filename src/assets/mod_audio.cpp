#include "assets/mod_audio.h"
#include "assets/mod_log.h"
#include "assets/mods.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>

namespace hotd {

namespace {
std::mutex gMu;
std::map<int, std::string> gCue;          // PC cue -> file
std::map<uint32_t, std::string> gCode;    // arcade code -> file
std::map<int, std::string> gTrack;        // CD track -> file
std::map<std::pair<int, int>, std::string> gTrackCh;   // h2play: (chapter 1-4, CD track) -> file (ch<C>_track<NN>): that chapter only
std::string gMenuSong;                    // the main menu's song (music\menu[_label])
std::vector<std::string> gDirs;           // the On mods' folders, highest first

std::string lowerS(std::string s)
{
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
}

bool parseModAudioName(const std::string& stemIn, std::string& prefix, uint32_t& number)
{
    const std::string s = lowerS(stemIn);
    for (const char* p : {"cue", "code", "track"}) {
        const std::string pre = p;
        if (s.rfind(pre, 0) != 0) continue;
        size_t at = pre.size();
        if (at < s.size() && (s[at] == '_' || s[at] == '-' || s[at] == ' ')) ++at;
        size_t e = at;
        const bool hex = pre == "code";
        while (e < s.size() && (hex ? std::isxdigit(static_cast<unsigned char>(s[e])) : std::isdigit(static_cast<unsigned char>(s[e])))) ++e;
        if (e == at || e - at > 8) continue;
        // "cue12_x" / "cue12": the label after the number starts with a separator (so "cue12a" is refused)
        if (e < s.size() && s[e] != '_' && s[e] != '-' && s[e] != ' ' && s[e] != '.') continue;
        prefix = pre;
        number = uint32_t(std::strtoul(s.substr(at, e - at).c_str(), nullptr, hex ? 16 : 10));
        return true;
    }
    return false;
}

int splitModTrackChapter(std::string& stem)
{
    const std::string s = lowerS(stem);
    if (s.size() < 5 || s.rfind("ch", 0) != 0 || s[2] < '1' || s[2] > '4' || (s[3] != '_' && s[3] != '-')) return 0;
    stem = stem.substr(4);
    return s[2] - '0';
}

void setModAudioDirs(const std::vector<std::string>& dirs, const std::vector<std::string>& referenced)
{
    namespace fs = std::filesystem;
    std::lock_guard<std::mutex> lk(gMu);
    gCue.clear();
    gCode.clear();
    gTrack.clear();
    gTrackCh.clear();
    gMenuSong.clear();
    gDirs = dirs;
    std::set<std::string> ref;
    for (const std::string& r : referenced) ref.insert(lowerS(fs::path(r).lexically_normal().generic_string()));
    auto scan = [&](const fs::path& folder, bool music, const std::string& modId) {
        std::error_code ec;
        if (!fs::is_directory(folder, ec)) return;
        std::vector<fs::path> files;
        for (auto it = fs::recursive_directory_iterator(folder, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
            if (ec) break;
            if (it->is_regular_file(ec)) files.push_back(it->path());
        }
        std::sort(files.begin(), files.end());   // (a stable winner when one mod holds two files for an ID)
        for (const fs::path& f : files) {
            // launchqa (#L4): a music mod's jukebox\ songs (game/jukebox.cpp: the Jukebox's own list, songs.ini) replace no
            // track: never read as one, never a "no ID" problem
            bool jb = false;
            for (const fs::path& part : f.lexically_relative(folder).parent_path())
                jb |= lowerS(part.string()) == "jukebox";
            if (jb) continue;
            const std::string ext = lowerS(f.extension().string());
            if (ext != ".wav" && ext != ".ogg" && ext != ".remap" && !(music && ext == ".mp3")) continue;
            std::string prefix;
            uint32_t n = 0;
            std::string stem = f.stem().string();
            if (const std::string m = lowerS(stem); music && ext != ".remap" && m.rfind("menu", 0) == 0 && (m.size() == 4 || m[4] == '_' || m[4] == '-')) {
                if (gMenuSong.empty()) gMenuSong = f.string();
                continue;
            }
            const int onlyCh = music ? splitModTrackChapter(stem) : 0;
            if (!parseModAudioName(stem, prefix, n)) {
                if (ref.count(lowerS(f.lexically_normal().generic_string()))) continue;   // (a [character] names it)
                modlog::warn("mods: %s: %s: no ID in the name (%s)\n", modId.c_str(), f.filename().string().c_str(),
                             music ? "track<NN>, e.g. track03.ogg" : "cue<N> or code_<hex>, e.g. cue12.wav");
                continue;
            }
            const std::string path = f.string();
            if (music) {
                if (prefix == "track" && onlyCh) gTrackCh.emplace(std::make_pair(onlyCh, int(n)), path);
                else if (prefix == "track") gTrack.emplace(int(n), path);
                else modlog::warn("mods: %s: %s: music files are named track<NN>\n", modId.c_str(), f.filename().string().c_str());
            } else if (prefix == "cue") {
                gCue.emplace(int(n), path);
            } else if (prefix == "code") {
                gCode.emplace(n, path);
            } else {
                modlog::warn("mods: %s: %s: sound files are named cue<N> or code_<hex>\n", modId.c_str(), f.filename().string().c_str());
            }
        }
    };
    for (const std::string& d : dirs) {   // highest first: emplace keeps the first
        const std::string id = fs::path(d).filename().string();
        scan(fs::path(d) / "sounds", false, id);
        scan(fs::path(d) / "music", true, id);
    }
    if (!gCue.empty() || !gCode.empty() || !gTrack.empty() || !gTrackCh.empty() || !gMenuSong.empty())
        std::fprintf(stderr, "mods: audio: %zu sound(s) by cue, %zu by code, %zu song(s)\n", gCue.size(), gCode.size(), gTrack.size() + gTrackCh.size() + (gMenuSong.empty() ? 0 : 1));
}

std::vector<std::string> modAudioDirsOf(const std::vector<ModPack>& on)
{
    std::vector<std::string> dirs;
    for (const ModPack& p : on)
        if (!p.builtin && !p.dir.empty() && p.type != "pack")
            dirs.push_back(p.dir);
    return dirs;
}

bool modAudioAny()
{
    std::lock_guard<std::mutex> lk(gMu);
    return !gCue.empty() || !gCode.empty() || !gTrack.empty() || !gTrackCh.empty();
}

std::string modSoundFile(int pcCue, uint32_t arcadeCode)
{
    std::lock_guard<std::mutex> lk(gMu);
    if (arcadeCode) {
        auto c = gCode.find(arcadeCode);
        if (c != gCode.end()) return c->second;
    }
    auto it = gCue.find(pcCue);
    return it == gCue.end() ? std::string() : it->second;
}

std::string modMusicFile(int track, int chapter)
{
    std::lock_guard<std::mutex> lk(gMu);
    if (auto c = gTrackCh.find({chapter, track}); c != gTrackCh.end()) return c->second;
    auto it = gTrack.find(track);
    return it == gTrack.end() ? std::string() : it->second;
}

std::string modMenuSong()
{
    std::lock_guard<std::mutex> lk(gMu);
    return gMenuSong;
}

std::string modFile(const std::string& rel)
{
    namespace fs = std::filesystem;
    std::lock_guard<std::mutex> lk(gMu);
    std::error_code ec;
    for (const std::string& d : gDirs)
        if (fs::is_regular_file(fs::path(d) / rel, ec)) return (fs::path(d) / rel).string();
    return std::string();
}

void modAudioCounts(int& sounds, int& songs)
{
    std::lock_guard<std::mutex> lk(gMu);
    sounds = int(gCue.size() + gCode.size());
    songs = int(gTrack.size() + gTrackCh.size()) + (gMenuSong.empty() ? 0 : 1);
}

} // namespace hotd

namespace hotd {

// hotd --mods-test: the sound / music file-name rule and the mods' priority (the first, highest mod that has an ID wins)
int modAudioTest(int& checks)
{
    namespace fs = std::filesystem;
    int failed = 0;
    auto expect = [&](const char* what, bool ok) {
        ++checks;
        if (!ok) { ++failed; std::printf("mods test: audio: %s   FAILED\n", what); }
    };
    std::string pre;
    uint32_t n = 0;
    expect("cue12_gunshot -> cue 12", parseModAudioName("cue12_gunshot", pre, n) && pre == "cue" && n == 12);
    expect("CUE_7 -> cue 7", parseModAudioName("CUE_7", pre, n) && pre == "cue" && n == 7);
    expect("code_a01404 -> code 0xA01404", parseModAudioName("code_a01404", pre, n) && pre == "code" && n == 0xA01404);
    expect("track03 -> track 3", parseModAudioName("track03", pre, n) && pre == "track" && n == 3);
    expect("cue12a is not a name", !parseModAudioName("cue12a", pre, n));
    expect("gunshot is not a name", !parseModAudioName("gunshot", pre, n));
    expect("cue is not a name", !parseModAudioName("cue", pre, n));

    std::error_code ec;
    const fs::path root = fs::temp_directory_path() / "hotd_modaudio_test";
    fs::remove_all(root, ec);
    for (const char* d : {"a/sounds", "a/music", "b/sounds", "b/music/sub"}) fs::create_directories(root / d, ec);
    auto touch = [&](const char* f) { std::ofstream(root / f) << "x"; };
    touch("a/sounds/cue12_a.wav");
    touch("a/sounds/code_A01404.ogg");
    touch("a/sounds/notes.txt");
    touch("a/sounds/oops.wav");
    touch("a/music/track03.ogg");
    touch("b/sounds/cue12_b.wav");
    touch("b/sounds/cue30.wav");
    touch("b/music/sub/track03.mp3");
    touch("b/music/sub/track9.mp3");
    setModAudioDirs({(root / "a").string(), (root / "b").string()});
    auto leaf = [](const std::string& p) { return fs::path(p).filename().string(); };
    expect("two mods: the higher one's cue 12", leaf(modSoundFile(12, 0)) == "cue12_a.wav");
    expect("a cue only the lower mod has", leaf(modSoundFile(30, 0)) == "cue30.wav");
    expect("the arcade code's file wins over the cue's", leaf(modSoundFile(12, 0xA01404)) == "code_A01404.ogg");
    expect("an unknown code falls back to the cue", leaf(modSoundFile(12, 0xA09999)) == "cue12_a.wav");
    expect("no file for cue 99", modSoundFile(99, 0).empty());
    expect("the higher mod's track 3", leaf(modMusicFile(3)) == "track03.ogg");
    expect("the lower mod's track 9 (in a sub-folder)", leaf(modMusicFile(9)) == "track9.mp3");
    int sounds = 0, songs = 0;
    modAudioCounts(sounds, songs);
    expect("counts: 3 sounds, 2 songs", sounds == 3 && songs == 2);
    // h2play: ch<C>_track<NN>: Chapter C only (HOTD1 plays its title song again as the Magician is made, Chapter 4)
    touch("b/music/ch4_track02_resurrection.wav");
    setModAudioDirs({(root / "a").string(), (root / "b").string()});
    expect("track 2 in Chapter 4: its own file", leaf(modMusicFile(2, 4)) == "ch4_track02_resurrection.wav");
    expect("track 2 elsewhere: none", modMusicFile(2).empty() && modMusicFile(2, 1).empty());
    expect("track 3 in Chapter 4: the plain file", leaf(modMusicFile(3, 4)) == "track03.ogg");
    expect("no menu song", modMenuSong().empty());
    touch("b/music/menu_dawn.wav");
    touch("b/music/menuet.wav");   // (no menu song: no separator)
    setModAudioDirs({(root / "a").string(), (root / "b").string()});
    expect("the menu's song", leaf(modMenuSong()) == "menu_dawn.wav" && modMusicFile(12).empty());
    setModAudioDirs({});
    expect("mods Off: no menu song", modMenuSong().empty());
    expect("mods Off: nothing replaced", !modAudioAny() && modSoundFile(12, 0).empty() && modMusicFile(3).empty());
    fs::remove_all(root, ec);
    return failed;
}

} // namespace hotd

namespace hotd {
// rigchars: a mod character's cries under codes of their own (game/modchars.h); "" takes the code out
void registerModCode(uint32_t code, const std::string& path)
{
    std::lock_guard<std::mutex> lk(gMu);
    if (path.empty()) gCode.erase(code);
    else gCode[code] = path;
}
} // namespace hotd
