// HOTD2 add-on: a HOTD2 model as triangles by material, and the files of the cartridge it needs (its pol file, the
// same-named tex file). The prototype's rules (statics.py / convert.py; UVs as fitpart.py). Our own code.
#pragma once

#include "addon/hotd2/formats.h"
#include "addon/hotd2/tables.h"

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace hotd::hotd2 {

struct Primitive {
    int texture = -1;                  // descriptor in the same-named tex file
    std::array<double, 3> tint{1, 1, 1};
    double diffuseAlpha = 1;
    bool doubleSided = false;
    BlendMode mode;
    std::vector<double> pos;           // x y z per corner (double until written: offsets are added first)
    std::vector<float> nrm, uv;
    size_t corners() const { return pos.size() / 3; }
};

// (u, v) mirrored repeat: TSP word bits 18 / 17
std::array<bool, 2> flipUv(const Chunk& c);
// glTF UVs (v from the top) of one triangle {u v} x 3 moved by whole repeats to start in [0, 1) (mirrored axis: by an
// even number of repeats, so [0, 2))
void cellUv(const double in[6], std::array<bool, 2> flip, float out[6]);
// the model's triangles grouped by (texture, tint, double sided, blend mode), in first-appearance order
std::vector<Primitive> modelMesh(const Model& m);

// the cartridge's volumes, decoded on demand
class CartFiles {
public:
    bool open(const Cart& cart, std::string& err);
    struct Pol {
        std::vector<uint8_t> data;
        std::vector<PolEntry> entries;
    };
    const Pol* pol(const std::string& file);                       // nullptr: no such file
    std::optional<Image> texture(const std::string& file, int index);
    std::optional<std::vector<uint8_t>> motFile(const std::string& file) const;
    const Volume& polVolume() const { return pol_; }
    const Volume& motVolume() const { return mot_; }
    void dropCache() { pols_.clear(), texs_.clear(); }

private:
    const Cart* cart_ = nullptr;
    Volume tex_, pol_, mot_;
    std::map<std::string, std::vector<TexDesc>> descs_;
    std::vector<std::vector<uint16_t>> palettes_;
    std::map<std::string, std::unique_ptr<Pol>> pols_;
    std::map<std::string, std::vector<uint8_t>> texs_;
};

} // namespace hotd::hotd2
