// The player's own choice of the music of each chapter, the bosses, the Magician and the ending credits (docs/modding/music.md "The easy
// way"): one setting a slot (LaunchConfig::songPick), and what it plays. A value is "" (Default: the game's own),
// "game:<cue>" (a song of the game, cues 8..22), "hotd2:<file name>" (an On HOTD2 mod's song) or "own:<file name>" (a
// file of the game folder's Custom Soundtracks). Only what this PC plays: nothing here reaches the game's state.
#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace hotd::game {

constexpr int kSongSlots = 9;   // 0-3 Chapter 1-4, 4 the ending credits, 5 the bosses, 6 the Magician's intro, 7 the Magician, 8 the menu
constexpr int kMenuSongSlot = 8;   // (no arcade code of its own: the front end plays it)
constexpr int kSongSlotOrder[kSongSlots] = {8, 0, 1, 2, 3, 5, 6, 7, 4};   // as the menu lists them
constexpr const char* kSongFolder = "Custom Soundtracks";

// makes the folder when it is missing, with its README.txt (packages come with it: Custom Soundtracks\README.txt);
// false: it cannot be made
bool ensureSongFolder(const std::string& folder);
extern const char* const kSongFolderReadme;

const char* songSlotName(int slot);       // the menu row's name
const char* songSlotKey(int slot);        // the launcher.ini key
int songSlotDefaultCue(int slot);         // the PC cue of the slot's own song
// the slot whose own song the arcade code starts (-1: none). chapter: the one being played, 1-4 (0: outside play,
// where only the ending's song counts)
int songSlotOfCode(uint32_t arcadeCode, int chapter);

struct SongSources {
    std::string folder;                                           // the Custom Soundtracks folder (need not exist), UTF-8
    std::vector<std::pair<std::string, std::string>> hotd2Mods;   // (folder, name) of the On HOTD2 mods
};
// name: its official title (the Jukebox's), or the file's; tab: 0 HOTD1, 1 HOTD2, 2 the player's own; where: where its
// game plays it ("Chapter 5, Dawn"; "": not said)
struct SongEntry { std::string value, name; int tab = 0; std::string where; };
// every pick there is, in the list's order (without Default): the game's songs, the HOTD2 mods', the player's files
std::vector<SongEntry> songList(const SongSources& from);
// the list as the menu shows it (user 2026-12-26: "just organize them logically", "menu/attract should be first"): each game's
// attract song, its chapters in order, its boss themes, then chapter clear, game over, the credits, name entry; the unused and unknown ones last; the
// player's files by name
std::vector<SongEntry> songMenuList(const SongSources& from);
// what a value plays: a game song (cue), a file, or nothing (both empty): Default, or `missing` (a pick that is gone)
struct SongTarget {
    int cue = 0;
    std::string file;
    bool missing = false;
};
SongTarget songTarget(const std::string& value, const SongSources& from);
// the main menu's song: the pick, else (Default, or a pick that is gone) `modSong`, an On mod's own menu song ("" none)
SongTarget menuSongTarget(const std::string& pick, const std::string& modSong, const SongSources& from);
std::string songShownName(const std::string& value, const SongSources& from);   // "" for Default

} // namespace hotd::game
