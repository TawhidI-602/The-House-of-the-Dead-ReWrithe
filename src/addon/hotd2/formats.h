// HOTD2 add-on, step 3: HOTD2's data formats (the same on the NAOMI cartridge and in the PC port): textures, models
// (pol), the PowerVR render state of a material, skeleton node trees and motions. Port of the prototype's hod2data.py
// decoders. Formats as documented by GitFist's HOTD2RE (MIT, notes/formats.md) and Tenome's Typing of the Dead EX (MIT);
// our own code.
#pragma once

#include "addon/hotd2/cart.h"

#include <array>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace hotd::hotd2 {

// ---------------------------------------------------------------- textures
struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;   // top row first
};

// Dreamcast twiddle index: y in the even bits, x in the odd bits (12 bits each)
uint32_t twiddle(uint32_t x, uint32_t y);

// Descriptor `d`'s picture in a decoded tex file. Format bits 0-2: 0 ARGB1555, 1 RGB565, 2 ARGB4444; bits 8-15 layout:
// 0x01 / 0x0D twiddled (square blocks of min(w, h) along the long side), 0x03 VQ (2 KB codebook of 2 x 2 blocks +
// twiddled indices), 0x05 4-bit / 0x07 8-bit palette (`palette`, ARGB1555; none: a grey ramp), 0x09 linear. Rows are
// stored bottom-up (flipped here). nullopt: an unknown format or too few bytes.
std::optional<Image> decodeTexture(const uint8_t* buf, size_t size, const TexDesc& d, const std::vector<uint16_t>* palette);

// ---------------------------------------------------------------- models
struct Vertex {
    float v[8];   // x y z, nx ny nz, u v
};
struct Strip {
    uint32_t ctrl = 0;
    bool list = false;           // triangle list (ctrl & 8), else a strip
    std::vector<Vertex> verts;
    std::vector<uint32_t> at;    // each corner's vertex, bytes from the model's root (the belts name corners so)
};
struct Chunk {
    bool hasWords = false;       // false: strips before any material (no render state)
    std::array<uint32_t, 20> words{};
    int64_t texture = -1;        // descriptor index in the same-named tex file, or -1
    std::array<float, 4> diffuse{1, 1, 1, 1};   // r g b a
    std::vector<Strip> strips;
};
struct Model {
    uint32_t flags = 0;
    std::array<float, 4> sphere{};
    std::vector<Chunk> chunks;
};
struct PolEntry {
    uint32_t start = 0, end = 0, root = 0;
    bool flag = false;
};

// the model blocks of a decoded pol file ((count + 1) entries {u32 start | flag << 31, u32 root}, the last start = size)
std::vector<PolEntry> polEntries(const std::vector<uint8_t>& d);
// one model (root block at `root`, commands up to `end`); nullopt when it reads outside the file
std::optional<Model> parseModel(const std::vector<uint8_t>& d, uint32_t root, uint32_t end);

// a material's render state from its PowerVR TSP word (word 2): source / destination blend, use alpha, ignore texture
// alpha, shading
struct BlendMode {
    enum Kind { Opaque, Blend, Add } kind = Opaque;
    double alpha = 1.0;          // the material alpha the hardware multiplies in (rounded to 3 places), else 1
    bool ignoreTexAlpha = true;
    bool operator<(const BlendMode& o) const;
    bool operator==(const BlendMode& o) const { return kind == o.kind && alpha == o.alpha && ignoreTexAlpha == o.ignoreTexAlpha; }
};
BlendMode blendMode(const Chunk& c);
const char* blendName(BlendMode::Kind k);   // "opaque", "blend", "add"
// the picture as HOTD2 draws it: color times the tint; alpha 255 where the chunk ignores it (opaque, ignore texture alpha)
void applyRenderAlpha(Image& img, const std::array<double, 3>& tint, const BlendMode& mode);

// the triangles of a strip or list, as the prototype orders them (odd strip triangles: first two swapped)
std::vector<std::array<const Vertex*, 3>> stripTriangles(const Strip& s);

// ---------------------------------------------------------------- memory images (skeletons live in a program's data)
// A read-only address space: a PE file (Hod2.exe) or a flat block at a base address (the cartridge's data block).
class MemView {
public:
    virtual ~MemView() = default;
    // the bytes at virtual address va (n of them), nullptr if not all inside
    virtual const uint8_t* at(uint64_t va, size_t n) const = 0;
    bool valid(uint64_t va) const { return at(va, 1) != nullptr; }
};

class FlatView : public MemView {
public:
    FlatView(const uint8_t* data, size_t size, uint64_t base) : d_(data), n_(size), base_(base) {}
    const uint8_t* at(uint64_t va, size_t n) const override
    {
        return va >= base_ && va - base_ + n <= n_ ? d_ + (va - base_) : nullptr;
    }
    uint64_t base() const { return base_; }
    size_t size() const { return n_; }

private:
    const uint8_t* d_;
    size_t n_;
    uint64_t base_;
};

// ---------------------------------------------------------------- skeletons
// node {u32 model id (0 none), f32 offset[3], u32 flags, s16 rotation slot, s16 child count, u32 child pointers}
struct SkelNode {
    uint32_t model = 0;
    std::array<float, 3> offset{};
    uint32_t flags = 0;
    int slot = 0;
    int parent = -1;
    uint64_t va = 0;
};
// the tree at `root`, depth first (nodes[0] the root); false (err) on a bad pointer, depth > 64 or > 512 nodes
bool readSkeleton(const MemView& m, uint64_t root, std::vector<SkelNode>& out, std::string& err);
// roots of node trees in [lo, hi) (every 4 bytes) with >= 2 nodes and a drawn model, whose models are in `validModels`
// (0 = none is always allowed), offsets |v| <= 1000, <= 8 children, slots 0..127, children inside [lo, hi)
std::vector<uint64_t> findNodeTrees(const MemView& m, uint64_t lo, uint64_t hi, const std::set<uint32_t>& validModels);

// ---------------------------------------------------------------- motions
// one motion: u32 frame count, then frames (30 Hz) of align4(12 + 6 n) bytes: f32 root[3], s16 rot[n][3]
struct Motion {
    int frames = 0, nodes = 0;
    std::vector<float> root;     // frames x 3
    std::vector<int16_t> rot;    // frames x nodes x 3 (0x10000 = 360 degrees)
};
std::optional<Motion> parseMotion(const uint8_t* block, size_t size);

} // namespace hotd::hotd2
