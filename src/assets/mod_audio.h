// Sound and music mods (docs/modding.md "Folder layout"): an On mod's sounds\ and music\ folders replace the game's
// sounds and songs by the IDs the export lists (hotd --export-all). Files only; nothing of the game's is shipped.
//
//   sounds\cue<N>[_label].wav|.ogg     the PC cue N's sample (the export names its files this way: edit, drop in)
//                                       (or cue<N>.remap holding one line "game:<M>": the game's own cue M plays instead)
//   sounds\code_<hex>[_label].wav|.ogg an arcade sound code (e.g. code_A01404): wins over the cue it maps to
//   music\track<NN>[_label].wav|.ogg|.mp3   the PC CD track NN (the arcade board's songs map to a track too)
//   music\ch<C>_track<NN>[_label].*          the same, in Chapter C (1-4) only: a song the game uses in two places
// Several mods: the highest one on the Mods page that has the ID wins. Visual / audio only: nothing here touches the
// game's state, so online co-op needs no matching (each PC hears its own mods).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace hotd {

// the folders of the mods that are On, highest priority first (main.cpp applyMods); re-reads the files
// `referenced`: sound files a mod.ini key names (a [character]'s hurt_sound / death_sound): used by that key, so not warned about for having no cue / code ID
void setModAudioDirs(const std::vector<std::string>& dirs, const std::vector<std::string>& referenced = {});
// launchqa (QA 12-22 #L4): the folders setModAudioDirs takes from the On mods (highest first): each mod's own folder, never a
// pack's (a pack's music\ / sounds\ are its members' category folders: its members are in the list themselves, each On or
// off; scanning the pack read every member's files, a member's jukebox\ songs as unnamed tracks, and an Off member's too)
std::vector<std::string> modAudioDirsOf(const std::vector<struct ModPack>& on);
bool modAudioAny();                                          // some On mod has a sound or a song
std::string modSoundFile(int pcCue, uint32_t arcadeCode);    // "" none; arcadeCode 0: only the cue's
// rigchars: a mod character's cry under a code of its own (game/modchars.h kCodeFirst ..); path "" takes it out. Kept until
// the next setModAudioDirs
void registerModCode(uint32_t code, const std::string& path);
std::string modMusicFile(int track, int chapter = 0);        // "" none; chapter 1-4: being played (ch<C>_track<NN> first), 0 elsewhere
std::string modMenuSong();                                  // a mod's music\menu[_label] (the main menu's own song, on Default); "" none
int splitModTrackChapter(std::string& stem);                 // "ch4_track02_x" -> 4, stem "track02_x"; 0 without one
// counts for the log / the Mods page (sounds, songs)
void modAudioCounts(int& sounds, int& songs);
// the highest On mod's file at this path inside its folder (e.g. "weapons/weapons.ini"); "" none (weapons: Survival / Horde)
std::string modFile(const std::string& rel);

// the file-name rule, for the loader's test: "cue12_gunshot" -> prefix "cue", number 12
bool parseModAudioName(const std::string& stem, std::string& prefix, uint32_t& number);
// hotd --mods-test: that rule and the priority between mods (adds its checks; returns the failures)
int modAudioTest(int& checks);

} // namespace hotd
