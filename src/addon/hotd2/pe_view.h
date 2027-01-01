// HOTD2 add-on: a read-only view of the HOTD2 PC port's Hod2.exe (a PE image): virtual address -> file bytes, the
// data tables the converter needs (pc_tables.h). Never run, only read. Port of the prototype's exe.py.
#pragma once

#include "addon/hotd2/formats.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace hotd::hotd2 {

class PeView : public MemView {
public:
    struct Section {
        std::string name;
        uint32_t vsize = 0, va = 0, rsize = 0, roff = 0;
    };
    bool load(const std::string& path, std::string& err);
    bool parse(std::vector<uint8_t> blob, std::string& err);   // (tests: a made-up image)

    // the file offset of va; nullopt outside every section or in its zero-filled tail (bss)
    std::optional<uint64_t> off(uint64_t va) const;
    const uint8_t* at(uint64_t va, size_t n) const override;

    uint32_t u32(uint64_t va) const;   // 0 when outside
    int16_t s16(uint64_t va) const;
    uint16_t u16(uint64_t va) const;
    // the C string at va (Shift-JIS bytes kept as they are)
    std::string cstr(uint64_t va) const;
    // the file name the pointer table entry `table + 4 n` points to, if it ends in .bin / .BIN ("" otherwise)
    std::string nameAt(uint64_t table, int n) const;

    uint64_t base() const { return base_; }
    const std::vector<Section>& sections() const { return sections_; }
    const std::vector<uint8_t>& blob() const { return blob_; }

private:
    std::vector<uint8_t> blob_;
    uint64_t base_ = 0;
    std::vector<Section> sections_;
};

} // namespace hotd::hotd2
