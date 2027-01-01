// HOTD1 prototype add-on: the player's own dump of the prototype (MAME `hotdp`, 25 chips). Chips are matched by CRC32
// (not by name) in a zip, a zip inside a zip, a folder or loose files, and laid out as the game's ROM regions.
// Our own code. Nothing of the game's is in here but the chips' names, sizes and CRCs.
#pragma once

#include "assets/archive.h"

#include <cstdint>
#include <string>
#include <vector>

namespace hotd::hotdp {

struct ChipSpec {
    const char* chip;       // MAME's file name (the region layout is built by it)
    uint32_t size = 0;
    uint32_t crc = 0;
    uint32_t altCrc = 0;    // another accepted dump of the chip (0: none)
};
struct Layout {
    std::vector<ChipSpec> chips;
};
// the real set; the unit tests use small made-up chips with the same names
const Layout& hotdpLayout();

// 16-bit words of a chip pair interleaved, pairs one after the other. textures: both pairs whole (tex1.27 + tex0.25,
// then tex3.28 + tex2.26): NOT the final game's order. Models below ID 0x1280 use each pair's first half, later ones
// the second half of the first pair (private notes; the 2D art uses neither)
struct Regions {
    std::vector<uint8_t> maincpu, main_data, copro, polygons, textures, samples;
};

class Source {
public:
    explicit Source(const Layout& layout = hotdpLayout()) : layout_(&layout), data_(layout.chips.size()) {}
    // a file or an entry's bytes: a chip of the layout (size + CRC) is kept and true returned
    bool offer(const std::string& name, const std::vector<uint8_t>& bytes);
    // a zip (and the zips inside it), a folder (its files and zips, not its folders) or a loose file
    void offerPath(const std::string& path);
    std::vector<std::string> missingChips() const;   // MAME's names
    // files with a chip's name but other bytes, broken zips
    const std::vector<std::string>& problems() const { return problems_; }
    // every chip present; else `err` names each missing chip and what was wrong
    bool finish(std::string& err) const;
    // after finish() said yes
    Regions regions() const;
    const Layout& layout() const { return *layout_; }

private:
    void offerZip(const ZipFile& zip, int depth);
    const Layout* layout_;
    std::vector<std::vector<uint8_t>> data_;   // by layout_->chips index; empty: missing
    std::vector<std::string> problems_;
};

} // namespace hotd::hotdp
