#include "game/song_pick.h"

#include "game/jukebox.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace hotd::game {

namespace {

namespace fs = std::filesystem;

std::string utf8(const fs::path& p)
{
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}

fs::path path8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }

std::string lower(std::string s)
{
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// the player's songs: the folder's and its folders' (one level), named "file" or "folder/file", by that name
struct Own {
    std::string name;
    fs::path path;
};

std::vector<Own> ownFiles(const std::string& folder)
{
    std::vector<Own> out;
    if (folder.empty())
        return out;
    auto scan = [&out](const fs::path& dir, const std::string& prefix, auto&& sub) -> void {
        std::error_code ec;
        for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code e;
            const std::string name = utf8(it->path().filename()), ext = lower(utf8(it->path().extension()));
            if (it->is_directory(e)) {
                if (prefix.empty())
                    sub(it->path(), name + "/", sub);
            } else if (it->is_regular_file(e) && (ext == ".mp3" || ext == ".ogg" || ext == ".wav"))
                out.push_back({prefix + name, it->path()});
        }
    };
    scan(path8(folder), "", scan);
    std::sort(out.begin(), out.end(), [](const Own& a, const Own& b) { return lower(a.name) < lower(b.name); });
    return out;
}

// "folder/file.mp3" -> "folder / file"
std::string ownTitle(const std::string& name)
{
    const size_t slash = name.find('/');
    const std::string file = utf8(path8(slash == std::string::npos ? name : name.substr(slash + 1)).stem());
    return slash == std::string::npos ? file : name.substr(0, slash) + " / " + file;
}

std::vector<JukeboxItem> hotd2Songs(const SongSources& from)
{
    if (from.hotd2Mods.empty())
        return {};
    Jukebox j;
    j.setHotd2Music(from.hotd2Mods);
    return j.list(Jukebox::kPc, Jukebox::kHotd2);
}

std::string fileName(const std::string& path) { return utf8(path8(path).filename()); }

// "game:<cue>" -> the cue, 0: not one
int gameCue(const std::string& value)
{
    if (value.rfind("game:", 0) != 0)
        return 0;
    const int cue = std::atoi(value.c_str() + 5);
    return cue >= 8 && cue <= 22 ? cue : 0;
}

} // namespace

// the same text as the repository's Custom Soundtracks/README.txt, which the packages ship (checked: song_pick tests)
const char* const kSongFolderReadme =
    "CUSTOM SOUNDTRACKS: drop your .mp3, .ogg or .wav files here, with any name.\n"
    "A folder of songs (a whole soundtrack) works too: drop the folder in.\n"
    "Then in the game: Options > Audio, and pick a song for a chapter, the bosses, the Magician or the ending credits.\n"
    "A .wav file must be 16-bit PCM. Songs are heard on your PC only.\n";

bool ensureSongFolder(const std::string& folder)
{
    std::error_code ec;
    if (fs::is_directory(path8(folder), ec))
        return true;
    if (!fs::create_directories(path8(folder), ec))
        return false;
    std::ofstream(path8(folder) / "README.txt") << kSongFolderReadme;
    return true;
}

const char* songSlotName(int slot)
{
    static const char* const k[kSongSlots] = {"Chapter 1 Music", "Chapter 2 Music", "Chapter 3 Music", "Chapter 4 Music",
                                              "Ending Credits Music", "Boss Music", "Magician Intro Music", "Magician Music", "Menu Music"};
    return slot >= 0 && slot < kSongSlots ? k[slot] : "";
}

const char* songSlotKey(int slot)
{
    static const char* const k[kSongSlots] = {"songch1", "songch2", "songch3", "songch4", "songcredits", "songboss", "songmagintro", "songmagician", "songmenu"};
    return slot >= 0 && slot < kSongSlots ? k[slot] : "";
}

int songSlotDefaultCue(int slot)
{
    static const int k[kSongSlots] = {9, 10, 16, 22, 14, 12, 8, 19, 22};
    return slot >= 0 && slot < kSongSlots ? k[slot] : 0;
}

