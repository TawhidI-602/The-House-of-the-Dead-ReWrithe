// HOTD2 add-on (docs/hotd2_addon.md), step 1: the player's own HOTD2 NAOMI cartridge dump (MAME `hotd2` and its clones).
// Chips are matched by CRC32 (not by name: split sets keep the data chips in the parent zip), each chip's bytes are
// checked, and the chips are laid out as MAME's `rom_board` region (program at 0 and again at 0x200000, chip icN at
// N * 0x800000, the rest 0xFF). The ISO9660 volumes inside give the files by name (TRANS.TBL); the program's tables give
// the texture descriptors and the two native palettes.
// Layout, tables and volumes: HOTD2RE by GitFist (MIT, tools/import_naomi_visuals.py); CRCs: MAME's naomi.cpp lists.
// Our own code. Nothing of HOTD2's is in here but those facts.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace hotd::hotd2 {

enum class CartSet { None, Hotd2, Hotd2o, Hotd2e, Hotd2p };

// the program's tables (offsets into the program chip = address - kProgramBase); a set without them is recognized only
struct ProgramTables {
    uint32_t texNames = 0;      // char*[texFiles]           tex file names
    uint32_t texCounts = 0;     // u16[texFiles + 1]         descriptor count of file i at (i + 1)
    uint32_t texDescPtrs = 0;   // desc*[texFiles + 1]       descriptor array of file i at (i + 1)
    uint32_t palettes = 0;      // 2 x {u16 format, u16 capacity, u32 colors*, u32 count}
    int texFiles = 0;
    // (tables.h reads these)
    uint32_t motNames = 0;      // char*[motFiles + 1]       mot file names
    uint32_t idLists = 0;       // s16*[texFiles + 1]        model ids of pol file n (n = 1 based)
    uint32_t idCounts = 0;      // s16[texFiles + 1]
    uint32_t motLists = 0;      // s16*[motFiles + 1]        motion ids of mot file n
    uint32_t motCounts = 0;     // s16[motFiles + 1]
    uint32_t ticks = 0;         // s16[motion id]            length in 60 Hz ticks
    uint32_t attach = 0;        // {s16 node, s16 0, s16 model, s16 0, ...}*[attachCount]
    uint32_t damage = 0;        // s16 (*)[16][6] [damageCount]
    uint32_t skeletons = 0;     // address in the data block of Node*[skeletonCount]
    int motFiles = 0, attachCount = 0, damageCount = 0, skeletonCount = 0;
    // (bodies.h, belts.h) the whole table of body types (a type = an index in it; the typed skeletons above are its
    // entries 9 and up) and the belts of each type, in the data block; the belts' joint tables, in the program
    uint32_t bodyTypes = 0, beltTypes = 0;
    uint32_t beltJoints[4] = {};   // cases 5 (all other types), 0, 1, 3
    int bodyTypeCount = 0;
};

struct ProgramSpec {
    CartSet set;
    const char* id;          // MAME set name
    const char* chip;        // MAME's file name (for messages only)
    uint32_t crc;
    bool supported;          // its tables are known
    ProgramTables tables;
};

struct ChipSpec {
    const char* chip;        // MAME's file name (for messages only)
    int slot;                // icN: at slot * chipSize
    uint32_t crc;
};

// What a cartridge is made of. kHotd2Layout() is the real one; the unit tests use small made-up layouts.
struct CartLayout {
    uint32_t programSize = 0;           // the program chip, placed at 0 and again at programSize
    uint32_t chipSize = 0;              // every data chip; chip icN at N * chipSize
    uint32_t imageSize = 0;             // the whole rom_board region (0xFF where no chip is)
    uint32_t programBase = 0;           // the program's load address (its pointers minus this = offset in the chip)
    std::vector<ChipSpec> data;         // shared by every set
    std::vector<ProgramSpec> programs;  // one per set
    uint32_t blockOffset = 0, blockSize = 0, blockBase = 0;   // the data block with the node trees: in the image, at this address
    std::vector<uint32_t> hotd1;        // chips of the first game's arcade set: recognized, to say so
};
const CartLayout& hotd2Layout();

