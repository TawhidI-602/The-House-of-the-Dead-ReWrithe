// Model packs: the glTF 2.0 reader (our own; the format: Khronos' glTF 2.0 specification). See model_import.h.
#include "assets/model_import.h"
#include "assets/mod_log.h"

#include "util/png_read.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>

namespace fs = std::filesystem;

namespace hotd {

std::string importName(std::string name)
{
#if !defined(_WIN32)
    for (char& c : name)
        if (c == '\\') c = '/';
#endif
    return name;
}

std::string importInsideDir(const std::string& dir, const std::string& name)
{
    const fs::path n = fs::path(importName(name));
    if (name.empty() || n.has_root_name() || n.has_root_directory())
        return std::string();
    for (const fs::path& part : n)
        if (part == "..")
            return std::string();
    return (fs::path(dir) / n).string();
}

void importRotation(const float deg[3], float m[9])
{
    const float k = 3.14159265358979f / 180.0f;
    const float cx = std::cos(deg[0] * k), sx = std::sin(deg[0] * k);
    const float cy = std::cos(deg[1] * k), sy = std::sin(deg[1] * k);
    const float cz = std::cos(deg[2] * k), sz = std::sin(deg[2] * k);
    // Rz * Ry * Rx (x first)
    const float rx[9] = {1, 0, 0, 0, cx, -sx, 0, sx, cx};
    const float ry[9] = {cy, 0, sy, 0, 1, 0, -sy, 0, cy};
    const float rz[9] = {cz, -sz, 0, sz, cz, 0, 0, 0, 1};
    float t[9];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            t[i * 3 + j] = 0;
            for (int q = 0; q < 3; ++q) t[i * 3 + j] += ry[i * 3 + q] * rx[q * 3 + j];
        }
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            m[i * 3 + j] = 0;
            for (int q = 0; q < 3; ++q) m[i * 3 + j] += rz[i * 3 + q] * t[q * 3 + j];
        }
}

namespace {

// ---- a minimal JSON reader (objects, arrays, strings, numbers, true / false / null) ----
struct Json {
    enum Kind { Null, Bool, Num, Str, Arr, Obj } kind = Null;
    double num = 0;
    bool b = false;
    std::string str;
    std::vector<Json> arr;
    std::vector<std::pair<std::string, Json>> obj;
    const Json* get(const char* key) const
    {
        if (kind != Obj) return nullptr;
        for (const auto& [k, v] : obj)
            if (k == key) return &v;
        return nullptr;
    }
    const Json* at(size_t i) const { return kind == Arr && i < arr.size() ? &arr[i] : nullptr; }
    double numOr(const char* key, double def) const { const Json* j = get(key); return j && j->kind == Num ? j->num : def; }
    int intOr(const char* key, int def) const { return int(numOr(key, def)); }
    std::string strOr(const char* key) const { const Json* j = get(key); return j && j->kind == Str ? j->str : std::string(); }
};

struct JsonParser {
    const char* p;
    const char* end;
    int depth = 0;
    std::string err;
    void ws() { while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) ++p; }
    bool fail(const char* what) { if (err.empty()) err = what; return false; }
    bool value(Json& out)
    {
        if (++depth > 64) return fail("nested too deeply");
        ws();
        if (p >= end) return fail("unexpected end");
        bool ok = true;
        if (*p == '{') {
            out.kind = Json::Obj;
            ++p;
            ws();
            if (p < end && *p == '}') ++p;
            else
                for (;;) {
                    ws();
                    std::string k;
                    if (p >= end || *p != '"' || !string(k)) { ok = fail("bad object key"); break; }
                    ws();
                    if (p >= end || *p != ':') { ok = fail("':' expected"); break; }
                    ++p;
                    out.obj.emplace_back(std::move(k), Json());
                    if (!value(out.obj.back().second)) { ok = false; break; }
                    ws();
                    if (p < end && *p == ',') { ++p; continue; }
                    if (p < end && *p == '}') { ++p; break; }
                    ok = fail("',' or '}' expected");
                    break;
                }
        } else if (*p == '[') {
            out.kind = Json::Arr;
            ++p;
            ws();
            if (p < end && *p == ']') ++p;
            else
                for (;;) {
                    out.arr.emplace_back();
                    if (!value(out.arr.back())) { ok = false; break; }
                    ws();
                    if (p < end && *p == ',') { ++p; continue; }
                    if (p < end && *p == ']') { ++p; break; }
                    ok = fail("',' or ']' expected");
                    break;
                }
        } else if (*p == '"') {
            out.kind = Json::Str;
            ok = string(out.str);
        } else if (end - p >= 4 && !std::strncmp(p, "true", 4)) {
            out.kind = Json::Bool, out.b = true, p += 4;
        } else if (end - p >= 5 && !std::strncmp(p, "false", 5)) {
            out.kind = Json::Bool, p += 5;
        } else if (end - p >= 4 && !std::strncmp(p, "null", 4)) {
            p += 4;
        } else if (*p == '-' || (*p >= '0' && *p <= '9')) {
            char buf[64];
            size_t n = 0;
            while (p < end && n + 1 < sizeof buf && (std::strchr("+-.eE", *p) || (*p >= '0' && *p <= '9'))) buf[n++] = *p++;
            buf[n] = 0;
            char* e = nullptr;
            out.kind = Json::Num;
            out.num = std::strtod(buf, &e);
            if (!e || *e) ok = fail("bad number");
        } else {
            ok = fail("unexpected character");
        }
        --depth;
        return ok;
    }
    bool string(std::string& s)
    {
        ++p;   // the opening quote
        while (p < end && *p != '"') {
            if (*p == '\\') {
                if (++p >= end) return fail("bad escape");
                const char c = *p++;
                switch (c) {
                case 'n': s += '\n'; break;
                case 't': s += '\t'; break;
                case 'r': s += '\r'; break;
                case 'b': s += '\b'; break;
                case 'f': s += '\f'; break;
                case 'u': {
                    if (end - p < 4) return fail("bad \\u escape");
                    const unsigned cp = unsigned(std::strtoul(std::string(p, 4).c_str(), nullptr, 16));
                    p += 4;
                    if (cp < 0x80) s += char(cp);
                    else if (cp < 0x800) { s += char(0xC0 | cp >> 6); s += char(0x80 | (cp & 0x3F)); }
                    else { s += char(0xE0 | cp >> 12); s += char(0x80 | ((cp >> 6) & 0x3F)); s += char(0x80 | (cp & 0x3F)); }
                    break;
                }
                default: s += c; break;   // \" \\ \/
                }
            } else {
                s += *p++;
            }
        }
        if (p >= end) return fail("unterminated string");
        ++p;
        return true;
    }
};