int songSlotOfCode(uint32_t arcadeCode, int chapter)
{
    // 0xA01000 + n = cue 8 + n (the sound test's order); Chapters 3 and 4 have the arcade's other cues too
    switch (arcadeCode) {
    case 0xA01006: return 4;
    case 0xA01004: return chapter > 0 ? 5 : -1;    // (the Chariot, the Hangedman and the Hermit share it)
    case 0xA01000: return chapter == 4 ? 6 : -1;   // (the title's song: in Chapter 4 as the Magician comes up)
    case 0xA0100B:
    case 0xA0100C: return chapter > 0 ? 7 : -1;
    case 0xA01001: return chapter > 0 ? 0 : -1;
    case 0xA01002: return chapter > 0 ? 1 : -1;
    case 0xA01007:
    case 0xA01008: return chapter > 0 ? 2 : -1;
    case 0xA01009:
    case 0xA0100A:
    case 0xA0100E: return chapter > 0 ? 3 : -1;
    default: return -1;
    }
}

std::vector<SongEntry> songList(const SongSources& from)
{
    std::vector<SongEntry> out;
    for (int cue = 8; cue <= 22; ++cue)
        out.push_back({"game:" + std::to_string(cue), Jukebox::songName(cue), 0, Jukebox::songPlace(cue)});
    for (const JukeboxItem& it : hotd2Songs(from))
        out.push_back({"hotd2:" + fileName(it.file), it.title, 1, it.place});
    for (const Own& o : ownFiles(from.folder))
        out.push_back({"own:" + o.name, ownTitle(o.name), 2, {}});
    return out;
}

std::vector<SongEntry> songMenuList(const SongSources& from)
{
    const auto rank = [](const SongEntry& e) {
        const auto has = [&e](const char* w) { return e.name.find(w) != std::string::npos; };
        if (e.tab == 2)
            return 0;
        if (e.name.rfind("Chapter ", 0) == 0 && e.name.size() > 9 && e.name[9] == ':')
            return e.name[8] - '0';
        static const std::pair<const char*, int> k[] = {{"Unused", 40},     {"Boss Theme", 20}, {"Magician", 21},   {"Emperor", 22},
                                                        {"Attract", 0},     {"Advertise", 0},   {"Chapter Clear", 31}, {"Game Over", 32},
                                                        {"Staff Roll", 33}, {"Credits", 33},    {"High Score", 34}, {"Name Entry", 34}};
        for (const auto& [w, n] : k)
            if (has(w))
                return n;
        return 50;
    };
    std::vector<SongEntry> out = songList(from);
    std::stable_sort(out.begin(), out.end(), [&](const SongEntry& a, const SongEntry& b) {
        return a.tab != b.tab ? a.tab < b.tab : rank(a) < rank(b);
    });
    return out;
}

SongTarget songTarget(const std::string& value, const SongSources& from)
{
    SongTarget t;
    if (value.empty())
        return t;
    if ((t.cue = gameCue(value)) != 0)
        return t;
    if (value.rfind("own:", 0) == 0) {
        const std::string name = value.substr(4);
        for (const Own& o : ownFiles(from.folder))
            if (o.name == name)
                t.file = utf8(o.path);
    } else if (value.rfind("hotd2:", 0) == 0) {
        for (const JukeboxItem& it : hotd2Songs(from))
            if (t.file.empty() && fileName(it.file) == value.substr(6))
                t.file = it.file;
    }
    t.missing = t.file.empty();
    return t;
}

SongTarget menuSongTarget(const std::string& pick, const std::string& modSong, const SongSources& from)
{
    SongTarget t = songTarget(pick, from);
    if (t.cue == 0 && t.file.empty())
        t.file = modSong;
    return t;
}

std::string songShownName(const std::string& value, const SongSources& from)
{
    if (value.empty())
        return {};
    if (const int cue = gameCue(value))
        return Jukebox::songName(cue);
    if (value.rfind("hotd2:", 0) == 0)
        for (const JukeboxItem& it : hotd2Songs(from))
            if (fileName(it.file) == value.substr(6))
                return it.title;
    return ownTitle(value.substr(value.find(':') + 1));
}

} // namespace hotd::game
