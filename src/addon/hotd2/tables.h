// HOTD2 add-on: the cartridge program's tables (offsets in cart.cpp's ProgramTables), every read bounds-checked: a
// table that points outside comes back empty, never a crash. Found by searching for the PC port's values (2026-12-24,
// docs/hotd2_addon.md). Our own code.
#pragma once

#include "addon/hotd2/formats.h"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace hotd::hotd2 {

struct FilePart {
    std::string file;   // pol / mot file name
    int index = 0;      // model / block in it
};
struct Attachment {
    int model = 0, node = 0;
};
using DamageBlock = std::array<std::array<int16_t, 6>, 16>;   // model ids, node x stage (1 gone, 0 no more, 2 stub)

class Tables {
public:
    explicit Tables(const Cart& cart);

    std::vector<std::string> polNames() const;   // file n is [n - 1] ("" when broken)
    std::vector<std::string> motNames() const;
    std::vector<int> modelIdsOfFile(int n) const;    // n = 1 based
    std::vector<int> motionIdsOfFile(int n) const;
    std::map<int, FilePart> models() const;          // model id -> pol file, index
    std::map<int, FilePart> motions() const;         // motion id -> mot file, block
    int ticks(int motionId) const;                   // 60 Hz ticks (0 when outside)
    std::vector<Attachment> attachments() const;
    std::vector<DamageBlock> damage() const;

    FlatView block() const;                          // the data block (node trees)
    std::vector<uint64_t> typedRoots() const;        // the typed skeletons' root addresses (NAOMI's type order)
    std::vector<uint64_t> bodyTypeRoots() const;     // the whole body type table (cart.h bodyTypes)
    const ProgramTables& program() const { return t_; }
    const uint8_t* programBytes(uint64_t off, uint64_t n) const { return prog(off, n); }

private:
    const uint8_t* prog(uint64_t off, uint64_t n) const;
    bool pointer(uint64_t off, uint64_t& target) const;   // the pointer at off, as a program offset
    std::vector<std::string> names(uint32_t table, int n) const;
    std::vector<int> list(uint32_t lists, uint32_t counts, int n, int files) const;

    const uint8_t* image_ = nullptr;
    size_t imageSize_ = 0;
    uint32_t programSize_ = 0, programBase_ = 0, blockOffset_ = 0, blockSize_ = 0, blockBase_ = 0;
    ProgramTables t_{};
};

} // namespace hotd::hotd2