bool readModelBytes(const std::string& path, std::vector<uint8_t>& out, std::string& err)
{
    std::ifstream f(fs::path(path), std::ios::binary);
    if (!f) { err = path + ": cannot open"; return false; }
    f.seekg(0, std::ios::end);
    const std::streamoff n = f.tellg();
    if (n < 0 || size_t(n) > kImportMaxFileBytes) { err = path + ": too large (64 MB at most)"; return false; }
    f.seekg(0);
    out.resize(size_t(n));
    if (n > 0 && !f.read(reinterpret_cast<char*>(out.data()), n)) { err = path + ": cannot read"; return false; }
    return true;
}

bool base64(const std::string& s, std::vector<uint8_t>& out)
{
    uint32_t acc = 0;
    int bits = 0;
    for (char c : s) {
        int v;
        if (c >= 'A' && c <= 'Z') v = c - 'A';
        else if (c >= 'a' && c <= 'z') v = c - 'a' + 26;
        else if (c >= '0' && c <= '9') v = c - '0' + 52;
        else if (c == '+' || c == '-') v = 62;
        else if (c == '/' || c == '_') v = 63;
        else if (c == '=' || c == '\n' || c == '\r' || c == ' ') continue;
        else return false;
        acc = acc << 6 | uint32_t(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(uint8_t(acc >> bits));
        }
        if (out.size() > kImportMaxFileBytes) return false;
    }
    return true;
}

// a URI's bytes: data:...;base64,<data> or a file inside the model's folder
bool uriBytes(const std::string& uri, const std::string& dir, std::vector<uint8_t>& out, std::string& err)
{
    if (uri.rfind("data:", 0) == 0) {
        const size_t comma = uri.find(',');
        if (comma == std::string::npos || uri.find(";base64") > comma) { err = "data: URI without base64"; return false; }
        if (!base64(uri.substr(comma + 1), out)) { err = "bad base64 data"; return false; }
        return true;
    }
    std::string name;   // %20 and friends
    for (size_t i = 0; i < uri.size(); ++i)
        if (uri[i] == '%' && i + 2 < uri.size()) { name += char(std::strtoul(uri.substr(i + 1, 2).c_str(), nullptr, 16)); i += 2; }
        else name += uri[i];
    const std::string file = importInsideDir(dir, name);
    if (file.empty()) { err = uri + ": outside the mod's folder (refused)"; return false; }
    return readModelBytes(file, out, err);
}

struct Gltf {
    Json j;
    std::vector<std::vector<uint8_t>> buffers;
    std::string dir, path, err;

    bool fail(const std::string& e) { if (err.empty()) err = path + ": " + e; return false; }

    // a bufferView's bytes (pointer + length, stride)
    bool view(int index, const uint8_t*& data, size_t& len, size_t& stride)
    {
        const Json* bv = j.get("bufferViews") ? j.get("bufferViews")->at(size_t(index)) : nullptr;
        if (!bv || index < 0) return fail("bad bufferView " + std::to_string(index));
        const int b = bv->intOr("buffer", -1);
        if (b < 0 || size_t(b) >= buffers.size()) return fail("bufferView " + std::to_string(index) + ": bad buffer");
        const double off = bv->numOr("byteOffset", 0), n = bv->numOr("byteLength", -1);
        if (off < 0 || n < 0 || off + n > double(buffers[size_t(b)].size())) return fail("bufferView " + std::to_string(index) + " outside its buffer");
        data = buffers[size_t(b)].data() + size_t(off);
        len = size_t(n);
        stride = size_t(std::max(0.0, bv->numOr("byteStride", 0)));
        return true;
    }

