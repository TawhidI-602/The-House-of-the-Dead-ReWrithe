// HOTD2 add-on: members that are sounds taken from the cartridge's sample packs (HOD2DAT_<bank>.bin): a table of files,
// each one sample of a bank, written as a mono 16-bit WAV at the rate the game plays it. Which sample is which was found by
// comparing sound waves (tools, not shipped); the rate is in the packs' tone data and listed with it.
#pragma once

#include "addon/hotd2/import.h"

#include <filesystem>
#include <string>
#include <vector>

namespace hotd::hotd2 {

struct SoundFile {
    const char* file;      // the member's sounds\<file>.wav
    const char* bank;      // HOD2DAT_<bank>.bin
    int index;             // sample in it
    int rate;
    std::string caption;   // sounds\<file>.txt when not empty
};

// writes `root`\sounds\ and `root`\mod.ini (`ini`)
BuildResult soundMember(const Cart& cart, const std::filesystem::path& root, const std::vector<SoundFile>& files,
                        const std::string& ini, const Progress& progress, std::string& err);

} // namespace hotd::hotd2
