// HOTD2 add-on: what the importer needs of HOTD1, read from the player's own HOTD1 files by the engine's own loaders
// (hotd1_engine.cpp). The importer itself knows only this interface; no HOTD1 data is in the library.
// Spaces and numbers are the engine's export's (hotd --export-all): a model's triangles in its own space, the body
// trees and motion angles as the game's tables hold them.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace hotd::hotd2 {

struct H1Material {
    std::string name;             // as the export names it: tex_<texture id>-c<palette entry> or colour_<rrggbb>
    int width = 0, height = 0;    // 0: untextured, `rgb` is its color
    std::vector<uint8_t> rgba;    // as the export writes the picture, top row first
    float rgb[3] = {1, 1, 1};
};

struct H1Triangle {
    float p[3][3] = {};
    float uv[3][2] = {};          // as the export's OBJ "vt": v from the bottom
    int material = 0;
};

struct H1Model {
    uint32_t id = 0;
    std::string name;
    std::vector<H1Triangle> tris;
    std::vector<H1Material> materials;
};

struct H1Picture {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;    // top row first
};

struct H1Node {
    uint32_t model = 0;           // object ID drawn here (0: a joint only)
    float offset[3] = {};         // from the parent, in the table's sign (z is negated when posed)
    int joint = 0;                // index of its angle triple in a frame
    int parent = -1;              // node index; node 0 is the root
};

struct H1Frame {
    float root[3] = {};
    std::vector<std::array<int16_t, 3>> angles;
};

class Hotd1Data {
public:
    virtual ~Hotd1Data() = default;

    // every model of the four chapters, in the export's order (chapter, then ID); null / 0: none
    virtual const std::vector<uint32_t>& modelIds() = 0;
    virtual const H1Model* model(uint32_t id) = 0;
    virtual uint32_t modelId(const std::string& name) = 0;

    // one of the arcade's 2D sprites (the game's table); false: none
    virtual bool sprite(uint32_t id, H1Picture& out) = 0;

    virtual int bodyCount() const = 0;
    virtual const std::vector<H1Node>& body(int body) const = 0;   // depth first
    virtual int bodyJoints(int body) const = 0;

    virtual int motionCount() const = 0;
    virtual int motionFrames(int motion) const = 0;   // 0: no such motion
    virtual int motionJoints(int motion) const = 0;   // 0: unknown
    virtual H1Frame frame(int motion, int index) const = 0;   // index from 0; needs motionJoints > 0
};

} // namespace hotd::hotd2
