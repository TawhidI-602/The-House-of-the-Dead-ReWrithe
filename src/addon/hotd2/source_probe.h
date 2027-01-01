// HOTD2 add-on: what the player gave the setup (a zip, a folder, a file), found out by itself, and what is wrong with
// it as a code with its numbers; the setup's page turns the code into a sentence. The files are only read. Our own code.
#pragma once

#include "addon/hotd2/cart.h"

#include <string>
#include <vector>

namespace hotd::hotd2 {

enum class SourceProblem {
    None,          // complete and supported: ready to build
    NotFound,      // no such file or folder
    Hotd1,         // the first game's arcade set
    PcVersion,     // the PC version of HOTD2 (the arcade's files are needed)
    DamagedZip,    // the zip cannot be read
    ZipInZip,      // the zip holds zips, not the chips
    Damaged,       // chips with the right names and other bytes (damaged or a different dump)
    Missing,       // some chips are missing
    OtherSet,      // another region's program, not supported
    NotHotd2,      // nothing of HOTD2 found
    Archive,       // a .7z / .rar: not opened here (only .zip and CD images are read)
};

struct SourceReport {
    SourceProblem problem = SourceProblem::NotHotd2;
    int count = 0;                    // Missing / Damaged: how many files
    std::vector<std::string> files;   // Missing: their names (MAME's); Damaged: the first names
    std::string set;                  // OtherSet: its MAME name
    std::string detail;               // the reader's own words, for the log
    bool ok() const { return problem == SourceProblem::None; }
};

// Reads `path` into `cart` (a fresh one) and says what it is. A HOTD2 clone set without the parent's data chips also
// looks in "hotd2.zip" beside it.
SourceReport probeSource(const std::string& path, Cart& cart);

// the PC version of HOTD2 by its look (Hod2.exe in the folder, up to 3 folders down, or in the zip); its files are
// checked by checkPc (pc_source.h)
bool looksPcVersion(const std::string& path);

// hotd2.zip beside the player's HOTD1 arcade zip or folder ("" none): the setup offers it
std::string hotd2Beside(const std::string& hotd1Arcade);

} // namespace hotd::hotd2
