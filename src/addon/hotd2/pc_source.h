// HOTD2 add-on: the player's own HOTD2 PC version (optional, beside the arcade dump): the installed folder, a zip of it
// or an image of its CD (.iso / .img / .cue, pc_disc.h). It gives
// only what the arcade has not (docs/hotd2_addon.md, "The PC version"). Its files are only read, never run. Only the
// files the importer uses are checked, by their content; anything else in it may be changed. Our own code.
#pragma once

#include "addon/hotd2/formats.h"
#include "assets/archive.h"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace hotd::hotd2 {

class PcDisc;

class PcSource {
public:
    PcSource();
    ~PcSource();
    // finds the game (Hod2.exe) in the folder (up to 3 folders down), in the zip or on the CD image; false: not there
    bool open(const std::string& path, std::string& err);   // (UTF-8)
    // `rel` with forward slashes, any case; nullopt: no such file, or it cannot be read
    std::optional<std::vector<uint8_t>> read(const std::string& rel) const;
    const std::string& path() const { return path_; }
    // open() failed because the zip holds a CD image (to be unpacked first)
    bool zippedImage() const { return zippedImage_; }

private:
    std::string path_, root_;   // root_: the game's folder (a folder on disk, or the prefix inside the zip)
    std::unique_ptr<ZipFile> zip_;
    std::map<std::string, size_t> entries_;   // lower-case name below the prefix -> zip entry
    std::unique_ptr<PcDisc> disc_;            // set for a CD image
    bool zippedImage_ = false;
};

// a file the importer uses, and the content it must have
struct PcNeed {
    const char* file;
    uint32_t crc;    // CRC-32 of the file, or with `tail` of the last `tail` bytes of its decoded (PRS) content
    uint32_t tail;
    uint32_t window = 0;                  // the file holds somewhere `window` bytes with this CRC-32 (findWindow)
    std::vector<PcNeed> otherForm = {};   // another release keeps the same thing as these, all of them
};
// what a build takes from the PC version
const std::vector<PcNeed>& pcNeeds();

// where `data` holds `len` bytes with this CRC-32 (every second byte is tried: tables of 16-bit values)
std::optional<size_t> findWindow(const std::vector<uint8_t>& data, size_t len, uint32_t crc);
// the file is there and has the content (otherForm is not looked at); `there`: false when it is not there at all
bool pcNeedMet(const PcSource& pc, const PcNeed& need, bool* there = nullptr);

struct PcCheck {
    std::vector<std::string> missing, changed;   // file names as in PcNeed
    bool zippedImage = false;                    // nothing was read: the zip holds a CD image
    bool ok() const { return missing.empty() && changed.empty(); }
};
PcCheck checkPc(const PcSource& pc, const std::vector<PcNeed>& needs = pcNeeds());

} // namespace hotd::hotd2