    // an accessor as floats (count x comps; normalized integers scaled to 0..1 / -1..1)
    bool accessor(int index, int wantComps, std::vector<float>& out, size_t& count)
    {
        const Json* a = j.get("accessors") ? j.get("accessors")->at(size_t(index)) : nullptr;
        if (!a || index < 0) return fail("bad accessor " + std::to_string(index));
        if (a->get("sparse")) return fail("sparse accessors are not supported");
        const std::string type = a->strOr("type");
        const int comps = type == "SCALAR" ? 1 : type == "VEC2" ? 2 : type == "VEC3" ? 3 : type == "VEC4" ? 4 : type == "MAT4" ? 16 : 0;   // (MAT4: rigswap's inverse bind matrices)
        if (!comps || comps < wantComps) return fail("accessor " + std::to_string(index) + ": type " + type);
        const int ct = a->intOr("componentType", 0);
        const int size = ct == 5120 || ct == 5121 ? 1 : ct == 5122 || ct == 5123 ? 2 : ct == 5125 || ct == 5126 ? 4 : 0;
        if (!size) return fail("accessor " + std::to_string(index) + ": component type " + std::to_string(ct));
        const double c = a->numOr("count", -1);
        if (c < 0 || c > double(kImportMaxTriangles) * 3) return fail("accessor " + std::to_string(index) + ": bad count");
        count = size_t(c);
        out.assign(count * size_t(wantComps), 0.0f);
        if (!a->get("bufferView")) return true;   // (all zeros, as the specification says)
        const uint8_t* d;
        size_t len, stride;
        if (!view(a->intOr("bufferView", -1), d, len, stride)) return false;
        const size_t elem = size_t(comps) * size_t(size);
        if (!stride) stride = elem;
        const double off = a->numOr("byteOffset", 0);
        if (off < 0 || (count && size_t(off) + (count - 1) * stride + elem > len)) return fail("accessor " + std::to_string(index) + " outside its bufferView");
        const bool norm = a->get("normalized") && a->get("normalized")->b;
        for (size_t i = 0; i < count; ++i)
            for (int k = 0; k < wantComps; ++k) {
                const uint8_t* q = d + size_t(off) + i * stride + size_t(k) * size_t(size);
                float v = 0;
                switch (ct) {
                case 5120: { int8_t x; std::memcpy(&x, q, 1); v = norm ? std::max(x / 127.0f, -1.0f) : x; break; }
                case 5121: v = norm ? q[0] / 255.0f : q[0]; break;
                case 5122: { int16_t x; std::memcpy(&x, q, 2); v = norm ? std::max(x / 32767.0f, -1.0f) : x; break; }
                case 5123: { uint16_t x; std::memcpy(&x, q, 2); v = norm ? x / 65535.0f : x; break; }
                case 5125: { uint32_t x; std::memcpy(&x, q, 4); v = float(x); break; }
                default: std::memcpy(&v, q, 4); break;
                }
                if (!std::isfinite(v)) return fail("accessor " + std::to_string(index) + ": not a number");
                out[i * size_t(wantComps) + size_t(k)] = v;
            }
        return true;
    }
    // indices as integers (exact for u32, unlike the float path)
    bool indices(int index, std::vector<uint32_t>& out)
    {
        const Json* a = j.get("accessors") ? j.get("accessors")->at(size_t(index)) : nullptr;
        if (!a || index < 0 || a->strOr("type") != "SCALAR") return fail("bad index accessor " + std::to_string(index));
        const int ct = a->intOr("componentType", 0);
        const int size = ct == 5121 ? 1 : ct == 5123 ? 2 : ct == 5125 ? 4 : 0;
        if (!size) return fail("index accessor " + std::to_string(index) + ": component type " + std::to_string(ct));
        const double c = a->numOr("count", -1);
        if (c < 0 || c > double(kImportMaxTriangles) * 3) return fail("index accessor " + std::to_string(index) + ": bad count");
        const uint8_t* d;
        size_t len, stride;
        if (!view(a->intOr("bufferView", -1), d, len, stride)) return false;
        if (!stride) stride = size_t(size);
        const double off = a->numOr("byteOffset", 0);
        const size_t count = size_t(c);
        if (off < 0 || (count && size_t(off) + (count - 1) * stride + size_t(size) > len)) return fail("index accessor outside its bufferView");
        out.resize(count);
        for (size_t i = 0; i < count; ++i) {
            const uint8_t* q = d + size_t(off) + i * stride;
            uint32_t v = q[0];
            if (size == 2) { uint16_t x; std::memcpy(&x, q, 2); v = x; }
            if (size == 4) std::memcpy(&v, q, 4);
            out[i] = v;
        }
        return true;
    }
};

// column-major 4 x 4 (glTF's order)
using M4 = std::array<float, 16>;
M4 mul(const M4& a, const M4& b)
{
    M4 r{};
    for (int c = 0; c < 4; ++c)
        for (int rr = 0; rr < 4; ++rr) {
            float s = 0;
            for (int k = 0; k < 4; ++k) s += a[size_t(k * 4 + rr)] * b[size_t(c * 4 + k)];
            r[size_t(c * 4 + rr)] = s;
        }
    return r;
}
M4 nodeMatrix(const Json& n)
{
    M4 m = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    if (const Json* mj = n.get("matrix"); mj && mj->kind == Json::Arr && mj->arr.size() == 16) {
        for (size_t i = 0; i < 16; ++i) m[i] = float(mj->arr[i].num);
        return m;
    }
    float t[3] = {0, 0, 0}, q[4] = {0, 0, 0, 1}, s[3] = {1, 1, 1};
    if (const Json* a = n.get("translation"); a && a->arr.size() == 3) for (int i = 0; i < 3; ++i) t[i] = float(a->arr[size_t(i)].num);
    if (const Json* a = n.get("rotation"); a && a->arr.size() == 4) for (int i = 0; i < 4; ++i) q[i] = float(a->arr[size_t(i)].num);
    if (const Json* a = n.get("scale"); a && a->arr.size() == 3) for (int i = 0; i < 3; ++i) s[i] = float(a->arr[size_t(i)].num);
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    const float r[9] = {1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w),
                        2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w),
                        2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)};   // row-major
    for (int c = 0; c < 3; ++c)
        for (int rr = 0; rr < 3; ++rr) m[size_t(c * 4 + rr)] = r[rr * 3 + c] * s[c];
    for (int i = 0; i < 3; ++i) m[size_t(12 + i)] = t[i];
    return m;
}

} // namespace