// a file in a cartridge volume: where its bytes are in the image
struct CartFile {
    uint32_t offset = 0, size = 0;
};
using Volume = std::map<std::string, CartFile>;   // file name (TRANS.TBL's, else the ISO name lower-cased) -> bytes

// one texture's descriptor {u16 w, u16 h, u32 format, u32 offset in the decoded tex file, u32 texture id}
struct TexDesc {
    int w = 0, h = 0;
    uint32_t fmt = 0, off = 0, id = 0;
};

class Cart {
public:
    explicit Cart(const CartLayout& layout = hotd2Layout()) : layout_(&layout) {}

    // Offer a file's bytes (a zip entry, a loose chip). A chip of the layout (by size + CRC) is placed in the image and
    // true returned; anything else is ignored (false, `why` says what it was). The same chip twice is fine.
    bool offer(const std::string& name, const uint8_t* data, size_t size, std::string& why);
    // Offer a path: a zip (its entries of a chip's size), a folder (its files and zips, not recursive) or a file.
    // Returns how many chips it gave; `log` gets one line per file looked at.
    int offerPath(const std::string& path, std::vector<std::string>& log);
    // what the offers found wrong: the first game's set, chips with a HOTD2 chip's name but other bytes, unreadable files
    bool sawHotd1() const { return hotd1_; }
    // the data chips still missing after the offers (MAME's names)
    std::vector<std::string> missingChips() const
    {
        std::vector<std::string> out;
        for (size_t i = 0; i < layout_->data.size(); ++i)
            if (i >= have_.size() || !have_[i]) out.push_back(layout_->data[i].chip);
        return out;
    }
    const std::vector<std::string>& problems() const { return problems_; }
    // After the offers: every data chip and a program present, the program a supported set's. `err`: what is missing
    // (each chip by MAME's name and CRC) or the set found but not supported yet.
    bool finish(std::string& err);

    bool ready() const { return ready_; }
    const ProgramSpec* program() const { return program_; }
    const CartLayout& layout() const { return *layout_; }
    CartSet set() const { return program_ ? program_->set : CartSet::None; }
    const std::vector<uint8_t>& image() const { return image_; }
    const uint8_t* bytes(const CartFile& f) const { return image_.data() + f.offset; }
    std::vector<uint8_t>& imageForFuzzing() { return image_; }   // (the test tool only)

    // the files of the ISO9660 volume at image offset `base` (flat root directory); false if there is none
    bool volume(uint32_t base, Volume& out, std::string& err) const;
    // image offsets (every 1 MB) that hold an ISO9660 primary volume descriptor
    std::vector<uint32_t> findVolumes() const;

    // the program's texture descriptors: tex file name -> descriptors (files with none are left out)
    std::map<std::string, std::vector<TexDesc>> textureDescriptors() const;
    // the two native palette banks (ARGB1555): [0] 8-bit textures (layout 0x07), [1] 4-bit (layout 0x05)
    std::vector<std::vector<uint16_t>> palettes() const;

    // the real cartridge's volumes
    static constexpr uint32_t kTexVolume = 0x800000, kCamVolume = 0x4700000, kPolVolume = 0x4800000,
                              kMotVolume = 0x7000000, kSoundVolume = 0x7800000;

private:
    const CartLayout* layout_;
    std::vector<uint8_t> image_;
    std::vector<bool> have_;            // by layout_->data index
    const ProgramSpec* program_ = nullptr;
    const ProgramSpec* programSeen_ = nullptr;   // a recognized program, supported or not
    bool ready_ = false;
    bool hotd1_ = false;
    std::vector<std::string> problems_;
    void wrongChip(const std::string& entry, uint64_t size, uint32_t crc, bool haveCrc);
};

const char* setName(CartSet s);

} // namespace hotd::hotd2
