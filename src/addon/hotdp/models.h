// HOTD1 prototype add-on: the prototype's models that differ from the final game's (Cyril's axe, ...), read from the
// player's dump and written as model pack members (.glb + PNG pictures, docs/modding/models.md). Our own code. The
// table of which models, the address of the prototype's tables and the final game's palette entry numbers are facts
// measured on both games; no data of either is in here.
#pragma once

#include "addon/hotdp/source.h"

#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace hotd::hotdp {

// where the prototype keeps what a model needs (the unit tests use a small made-up layout)
struct ModelLayout {
    uint32_t modelTable = 0xC5D210;   // main_data: 16 bytes a model, the record of ID n at (n - 2)
    uint32_t lumaTable = 0xC8EB40;    // main_data: 128 curves x 128 entries
    uint32_t rowLists = 0x820D0;       // maincpu: + 4 x area: the pointer to that area's 14 colour ramps
    std::array<uint32_t, 4> palettes{0x7A978, 0x7AB02, 0x7AD36, 0x7ADC8};   // maincpu: records 0..3 (u16 count, colours)
};

// one replaced model
struct ModelSwap {
    const char* member;
    uint16_t id;        // the game's model
    uint16_t proto;     // the prototype's; 0: the game's own again
    int area;           // the texture block and palette record of its creature
    std::vector<uint16_t> own;   // the palette entries the game's model uses (its colours)
};
const std::vector<ModelSwap>& modelSwaps();

struct Polygon {
    int corners = 0;            // 3 or 4, in the game's order (triangles 0 1 2 and 0 2 3)
    float pos[4][3]{};
    float normal[3]{};
    float uv[4][2]{};           // texels
    uint16_t header[4]{};
};
// the palette entries blood is drawn in: the prototype's own red (4), and 1023, which the final game sets to the player's
// blood colour (it moved the prototype's entry 4 parts there)
constexpr bool bloodEntry(int entry) { return entry == 4 || entry == 1023; }

bool decodeModel(const Regions& r, uint32_t protoId, std::vector<Polygon>& out, const ModelLayout& layout = {});

// true when the regions hold the prototype's model table (the unit tests' made-up programs do not)
bool hasModels(const Regions& r, const ModelLayout& layout = {});

// `dir`: the member's folder. Writes models\*.glb, their pictures and adds the [model] sections to `sections`
bool writeModels(const Regions& r, const std::string& member, const std::filesystem::path& dir, std::string& sections,
                 std::string& err, const ModelLayout& layout = {});

} // namespace hotd::hotdp
