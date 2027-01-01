// HOTD2 add-on: the GLB writer (glb.h).
#include "addon/hotd2/glb.h"

#include "util/file64.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace hotd::hotd2 {

std::string Glb::num(double v)
{
    if (!std::isfinite(v)) v = 0;   // (JSON has no NaN)
    char b[40];
    std::snprintf(b, sizeof b, "%.9g", v);
    return b;
}

std::string Glb::str(const std::string& s)
{
    std::string o = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\')
            o += '\\', o += char(c);
        else if (c < 0x20 || c >= 0x7F) {
            char b[8];
            std::snprintf(b, sizeof b, "\\u%04x", c);
            o += b;
        } else
            o += char(c);
    }
    return o + "\"";
}

std::string Glb::list(const std::vector<int>& v)
{
    std::string o = "[";
    for (size_t i = 0; i < v.size(); ++i) o += (i ? "," : "") + std::to_string(v[i]);
    return o + "]";
}

std::string Glb::nums(const double* v, size_t n)
{
    std::string o = "[";
    for (size_t i = 0; i < n; ++i) o += (i ? "," : "") + num(v[i]);
    return o + "]";
}

int Glb::add(const char* array, const std::string& body)
{
    for (auto& [name, items] : arrays_)
        if (name == array) {
            items.push_back("{" + body + "}");
            return int(items.size()) - 1;
        }
    arrays_.push_back({array, {"{" + body + "}"}});
    return 0;
}

int Glb::view(const void* data, size_t n, int target)
{
    while (bin_.size() % 4) bin_.push_back(0);
    const size_t at = bin_.size();
    bin_.resize(at + n);
    if (n) std::memcpy(bin_.data() + at, data, n);
    std::string b = "\"buffer\":0,\"byteOffset\":" + std::to_string(at) + ",\"byteLength\":" + std::to_string(n);
    if (target) b += ",\"target\":" + std::to_string(target);
    return add("bufferViews", b);
}

int Glb::accessor(int bufferView, int type, size_t count, int comps, const std::string& extra)
{
    const char* t = comps == 1 ? "SCALAR" : comps == 2 ? "VEC2" : comps == 3 ? "VEC3" : comps == 4 ? "VEC4" : "MAT4";
    return add("accessors", "\"bufferView\":" + std::to_string(bufferView) + ",\"componentType\":" + std::to_string(type) +
                                ",\"count\":" + std::to_string(count) + ",\"type\":\"" + t + "\"" + extra);
}

int Glb::floats(const float* v, size_t count, int comps, int target, bool minmax)
{
    std::string extra;
    if (minmax && count) {
        std::vector<double> lo(v, v + comps), hi(v, v + comps);
        for (size_t i = 0; i < count; ++i)
            for (int c = 0; c < comps; ++c) {
                const double x = v[i * size_t(comps) + size_t(c)];
                if (x < lo[size_t(c)]) lo[size_t(c)] = x;
                if (x > hi[size_t(c)]) hi[size_t(c)] = x;
            }
        extra = ",\"min\":" + nums(lo.data(), lo.size()) + ",\"max\":" + nums(hi.data(), hi.size());
    }
    return accessor(view(v, count * size_t(comps) * 4, target), kFloat, count, comps, extra);
}

int Glb::shorts(const uint16_t* v, size_t count, int comps, int target)
{
    return accessor(view(v, count * size_t(comps) * 2, target), kUShort, count, comps, "");
}

int Glb::uints(const uint32_t* v, size_t count, int target)
{
    return accessor(view(v, count * 4, target), kUInt, count, 1, "");
}

int Glb::ubytes(const uint8_t* v, size_t count, int comps, int target)
{
    return accessor(view(v, count * size_t(comps), target), kUByte, count, comps, "");
}

int Glb::image(const std::vector<uint8_t>& png, const std::string& name)
{
    const int v = view(png.data(), png.size(), 0);
    return add("images", "\"bufferView\":" + std::to_string(v) + ",\"mimeType\":\"image/png\",\"name\":" + str(name));
}

std::vector<uint8_t> Glb::bytes() const
{
    std::string js = "{\"asset\":{\"version\":\"2.0\",\"generator\":\"ReWrithe\"},\"scene\":0,\"scenes\":[{\"nodes\":" + list(scene) + "}]";
    for (const auto& [name, items] : arrays_) {
        js += ",\"" + name + "\":[";
        for (size_t i = 0; i < items.size(); ++i) js += (i ? "," : "") + items[i];
        js += "]";
    }
    const size_t blen = (bin_.size() + 3) & ~size_t(3);
    js += ",\"buffers\":[{\"byteLength\":" + std::to_string(bin_.size()) + "}]}";
    while (js.size() % 4) js += ' ';
    std::vector<uint8_t> out;
    out.reserve(28 + js.size() + blen);
    auto u32 = [&](size_t v) {
        for (int i = 0; i < 4; ++i) out.push_back(uint8_t(v >> (8 * i)));
    };
    u32(0x46546C67), u32(2), u32(28 + js.size() + blen);
    u32(js.size()), u32(0x4E4F534A);
    out.insert(out.end(), js.begin(), js.end());
    u32(blen), u32(0x004E4942);
    out.insert(out.end(), bin_.begin(), bin_.end());
    out.resize(out.size() + (blen - bin_.size()), 0);
    return out;
}

bool Glb::write(const std::string& path, std::string& err) const
{
    const std::vector<uint8_t> d = bytes();
    std::FILE* f = hotd::fopenLong(path, "wb");
    const bool ok = f && std::fwrite(d.data(), 1, d.size(), f) == d.size();
    const bool closed = f && std::fclose(f) == 0;
    if (!ok || !closed) err = "cannot write " + path + " (disk full?)";
    return ok && closed;
}

} // namespace hotd::hotd2
