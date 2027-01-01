// HOTD2 add-on: the music-hotd2 pack member, rendered from the cartridge (import.cpp calls it).
#pragma once

#include "addon/hotd2/import.h"
#include "addon/hotd2/pc_source.h"

#include <filesystem>

namespace hotd::hotd2 {

// `root`: the member's folder. Writes mod.ini, music\ (HOTD1's track names) and jukebox\ (every arcade song).
BuildResult musicMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress, std::string& err);

// adds the recap's song, which only the PC version has, to a built member's jukebox\ (a copy of the player's own file)
bool addPcRecapSong(const PcSource& pc, const std::filesystem::path& member, std::string& err);
// the same for the songs of the PC version's own modes (item select, training, Boss Mode, rankings); one its copy lacks is
// left out
bool addPcModeSongs(const PcSource& pc, const std::filesystem::path& member, std::string& err);

} // namespace hotd::hotd2