namespace {

// rigswap: a 4 x 4 inverse (column-major; general, by cofactors). False: singular
bool invert4(const M4& m, M4& o)
{
    const float* a = m.data();
    float inv[16];
    inv[0] = a[5] * a[10] * a[15] - a[5] * a[11] * a[14] - a[9] * a[6] * a[15] + a[9] * a[7] * a[14] + a[13] * a[6] * a[11] - a[13] * a[7] * a[10];
    inv[4] = -a[4] * a[10] * a[15] + a[4] * a[11] * a[14] + a[8] * a[6] * a[15] - a[8] * a[7] * a[14] - a[12] * a[6] * a[11] + a[12] * a[7] * a[10];
    inv[8] = a[4] * a[9] * a[15] - a[4] * a[11] * a[13] - a[8] * a[5] * a[15] + a[8] * a[7] * a[13] + a[12] * a[5] * a[11] - a[12] * a[7] * a[9];
    inv[12] = -a[4] * a[9] * a[14] + a[4] * a[10] * a[13] + a[8] * a[5] * a[14] - a[8] * a[6] * a[13] - a[12] * a[5] * a[10] + a[12] * a[6] * a[9];
    inv[1] = -a[1] * a[10] * a[15] + a[1] * a[11] * a[14] + a[9] * a[2] * a[15] - a[9] * a[3] * a[14] - a[13] * a[2] * a[11] + a[13] * a[3] * a[10];
    inv[5] = a[0] * a[10] * a[15] - a[0] * a[11] * a[14] - a[8] * a[2] * a[15] + a[8] * a[3] * a[14] + a[12] * a[2] * a[11] - a[12] * a[3] * a[10];
    inv[9] = -a[0] * a[9] * a[15] + a[0] * a[11] * a[13] + a[8] * a[1] * a[15] - a[8] * a[3] * a[13] - a[12] * a[1] * a[11] + a[12] * a[3] * a[9];
    inv[13] = a[0] * a[9] * a[14] - a[0] * a[10] * a[13] - a[8] * a[1] * a[14] + a[8] * a[2] * a[13] + a[12] * a[1] * a[10] - a[12] * a[2] * a[9];
    inv[2] = a[1] * a[6] * a[15] - a[1] * a[7] * a[14] - a[5] * a[2] * a[15] + a[5] * a[3] * a[14] + a[13] * a[2] * a[7] - a[13] * a[3] * a[6];
    inv[6] = -a[0] * a[6] * a[15] + a[0] * a[7] * a[14] + a[4] * a[2] * a[15] - a[4] * a[3] * a[14] - a[12] * a[2] * a[7] + a[12] * a[3] * a[6];
    inv[10] = a[0] * a[5] * a[15] - a[0] * a[7] * a[13] - a[4] * a[1] * a[15] + a[4] * a[3] * a[13] + a[12] * a[1] * a[7] - a[12] * a[3] * a[5];
    inv[14] = -a[0] * a[5] * a[14] + a[0] * a[6] * a[13] + a[4] * a[1] * a[14] - a[4] * a[2] * a[13] - a[12] * a[1] * a[6] + a[12] * a[2] * a[5];
    inv[3] = -a[1] * a[6] * a[11] + a[1] * a[7] * a[10] + a[5] * a[2] * a[11] - a[5] * a[3] * a[10] - a[9] * a[2] * a[7] + a[9] * a[3] * a[6];
    inv[7] = a[0] * a[6] * a[11] - a[0] * a[7] * a[10] - a[4] * a[2] * a[11] + a[4] * a[3] * a[10] + a[8] * a[2] * a[7] - a[8] * a[3] * a[6];
    inv[11] = -a[0] * a[5] * a[11] + a[0] * a[7] * a[9] + a[4] * a[1] * a[11] - a[4] * a[3] * a[9] - a[8] * a[1] * a[7] + a[8] * a[3] * a[5];
    inv[15] = a[0] * a[5] * a[10] - a[0] * a[6] * a[9] - a[4] * a[1] * a[10] + a[4] * a[2] * a[9] + a[8] * a[1] * a[6] - a[8] * a[2] * a[5];
    const float det = a[0] * inv[0] + a[1] * inv[4] + a[2] * inv[8] + a[3] * inv[12];
    if (!std::isfinite(det) || std::abs(det) < 1e-12f) return false;
    for (int i = 0; i < 16; ++i) o[size_t(i)] = inv[i] / det;
    return true;
}

} // namespace

