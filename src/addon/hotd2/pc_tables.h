// HOTD2 add-on: where the PC version's program keeps its tables (virtual addresses), for its two builds. The English /
// European one has them where GitFist's HOTD2RE (MIT, notes/formats.md) lists them; the Japanese one a fixed amount
// lower for each group (found by content). Only these facts; nothing of HOTD2's is in here.
#pragma once

#include <cstdint>

namespace hotd::hotd2 {

struct PcTables {
    uint32_t texNames, polNames, motNames;          // char*[n]
    uint32_t texDescs, texCounts;                   // desc*[file] {s16 w, h, u32 format, offset, id}, s16[file]
    uint32_t polOfModel, polIdLists, polIdCounts;   // s16[model id], s16*[file], s16[file]
    uint32_t motIds, motCounts;                     // s16*[n], s16[n]
    uint32_t ticks;                                 // s16[motion id], 60 Hz ticks
    uint32_t bodyTypes;                             // Node*[kPcBodyTypes]: the body type table
    uint32_t beltLists;                             // {u32 n, rows}*[kPcBodyTypes]
    uint32_t beltSwitch;                            // u8 case of body type 14 + i
    uint32_t beltCases[6];                          // s32[5] per belt, per case
    uint32_t recapSections, recapObjects;           // the recap stage: u16[12] object numbers a section, u32[8] model ids
};

constexpr int kPcBodyTypes = 0x5B;

constexpr PcTables kPcJapanese = {
    0x4D0410, 0x4CFEF4, 0x4D0B00, 0x55A980, 0x55B070, 0x4E738C, 0x4E6924, 0x4E7014, 0x4E1AEC, 0x4E1BB4, 0x4DF780,
    0x4DF3E0, 0x52DCA0, 0x419A90, {0x4EC2E0, 0x4EC448, 0x4EC718, 0x4EC5B0, 0x4EC880, 0x4EC178}, 0x575754, 0x57582C};
constexpr PcTables kPcEnglish = {
    0x4D1410, 0x4D0EF4, 0x4D1B00, 0x55B9B8, 0x55C0A8, 0x4E83B4, 0x4E794C, 0x4E803C, 0x4E2B14, 0x4E2BDC, 0x4E07D0,
    0x4E0430, 0x52ED08, 0x419860, {0x4ED348, 0x4ED4B0, 0x4ED780, 0x4ED618, 0x4ED8E8, 0x4ED1E0}, 0x576754, 0x57682C};

} // namespace hotd::hotd2
