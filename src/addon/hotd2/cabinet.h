// HOTD2 add-on: the installer cabinets of HOTD2's PC CDs, read in place (only the files asked for are unpacked):
// Microsoft's (MSZIP; the English / European disc's DATA.CAB, format as in Microsoft's [MS-CAB]) and InstallShield's
// (the Japanese disc's DATA1.HDR + DATA2.CAB; format as read by unshield, David Eriksson, MIT). Our own code. No
// installer or program of the disc is ever run.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace hotd::hotd2 {

// n bytes of a file from byte `off`; false: not all there
using ReadAt = std::function<bool(uint64_t off, uint8_t* out, size_t n)>;

constexpr uint64_t kBiggestCabFile = 64ull << 20;   // (no file the importer uses is near this)

class Cabinet {
public:
    virtual ~Cabinet() = default;
    // lower-case, '/', as the cabinet stores them
    const std::vector<std::string>& names() const { return names_; }
    // file i of names(), unpacked; nullopt: damaged or a form not read here
    virtual std::optional<std::vector<uint8_t>> read(size_t i) const = 0;

protected:
    std::vector<std::string> names_;
};

// a Microsoft cabinet (stored or MSZIP folders, one cabinet); null: not one
std::unique_ptr<Cabinet> openMsCab(ReadAt cab);
// an InstallShield 6 or later cabinet: the whole header file, and its volume n (DATAn.CAB; empty: not there)
std::unique_ptr<Cabinet> openIsCab(std::vector<uint8_t> header, std::function<ReadAt(int volume)> volume);

} // namespace hotd::hotd2