bool readGltf(const std::string& path, ImportModel& out, std::string& err, bool wantSkin)
{
    std::vector<uint8_t> file;
    if (!readModelBytes(path, file, err)) return false;
    Gltf g;
    g.path = path;
    g.dir = fs::path(path).parent_path().string();
    std::string text;
    std::vector<uint8_t> glbBin;
    bool haveBin = false;
    auto u32 = [&](size_t o) { uint32_t v; std::memcpy(&v, &file[o], 4); return v; };
    if (file.size() >= 12 && u32(0) == 0x46546C67u) {   // .glb: 'glTF', version, length, then JSON and BIN chunks
        if (u32(4) != 2) { err = path + ": glTF version " + std::to_string(u32(4)) + " (2 expected)"; return false; }
        for (size_t o = 12; o + 8 <= file.size();) {
            const uint32_t len = u32(o), type = u32(o + 4);
            if (size_t(len) > file.size() - o - 8) { err = path + ": broken GLB chunk"; return false; }
            if (type == 0x4E4F534Au && text.empty()) text.assign(reinterpret_cast<const char*>(&file[o + 8]), len);
            else if (type == 0x004E4942u && !haveBin) { glbBin.assign(file.begin() + std::ptrdiff_t(o + 8), file.begin() + std::ptrdiff_t(o + 8 + len)); haveBin = true; }
            o += 8 + size_t(len);
        }
        if (text.empty()) { err = path + ": GLB without its JSON chunk"; return false; }
    } else {
        text.assign(file.begin(), file.end());
    }
    JsonParser jp{text.data(), text.data() + text.size()};
    if (!jp.value(g.j) || g.j.kind != Json::Obj) { err = path + ": not glTF JSON (" + (jp.err.empty() ? "not an object" : jp.err) + ")"; return false; }
    if (const Json* as = g.j.get("asset"); !as || as->strOr("version").rfind("2", 0) != 0) {
        err = path + ": not a glTF 2.0 file (asset.version)";
        return false;
    }
    if (const Json* bs = g.j.get("buffers"))
        for (size_t i = 0; i < bs->arr.size(); ++i) {
            const std::string uri = bs->arr[i].strOr("uri");
            g.buffers.emplace_back();
            if (uri.empty()) {
                if (i != 0 || !haveBin) { err = path + ": buffer " + std::to_string(i) + " has no data"; return false; }
                g.buffers.back() = std::move(glbBin);
            } else if (!uriBytes(uri, g.dir, g.buffers.back(), err)) {
                err = path + ": buffer " + std::to_string(i) + ": " + err;
                return false;
            }
            if (double(g.buffers.back().size()) < bs->arr[i].numOr("byteLength", 0)) { err = path + ": buffer " + std::to_string(i) + " shorter than its byteLength"; return false; }
        }
    // materials: name, base colour, its picture (PNG)
    std::map<int, int> matIndex;   // glTF material -> out.mats
    auto material = [&](int m) -> int {
        if (m < 0) return -1;
        if (auto it = matIndex.find(m); it != matIndex.end()) return it->second;
        const Json* mj = g.j.get("materials") ? g.j.get("materials")->at(size_t(m)) : nullptr;
        ImportMaterial im;
        im.name = mj ? mj->strOr("name") : std::string();
        if (im.name.empty()) im.name = "material" + std::to_string(m);
        if (mj) {   // srclook: alphaMode (OPAQUE / MASK / BLEND) and alphaCutoff (default 0.5)
            const std::string am = mj->strOr("alphaMode");
            im.alphaMode = am == "BLEND" ? kAlphaBlend : am == "MASK" ? kAlphaMask : am == "OPAQUE" ? kAlphaOpaque : -1;
            im.alphaCutoff = std::clamp(float(mj->numOr("alphaCutoff", 0.5)), 0.0f, 1.0f);
            // rigfix (additive): glTF has no additive mode: a material whose extras say "blend" (or the HOTD2 converter's
            // "hotd2_blend") = "add" is drawn added onto what is behind it (glows, visors)
            if (const Json* ex = mj->get("extras")) {
                auto low = [](std::string s) { for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c))); return s; };
                im.additive = low(ex->strOr("blend")) == "add" || low(ex->strOr("hotd2_blend")) == "add";
                im.bloodShape = low(ex->strOr("blood")) == "shape";   // fxanim
                im.bloodWound = low(ex->strOr("blood")) == "wound";   // h2look
                const std::string cr = low(ex->strOr("creator"));
                im.creator = cr == "cloth" ? ImportMaterial::kCloth : cr == "skin" ? ImportMaterial::kSkin : cr == "texels" ? ImportMaterial::kTexels : ImportMaterial::kKeep;
                im.bloodMark = low(ex->strOr("blood")) == "mark";     // blood marks (game/blood_marks.h)
            }
        }
        const Json* pbr = mj ? mj->get("pbrMetallicRoughness") : nullptr;
        if (const Json* f = pbr ? pbr->get("baseColorFactor") : nullptr; f && f->arr.size() >= 3)
            for (int c = 0; c < 3; ++c) im.kd[c] = float(f->arr[size_t(c)].num);
        const Json* bt = pbr ? pbr->get("baseColorTexture") : nullptr;
        const Json* tex = bt && g.j.get("textures") ? g.j.get("textures")->at(size_t(bt->intOr("index", -1))) : nullptr;
        const Json* img = tex && g.j.get("images") ? g.j.get("images")->at(size_t(tex->intOr("source", -1))) : nullptr;
        if (img) {
            const std::string uri = img->strOr("uri"), mime = img->strOr("mimeType");
            if (!uri.empty() && uri.rfind("data:", 0) != 0) {
                std::string name;
                for (size_t i = 0; i < uri.size(); ++i)
                    if (uri[i] == '%' && i + 2 < uri.size()) { name += char(std::strtoul(uri.substr(i + 1, 2).c_str(), nullptr, 16)); i += 2; }
                    else name += uri[i];
                im.picture = importInsideDir(g.dir, name);
                if (im.picture.empty()) modlog::warn("mods: %s: image %s outside the mod's folder (ignored)\n", path.c_str(), uri.c_str());
            } else {
                std::vector<uint8_t> bytes;
                std::string e;
                bool ok = false;
                if (!uri.empty()) ok = uriBytes(uri, g.dir, bytes, e);
                else if (img->get("bufferView")) {
                    const uint8_t* d;
                    size_t len, stride;
                    if (g.view(img->intOr("bufferView", -1), d, len, stride)) bytes.assign(d, d + len), ok = true;
                    else e = g.err, g.err.clear();
                }
                auto pic = std::make_shared<ReplImage>();
                if (ok && readPngRgbaMem(bytes.data(), bytes.size(), path + " (image " + std::to_string(tex->intOr("source", -1)) + ")",
                                         pic->width, pic->height, pic->rgba, e))
                    im.image = pic;
                else
                    modlog::warn("mods: %s: material %s: its picture is not a readable PNG (%s%s): its colour is used\n", path.c_str(),
                                 im.name.c_str(), mime.c_str(), e.empty() ? "" : (", " + e).c_str());
            }
        }
        // a see-through material without a picture (HOTD2's plain plates, alpha in baseColorFactor): the alpha was lost and
        // they drew solid (user 12-27: Franklin's lilac patches). A small picture of its color and alpha: blended as
        // any soft picture
        if (const Json* f = pbr ? pbr->get("baseColorFactor") : nullptr;
            // (or a plain piece the Creator colors, Dr. Curien's loose strands: drawn as every other hair; user 2026-12-29)
            !img && !im.image && f && f->arr.size() >= 4 && ((im.alphaMode == kAlphaBlend && f->arr[3].num < 0.999) || im.creator == ImportMaterial::kCloth)) {
            auto pic = std::make_shared<ReplImage>();
            pic->width = pic->height = 4;
            for (int i = 0; i < 16; ++i) {
                for (int c = 0; c < 3; ++c) pic->rgba.push_back(uint8_t(std::clamp(im.kd[c], 0.0f, 1.0f) * 255.0f + 0.5f));
                pic->rgba.push_back(uint8_t(std::clamp(f->arr[3].num, 0.0, 1.0) * 255.0 + 0.5));
            }
            im.image = pic;
            im.kd[0] = im.kd[1] = im.kd[2] = 1;
        }
        const int idx = int(out.mats.size());
        out.mats.push_back(std::move(im));
        matIndex[m] = idx;
        return idx;
    };
    const Json* nodes = g.j.get("nodes");
    const Json* meshes = g.j.get("meshes");
    if (!meshes || meshes->arr.empty()) { err = path + ": no meshes"; return false; }
    // the nodes to walk: the default scene's roots, else every node no other node holds
    std::vector<int> roots;
    if (const Json* sc = g.j.get("scenes"); sc && sc->kind == Json::Arr && !sc->arr.empty()) {
        const Json* s = sc->at(size_t(std::max(0, g.j.intOr("scene", 0))));
        if (s && s->get("nodes"))
            for (const Json& n : s->get("nodes")->arr) roots.push_back(int(n.num));
    } else if (nodes) {
        std::set<int> held;
        for (const Json& n : nodes->arr)
            if (const Json* ch = n.get("children")) for (const Json& c : ch->arr) held.insert(int(c.num));
        for (int i = 0; i < int(nodes->arr.size()); ++i)
            if (!held.count(i)) roots.push_back(i);
    }
    // rigswap: the skins' joints (merged by node), their rest matrices and joint parents; the animations
    std::shared_ptr<ImportSkin> sk;
    std::vector<int> parentOf, jointOfNode;
    std::vector<M4> worldOf;
    if (wantSkin && nodes && g.j.get("skins") && !g.j.get("skins")->arr.empty()) {
        const size_t nn = nodes->arr.size();
        parentOf.assign(nn, -1);
        jointOfNode.assign(nn, -1);
        worldOf.assign(nn, M4{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1});
        for (size_t i = 0; i < nn; ++i)
            if (const Json* ch = nodes->arr[i].get("children"))
                for (const Json& c : ch->arr)
                    if (c.num >= 0 && size_t(c.num) < nn && size_t(c.num) != i) parentOf[size_t(c.num)] = int(i);
        std::vector<char> done(nn, 0);
        std::function<const M4&(int, int)> world = [&](int n, int depth) -> const M4& {
            if (!done[size_t(n)]) {
                done[size_t(n)] = 1;
                const M4 own = nodeMatrix(nodes->arr[size_t(n)]);
                worldOf[size_t(n)] = parentOf[size_t(n)] >= 0 && depth < 256 ? mul(world(parentOf[size_t(n)], depth + 1), own) : own;
            }
            return worldOf[size_t(n)];
        };
        sk = std::make_shared<ImportSkin>();
        for (const Json& s : g.j.get("skins")->arr) {
            const Json* js = s.get("joints");
            if (!js) continue;
            std::vector<float> ibm;
            size_t nibm = 0;
            if (s.get("inverseBindMatrices") && !g.accessor(s.intOr("inverseBindMatrices", -1), 16, ibm, nibm)) { err = g.err; return false; }
            for (size_t k = 0; k < js->arr.size(); ++k) {
                const int n = int(js->arr[k].num);
                if (n < 0 || size_t(n) >= nn) { err = path + ": skin joint " + std::to_string(n) + " is not a node"; return false; }
                if (jointOfNode[size_t(n)] >= 0) continue;
                if (sk->joints.size() >= 1024) { err = path + ": more than 1024 joints"; return false; }
                ImportSkin::Joint jt;
                jt.node = n;
                jt.name = nodes->arr[size_t(n)].strOr("name");
                if (jt.name.empty()) jt.name = "node" + std::to_string(n);
                M4 rest = world(n, 0);
                if (k < nibm) {
                    M4 inv;
                    std::copy(ibm.begin() + std::ptrdiff_t(k * 16), ibm.begin() + std::ptrdiff_t(k * 16 + 16), inv.begin());
                    if (!invert4(inv, rest)) { err = path + ": joint " + jt.name + ": its inverse bind matrix cannot be inverted"; return false; }
                }
                std::copy(rest.begin(), rest.end(), jt.rest);
                const M4 loc = nodeMatrix(nodes->arr[size_t(n)]);
                std::copy(loc.begin(), loc.end(), jt.local);
                jointOfNode[size_t(n)] = int(sk->joints.size());
                sk->joints.push_back(jt);
            }
        }
        for (ImportSkin::Joint& jt : sk->joints)
            for (int p = parentOf[size_t(jt.node)], d = 0; p >= 0 && d < 1024; p = parentOf[size_t(p)], ++d)
                if (jointOfNode[size_t(p)] >= 0) { jt.parent = jointOfNode[size_t(p)]; break; }
        // the animations: the joints' channels (rotation / translation / scale; morph weights left out)
        if (const Json* an = g.j.get("animations"))
            for (size_t a = 0; a < an->arr.size(); ++a) {
                const Json& aj = an->arr[a];
                ImportSkin::Clip clip;
                clip.name = aj.strOr("name");
                if (clip.name.empty()) clip.name = "clip" + std::to_string(a);
                const Json* chs = aj.get("channels");
                const Json* sms = aj.get("samplers");
                if (!chs || !sms) continue;
                for (const Json& c : chs->arr) {
                    const Json* tg = c.get("target");
                    const Json* sm = sms->at(size_t(c.intOr("sampler", -1)));
                    if (!tg || !sm) continue;
                    const int n = tg->intOr("node", -1);
                    const std::string pth = tg->strOr("path");
                    if (n < 0 || size_t(n) >= nn || jointOfNode[size_t(n)] < 0) continue;
                    ImportSkin::Channel ch;
                    ch.joint = jointOfNode[size_t(n)];
                    ch.path = pth == "rotation" ? 0 : pth == "translation" ? 1 : pth == "scale" ? 2 : -1;
                    if (ch.path < 0) continue;
                    const std::string interp = sm->strOr("interpolation");
                    ch.step = interp == "STEP";
                    size_t nt = 0, nv = 0;
                    const int comps = ch.path == 0 ? 4 : 3;
                    if (!g.accessor(sm->intOr("input", -1), 1, ch.times, nt) || !g.accessor(sm->intOr("output", -1), comps, ch.values, nv)) { err = g.err; return false; }
                    if (interp == "CUBICSPLINE" && nv == nt * 3) {   // (in-tangent, value, out-tangent: the values alone)
                        std::vector<float> v(nt * size_t(comps));
                        for (size_t i = 0; i < nt; ++i)
                            for (int k = 0; k < comps; ++k) v[i * size_t(comps) + size_t(k)] = ch.values[(i * 3 + 1) * size_t(comps) + size_t(k)];
                        ch.values.swap(v);
                        nv = nt;
                    }
                    if (nt == 0 || nv != nt) continue;
                    clip.length = std::max(clip.length, ch.times.back());
                    clip.channels.push_back(std::move(ch));
                }
                if (!clip.channels.empty()) sk->clips.push_back(std::move(clip));
            }
    }
    // the joint an unskinned mesh node follows (its nearest joint ancestor; else the first joint)
    auto jointAbove = [&](int n) {
        for (int p = n, d = 0; p >= 0 && d < 1024; p = parentOf[size_t(p)], ++d)
            if (jointOfNode[size_t(p)] >= 0) return jointOfNode[size_t(p)];
        return 0;
    };
    bool skinned = false;
    std::vector<std::pair<int, M4>> stack;
    for (int r : roots) stack.push_back({r, M4{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}});
    size_t visited = 0;
    while (!stack.empty()) {
        auto [ni, parent] = stack.back();
        stack.pop_back();
        const Json* n = nodes ? nodes->at(size_t(ni)) : nullptr;
        if (!n || ni < 0) { err = path + ": bad node " + std::to_string(ni); return false; }
        if (++visited > 100000) { err = path + ": node cycle"; return false; }
        const M4 m = mul(parent, nodeMatrix(*n));
        if (const Json* ch = n->get("children"))
            for (const Json& c : ch->arr) stack.push_back({int(c.num), m});
        if (!n->get("mesh")) continue;
        const Json* mesh = meshes->at(size_t(n->intOr("mesh", -1)));
        if (!mesh) { err = path + ": node " + std::to_string(ni) + ": bad mesh"; return false; }
        skinned |= n->get("skin") != nullptr;
        // a skinned mesh: its bind pose (the node's own transform does not apply, glTF 2.0 3.7.3)
        const M4 mm = n->get("skin") ? M4{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1} : m;
        const Json* prims = mesh->get("primitives");
        if (!prims) continue;
        for (const Json& pr : prims->arr) {
            const int mode = pr.intOr("mode", 4);
            if (mode != 4 && mode != 5 && mode != 6) continue;   // (points / lines: nothing to draw)
            const Json* at = pr.get("attributes");
            if (!at || !at->get("POSITION")) { err = path + ": a primitive without POSITION"; return false; }
            std::vector<float> pos, uv;
            size_t np = 0, nt = 0;
            if (!g.accessor(at->intOr("POSITION", -1), 3, pos, np)) { err = g.err; return false; }
            if (at->get("TEXCOORD_0") && !g.accessor(at->intOr("TEXCOORD_0", -1), 2, uv, nt)) { err = g.err; return false; }
            if (nt && nt != np) { err = path + ": TEXCOORD_0 and POSITION differ in count"; return false; }
            // modelfit: the corners' normals (smooth shading); a count that differs from POSITION's: the faces' own
            std::vector<float> nrm;
            size_t nn = 0;
            if (at->get("NORMAL") && !g.accessor(at->intOr("NORMAL", -1), 3, nrm, nn)) { err = g.err; return false; }
            if (nn != np) nn = 0;
            // normals turn with the node by the inverse transpose of its 3 x 3 (its cofactors: their scale is normalized away)
            float nm[9];
            for (int r = 0; r < 3; ++r)
                for (int c = 0; c < 3; ++c) {
                    auto e = [&](int i, int j) { return mm[size_t(j * 4 + i)]; };   // row i, column j (column-major)
                    const int r1 = (r + 1) % 3, r2 = (r + 2) % 3, c1 = (c + 1) % 3, c2 = (c + 2) % 3;
                    nm[r * 3 + c] = e(r1, c1) * e(r2, c2) - e(r1, c2) * e(r2, c1);
                }
            if (mm[0] * nm[0] + mm[4] * nm[1] + mm[8] * nm[2] < 0)   // (a mirroring node: the determinant's sign)
                for (float& v : nm) v = -v;
            std::vector<uint32_t> idx;
            if (pr.get("indices")) {
                if (!g.indices(pr.intOr("indices", -1), idx)) { err = g.err; return false; }
            } else {
                idx.resize(np);
                for (size_t i = 0; i < np; ++i) idx[i] = uint32_t(i);
            }
            for (uint32_t i : idx)
                if (i >= np) { err = path + ": index " + std::to_string(i) + " past the vertices (" + std::to_string(np) + ")"; return false; }
            const int mat = material(pr.intOr("material", -1));
            // rigswap: each vertex's 4 joints and weights (the skin's own joint numbers -> ours); an unskinned mesh: its
            // joint above, weight 1
            std::vector<ImportSkin::Corner> vc;
            const bool rigged = sk && !sk->joints.empty();
            if (rigged) {
                vc.assign(np, ImportSkin::Corner{{uint16_t(jointAbove(ni)), 0, 0, 0}, {1, 0, 0, 0}});
                const Json* skin = n->get("skin") && g.j.get("skins") ? g.j.get("skins")->at(size_t(n->intOr("skin", -1))) : nullptr;
                if (skin && at->get("JOINTS_0") && at->get("WEIGHTS_0")) {
                    std::vector<float> jv, wv;
                    size_t nj = 0, nw = 0;
                    if (!g.accessor(at->intOr("JOINTS_0", -1), 4, jv, nj) || !g.accessor(at->intOr("WEIGHTS_0", -1), 4, wv, nw)) { err = g.err; return false; }
                    if (nj != np || nw != np) { err = path + ": JOINTS_0 / WEIGHTS_0 and POSITION differ in count"; return false; }
                    const Json* sj = skin->get("joints");
                    for (size_t v = 0; v < np; ++v) {
                        ImportSkin::Corner c{};
                        float sum = 0;
                        for (int k = 0; k < 4; ++k) {
                            const size_t ji = size_t(jv[v * 4 + size_t(k)]);
                            const float w = std::max(0.0f, wv[v * 4 + size_t(k)]);
                            const Json* jn = sj ? sj->at(ji) : nullptr;
                            if (!jn || w <= 0) continue;
                            const int node = int(jn->num);
                            if (node < 0 || size_t(node) >= jointOfNode.size() || jointOfNode[size_t(node)] < 0) continue;
                            c.j[k] = uint16_t(jointOfNode[size_t(node)]);
                            c.w[k] = w;
                            sum += w;
                        }
                        if (sum > 0) {
                            for (float& w : c.w) w /= sum;
                            vc[v] = c;
                        }
                    }
                }
            }
            auto emit = [&](uint32_t a, uint32_t b, uint32_t c) {
                if (rigged) {
                    sk->triNode.push_back(n->strOr("name"));
                    sk->corners.push_back(vc[a]);
                    sk->corners.push_back(vc[b]);
                    sk->corners.push_back(vc[c]);
                }
                ImportModel::Tri t{};
                const uint32_t q[3] = {a, b, c};
                for (int k = 0; k < 3; ++k) {
                    const float* p = &pos[size_t(q[k]) * 3];
                    for (int r = 0; r < 3; ++r) t.p[k][r] = mm[size_t(r)] * p[0] + mm[size_t(4 + r)] * p[1] + mm[size_t(8 + r)] * p[2] + mm[size_t(12 + r)];
                    if (nt) { t.t[k][0] = uv[size_t(q[k]) * 2]; t.t[k][1] = 1.0f - uv[size_t(q[k]) * 2 + 1]; }   // glTF v runs down
                    if (nn) {
                        const float* n = &nrm[size_t(q[k]) * 3];
                        float o[3], l = 0;
                        for (int r = 0; r < 3; ++r) o[r] = nm[r * 3] * n[0] + nm[r * 3 + 1] * n[1] + nm[r * 3 + 2] * n[2], l += o[r] * o[r];
                        l = std::sqrt(l);
                        for (int r = 0; r < 3; ++r) t.n[k][r] = l > 0 ? o[r] / l : 0.0f;
                    }
                }
                t.hasN = nn != 0;
                t.mat = mat;
                out.tris.push_back(t);
            };
            if (mode == 4)
                for (size_t i = 0; i + 2 < idx.size(); i += 3) emit(idx[i], idx[i + 1], idx[i + 2]);
            else if (mode == 5)
                for (size_t i = 0; i + 2 < idx.size(); ++i) i & 1 ? emit(idx[i + 1], idx[i], idx[i + 2]) : emit(idx[i], idx[i + 1], idx[i + 2]);
            else
                for (size_t i = 1; i + 1 < idx.size(); ++i) emit(idx[0], idx[i], idx[i + 1]);
            if (out.tris.size() > kImportMaxTriangles) { err = path + ": more than 1048576 triangles"; return false; }
        }
    }
    if (sk && !sk->joints.empty()) out.skin = sk;
    if (skinned && !wantSkin) modlog::warn("mods: %s: skinned mesh drawn in its bind pose (skins are not used: docs/modding.md)\n", path.c_str());
    if (out.tris.empty()) { err = path + ": no triangles in its scene"; return false; }
    return true;
}

} // namespace hotd
