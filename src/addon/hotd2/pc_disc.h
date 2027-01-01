// HOTD2 add-on: the files of HOTD2's PC version straight from an image of its CD (.iso / .img, or .bin / .cue), without
// installing: out of its installer's cabinet (cabinet.h), else a loose file of the disc. Read only. Our own code.
#pragma once

#include "addon/hotd2/cabinet.h"
#include "util/disc_image.h"

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace hotd::hotd2 {

class PcDisc {
public:
    // false: not an image with HOTD2's PC program (Hod2.exe at its root)
    bool open(const std::string& path, std::string& err);
    // `rel` lower case with forward slashes ("tex/scr_common.bin"). Microsoft's cabinet does not say the folders: a name
    // it holds twice with different content is not given, unless one of them has a CRC-32 in `accept`.
    std::optional<std::vector<uint8_t>> read(const std::string& rel, const std::vector<uint32_t>& accept = {}) const;

private:
    std::shared_ptr<disc::Volume> volume_;
    std::map<std::string, disc::Volume::File> files_;   // lower-case path on the disc
    std::unique_ptr<Cabinet> cab_;
    bool folders_ = false;                              // the cabinet's names carry folders
    ReadAt opened(const std::string& name) const;       // a file of the disc ({} not there)
};

} // namespace hotd::hotd2
