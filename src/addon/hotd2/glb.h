// HOTD2 add-on: a small glTF 2.0 binary writer (buffers, accessors, meshes, one skin, animations, embedded PNGs): what
// the pack members need. Our own code.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace hotd::hotd2 {

class Glb {
public:
    static constexpr int kFloat = 5126, kUByte = 5121, kUShort = 5123, kUInt = 5125;
    static constexpr int kArrayBuffer = 34962, kIndexBuffer = 34963;

    // `count` elements of `comps` numbers (1, 2, 3, 4 or 16); returns the accessor's index
    int floats(const float* v, size_t count, int comps, int target = 0, bool minmax = false);
    int shorts(const uint16_t* v, size_t count, int comps, int target = 0);
    int uints(const uint32_t* v, size_t count, int target = 0);
    int ubytes(const uint8_t* v, size_t count, int comps, int target = 0);
    int image(const std::vector<uint8_t>& png, const std::string& name);   // returns the image's index
    // one object (its JSON text, without braces) in a top-level array; returns its index
    int add(const char* array, const std::string& body);
    std::vector<int> scene;   // the scene's root nodes

    std::vector<uint8_t> bytes() const;
    bool write(const std::string& path, std::string& err) const;

    static std::string num(double v);
    static std::string str(const std::string& s);                      // quoted and escaped
    static std::string list(const std::vector<int>& v);               // [1,2]
    static std::string nums(const double* v, size_t n);               // [1,2.5]

private:
    int view(const void* data, size_t n, int target);
    int accessor(int bufferView, int type, size_t count, int comps, const std::string& extra);
    std::vector<uint8_t> bin_;
    std::vector<std::pair<std::string, std::vector<std::string>>> arrays_;
};

} // namespace hotd::hotd2
