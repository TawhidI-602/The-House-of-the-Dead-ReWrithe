// HOTD2 add-on: HOTD2's data formats (formats.h). Port of the prototype's hod2data.py decoders; every refusal of the
// prototype (a numpy shape / index error -> None) is a nullopt here, so both convert the same textures and models.
#include "addon/hotd2/formats.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

namespace hotd::hotd2 {

namespace {

uint32_t le32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
uint16_t le16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }
float lef(const uint8_t* p)
{
    const uint32_t u = le32(p);
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}

// texel index map (h x w) of the twiddled layouts; non-square: square blocks of min(w, h) along the long axis
std::vector<uint32_t> blockIndex(int w, int h)
{
    std::vector<uint32_t> idx(size_t(w) * size_t(h));
    const int s = std::min(w, h);
    if (s <= 0) return idx;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const uint32_t blk = uint32_t(w >= h ? x / s : y / s);
            idx[size_t(y) * size_t(w) + size_t(x)] = blk * uint32_t(s) * uint32_t(s) + twiddle(uint32_t(x % s), uint32_t(y % s));
        }
    return idx;
}

// a 16-bit texel as RGBA; false for pixel formats other than 0..2
bool toRgba(uint32_t v, int pix, uint8_t* o)
{
    switch (pix) {
    case 0:   // ARGB1555
        o[0] = uint8_t(((v >> 10) & 31) * 255 / 31), o[1] = uint8_t(((v >> 5) & 31) * 255 / 31), o[2] = uint8_t((v & 31) * 255 / 31);
        o[3] = v & 0x8000 ? 255 : 0;
        return true;
    case 1:   // RGB565
        o[0] = uint8_t(((v >> 11) & 31) * 255 / 31), o[1] = uint8_t(((v >> 5) & 63) * 255 / 63), o[2] = uint8_t((v & 31) * 255 / 31);
        o[3] = 255;
        return true;
    case 2:   // ARGB4444
        o[3] = uint8_t(((v >> 12) & 15) * 17), o[0] = uint8_t(((v >> 8) & 15) * 17), o[1] = uint8_t(((v >> 4) & 15) * 17),
        o[2] = uint8_t((v & 15) * 17);
        return true;
    default: return false;
    }
}

void flipRows(Image& im)
{
    const size_t row = size_t(im.w) * 4;
    for (int y = 0; y < im.h / 2; ++y)
        std::swap_ranges(im.rgba.begin() + ptrdiff_t(size_t(y) * row), im.rgba.begin() + ptrdiff_t(size_t(y + 1) * row),
                         im.rgba.begin() + ptrdiff_t(size_t(im.h - 1 - y) * row));
}

// Python's round(x, 3) (correctly rounded, half to even on the exact binary value)
double round3(double x)
{
    char b[64];
    std::snprintf(b, sizeof b, "%.3f", x);
    return std::strtod(b, nullptr);
}

} // namespace

uint32_t twiddle(uint32_t x, uint32_t y)
{
    uint32_t r = 0;
    for (int b = 0; b < 12; ++b) {
        r |= ((y >> b) & 1) << (2 * b);
        r |= ((x >> b) & 1) << (2 * b + 1);
    }
    return r;
}

std::optional<Image> decodeTexture(const uint8_t* buf, size_t size, const TexDesc& d, const std::vector<uint16_t>* palette)
{
    const int w = d.w, h = d.h;
    int pix = int(d.fmt & 7);
    const uint32_t lay = (d.fmt >> 8) & 0xFF;
    if (w <= 0 || h <= 0 || w > 2048 || h > 2048 || d.off >= size) return std::nullopt;   // (no picture is larger)
    const uint8_t* data = buf + d.off;
    const size_t avail = size - d.off;
    const size_t n = size_t(w) * size_t(h);
    std::vector<uint16_t> v(n);   // texels, row y = stored row y (bottom-up)
    auto texels16 = [&](size_t want, size_t& count) {   // numpy frombuffer(data[:want], '<u2'): an odd byte count fails
        const size_t L = std::min(avail, want);
        if (L % 2) return false;
        count = L / 2;
        return true;
    };
    if (lay == 0x09) {
        size_t count;
        if (!texels16(n * 2, count) || count != n) return std::nullopt;
        for (size_t i = 0; i < n; ++i) v[i] = le16(data + 2 * i);
    } else if (lay == 0x01 || lay == 0x0D) {
        size_t count;
        if (!texels16(n * 2, count)) return std::nullopt;
        const std::vector<uint32_t> t = blockIndex(w, h);
        for (size_t i = 0; i < n; ++i) {
            if (t[i] >= count) return std::nullopt;
            v[i] = le16(data + 2 * size_t(t[i]));
        }
    } else if (lay == 0x03) {
        if (avail < 2048 || w % 2 || h % 2) return std::nullopt;
        const int bw = w / 2, bh = h / 2;
        const size_t count = std::min(avail - 2048, size_t(bw) * size_t(bh));
        const std::vector<uint32_t> t = blockIndex(bw, bh);
        for (int by = 0; by < bh; ++by)
            for (int bx = 0; bx < bw; ++bx) {
                const uint32_t k = t[size_t(by) * size_t(bw) + size_t(bx)];
                if (k >= count) return std::nullopt;
                const uint8_t* q = data + 8 * size_t(data[2048 + k]);
                const size_t y0 = size_t(by) * 2, x0 = size_t(bx) * 2;
                v[y0 * size_t(w) + x0] = le16(q);
                v[(y0 + 1) * size_t(w) + x0] = le16(q + 2);
                v[y0 * size_t(w) + x0 + 1] = le16(q + 4);
                v[(y0 + 1) * size_t(w) + x0 + 1] = le16(q + 6);
            }
    } else if (lay == 0x05 || lay == 0x07) {
        const std::vector<uint32_t> t = blockIndex(w, h);
        std::vector<uint8_t> idx(n);
        if (lay == 0x05) {
            const size_t count = std::min(avail, (n + 1) / 2);
            for (size_t i = 0; i < n; ++i) {
                if (t[i] / 2 >= count) return std::nullopt;
                idx[i] = uint8_t((data[t[i] / 2] >> (4 * (t[i] & 1))) & 15);
            }
        } else {
            const size_t count = std::min(avail, n);
            for (size_t i = 0; i < n; ++i) {
                if (t[i] >= count) return std::nullopt;
                idx[i] = data[t[i]];
            }
        }
        if (!palette) {   // a grey ramp
            Image im{w, h, std::vector<uint8_t>(n * 4)};
            for (size_t i = 0; i < n; ++i) {
                const uint8_t g = uint8_t(idx[i] * (lay == 0x05 ? 17 : 1));
                im.rgba[4 * i] = im.rgba[4 * i + 1] = im.rgba[4 * i + 2] = g;
                im.rgba[4 * i + 3] = 255;
            }
            flipRows(im);
            return im;
        }
        if (palette->empty()) return std::nullopt;
        for (size_t i = 0; i < n; ++i) v[i] = (*palette)[std::min<size_t>(idx[i], palette->size() - 1)];
        pix = 0;   // palette colors are ARGB1555
    } else {
        return std::nullopt;
    }
    Image im{w, h, std::vector<uint8_t>(n * 4)};
    for (size_t i = 0; i < n; ++i)
        if (!toRgba(v[i], pix, &im.rgba[4 * i])) return std::nullopt;
    flipRows(im);
    return im;
}

// ---------------------------------------------------------------- models
std::vector<PolEntry> polEntries(const std::vector<uint8_t>& d)
{
    std::vector<PolEntry> out;
    size_t count = 0;
    while (8 * count + 8 <= d.size() && (le32(&d[8 * count]) & 0x7FFFFFFF) != d.size()) ++count;
    for (size_t k = 0; k < count; ++k) {
        if (8 * k + 12 > d.size()) break;
        const uint32_t start = le32(&d[8 * k]), root = le32(&d[8 * k + 4]), end = le32(&d[8 * k + 8]) & 0x7FFFFFFF;
        out.push_back({start & 0x7FFFFFFF, end, root, (start >> 31) != 0});
    }
    return out;
}

std::optional<Model> parseModel(const std::vector<uint8_t>& d, uint32_t root, uint32_t end)
{
    const size_t N = d.size();
    auto in = [&](int64_t off, int64_t n) { return off >= 0 && uint64_t(off + n) <= N; };
    if (!in(root, 0x18)) return std::nullopt;
    Model m;
    m.flags = le32(&d[root + 4]);
    for (int i = 0; i < 4; ++i) m.sphere[size_t(i)] = lef(&d[root + 8 + 4 * size_t(i)]);
    int64_t pos = int64_t(root) + 0x18;
    Chunk* chunk = nullptr;
    while (pos + 4 <= int64_t(end)) {
        if (!in(pos, 4)) return std::nullopt;
        const uint32_t cmd = le32(&d[size_t(pos)]);
        if (cmd == 0) break;
        if (cmd >> 31) {
            if (!in(pos, 0x50)) return std::nullopt;
            Chunk c;
            c.hasWords = true;
            for (size_t i = 0; i < 20; ++i) c.words[i] = le32(&d[size_t(pos) + 4 * i]);
            c.texture = c.words[8] == 0xFFFFFFFFu ? -1 : int64_t(c.words[8]);
            auto fl = [&](int i) { return lef(&d[size_t(pos) + 4 * size_t(i)]); };
            c.diffuse = {fl(12), fl(13), fl(14), fl(11)};
            m.chunks.push_back(std::move(c));
            chunk = &m.chunks.back();
            pos += 0x50;
            continue;
        }
        if (!in(pos + 4, 4)) return std::nullopt;
        const uint32_t count = le32(&d[size_t(pos) + 4]);
        pos += 8;
        Strip st;
        st.ctrl = cmd;
        st.list = (cmd & 8) != 0;
        const uint64_t n = st.list ? uint64_t(count) * 3 : count;
        for (uint64_t k = 0; k < n; ++k) {
            if (!in(pos, 4)) return std::nullopt;
            const uint32_t tag = le32(&d[size_t(pos)]);
            int64_t at;
            if ((cmd & 0x20) && !(tag & 1)) {
                if (!in(pos + 4, 4)) return std::nullopt;
                const int32_t rel = int32_t(le32(&d[size_t(pos) + 4]));
                at = pos + 8 + rel;
                pos += 8;
            } else {
                at = pos;
                pos += 32;
            }
            if (!in(at, 32)) return std::nullopt;
            Vertex vx;
            for (size_t i = 0; i < 8; ++i) vx.v[i] = lef(&d[size_t(at) + 4 * i]);
            st.verts.push_back(vx);
            st.at.push_back(uint32_t(at - int64_t(root)));
        }
        if (!chunk) {
            m.chunks.push_back(Chunk{});
            chunk = &m.chunks.back();
        }
        chunk->strips.push_back(std::move(st));
    }
    return m;
}

bool BlendMode::operator<(const BlendMode& o) const
{
    if (kind != o.kind) return kind < o.kind;
    if (alpha != o.alpha) return alpha < o.alpha;
    return ignoreTexAlpha < o.ignoreTexAlpha;
}

BlendMode blendMode(const Chunk& c)
{
    BlendMode b;
    if (!c.hasWords) return b;
    const uint32_t t = c.words[2];
    const uint32_t src = t >> 29, dst = (t >> 26) & 7, ua = (t >> 20) & 1, ia = (t >> 19) & 1, sh = (t >> 6) & 3;
    b.kind = (src == 1 && dst == 0) ? BlendMode::Opaque : dst == 1 ? BlendMode::Add : BlendMode::Blend;
    const bool textured = c.texture >= 0;
    const double a = ua && (sh == 3 || !textured) ? double(c.diffuse[3]) : 1.0;
    b.alpha = round3(std::min(std::max(a, 0.0), 1.0));
    b.ignoreTexAlpha = ia != 0;
    return b;
}

const char* blendName(BlendMode::Kind k)
{
    return k == BlendMode::Opaque ? "opaque" : k == BlendMode::Add ? "add" : "blend";
}

void applyRenderAlpha(Image& img, const std::array<double, 3>& tint, const BlendMode& mode)
{
    const size_t n = size_t(img.w) * size_t(img.h);
    if (!(tint[0] == 1.0 && tint[1] == 1.0 && tint[2] == 1.0)) {
        const float t[3] = {float(tint[0]), float(tint[1]), float(tint[2])};
        for (size_t i = 0; i < n; ++i)
            for (int c = 0; c < 3; ++c) {
                // numpy float32: (c * t) rounded, then + 0.5 rounded, then truncated
                volatile float m = float(img.rgba[4 * i + size_t(c)]) * t[c];
                const float s = m + 0.5f;
                img.rgba[4 * i + size_t(c)] = uint8_t(s);
            }
    }
    if (mode.kind == BlendMode::Opaque || mode.ignoreTexAlpha)
        for (size_t i = 0; i < n; ++i) img.rgba[4 * i + 3] = 255;
}

std::vector<std::array<const Vertex*, 3>> stripTriangles(const Strip& s)
{
    std::vector<std::array<const Vertex*, 3>> out;
    const auto& v = s.verts;
    if (v.size() < 3) return out;
    if (s.list) {
        for (size_t i = 0; i + 2 < v.size(); i += 3) out.push_back({&v[i], &v[i + 1], &v[i + 2]});
        return out;
    }
    for (size_t i = 0; i + 2 < v.size(); ++i)
        out.push_back(i % 2 == 0 ? std::array<const Vertex*, 3>{&v[i], &v[i + 1], &v[i + 2]}
                                 : std::array<const Vertex*, 3>{&v[i + 1], &v[i], &v[i + 2]});
    return out;
}

// ---------------------------------------------------------------- skeletons
namespace {

struct RawNode {
    uint32_t model;
    float off[3];
    uint32_t flags;
    int16_t slot, cc;
};
bool rawNode(const MemView& m, uint64_t va, RawNode& r)
{
    const uint8_t* p = m.at(va, 24);
    if (!p) return false;
    r.model = le32(p);
    for (int i = 0; i < 3; ++i) r.off[i] = lef(p + 4 + 4 * i);
    r.flags = le32(p + 16);
    r.slot = int16_t(le16(p + 20));
    r.cc = int16_t(le16(p + 22));
    return true;
}

bool visit(const MemView& m, uint64_t va, int parent, int depth, std::vector<SkelNode>& out, std::string& err)
{
    RawNode r;
    if (depth > 64 || out.size() > 512 || !m.valid(va) || !rawNode(m, va, r)) {
        char b[64];
        std::snprintf(b, sizeof b, "bad node at %llx", static_cast<unsigned long long>(va));
        err = b;
        return false;
    }
    const int me = int(out.size());
    out.push_back({r.model, {r.off[0], r.off[1], r.off[2]}, r.flags, r.slot, parent, va});
    for (int i = 0; i < r.cc; ++i) {
        const uint8_t* c = m.at(va + 24 + 4 * uint64_t(i), 4);
        if (!c) {
            err = "bad child pointer";
            return false;
        }
        if (!visit(m, le32(c), me, depth + 1, out, err)) return false;
    }
    return true;
}

} // namespace

bool readSkeleton(const MemView& m, uint64_t root, std::vector<SkelNode>& out, std::string& err)
{
    out.clear();
    return visit(m, root, -1, 0, out, err);
}

std::vector<uint64_t> findNodeTrees(const MemView& m, uint64_t lo, uint64_t hi, const std::set<uint32_t>& validModels)
{
    struct Cand {
        uint32_t model;
        std::vector<uint64_t> kids;
    };
    std::map<uint64_t, Cand> cand;
    for (uint64_t va = lo; va + 24 < hi; va += 4) {
        RawNode r;
        if (!rawNode(m, va, r)) continue;
        if (r.model != 0 && !validModels.count(r.model)) continue;
        if (r.cc < 0 || r.cc > 8 || r.slot < 0 || r.slot >= 128) continue;
        bool bad = false;
        for (float f : r.off) {
            const double v = f;
            if (std::fabs(v) > 1000 || (v != 0 && std::fabs(v) < 1e-6)) bad = true;
        }
        if (bad) continue;
        Cand c{r.model, {}};
        for (int i = 0; i < r.cc && !bad; ++i) {
            const uint8_t* p = m.at(va + 24 + 4 * uint64_t(i), 4);
            if (!p) { bad = true; break; }
            const uint64_t k = le32(p);
            if (k < lo || k >= hi) bad = true;
            c.kids.push_back(k);
        }
        if (!bad) cand.emplace(va, std::move(c));
    }
    for (bool changed = true; changed;) {
        changed = false;
        for (auto it = cand.begin(); it != cand.end();) {
            bool ok = true;
            for (uint64_t k : it->second.kids) ok = ok && cand.count(k);
            if (!ok) {
                it = cand.erase(it);
                changed = true;
            } else {
                ++it;
            }
        }
    }
    std::set<uint64_t> kids;
    for (const auto& [va, c] : cand) kids.insert(c.kids.begin(), c.kids.end());
    std::vector<uint64_t> roots;
    for (const auto& [r, c] : cand) {
        if (kids.count(r) || c.kids.empty()) continue;
        std::vector<uint64_t> stack = {r};
        int seen = 0, drawn = 0;
        while (!stack.empty() && seen <= 4096) {
            const uint64_t v = stack.back();
            stack.pop_back();
            ++seen;
            const Cand& cv = cand.at(v);
            drawn += cv.model != 0;
            stack.insert(stack.end(), cv.kids.begin(), cv.kids.end());
        }
        if (seen > 4096) continue;   // (a loop: not a tree)
        if (seen >= 2 && drawn) roots.push_back(r);
    }
    return roots;
}

// ---------------------------------------------------------------- motions
std::optional<Motion> parseMotion(const uint8_t* block, size_t size)
{
    if (size < 8) return std::nullopt;
    const uint32_t frames = le32(block);
    if (!(frames > 0 && frames < 100000)) return std::nullopt;
    const uint64_t body = size - 4;
    for (int n = 1; n < 200; ++n) {
        const uint64_t stride = (12 + 6 * uint64_t(n) + 3) & ~uint64_t(3);
        if (frames * stride != body && frames * stride + 4 != body) continue;
        Motion m;
        m.frames = int(frames);
        m.nodes = n;
        m.root.resize(size_t(frames) * 3);
        m.rot.resize(size_t(frames) * size_t(n) * 3);
        for (uint32_t f = 0; f < frames; ++f) {
            const uint8_t* fr = block + 4 + f * stride;
            for (int i = 0; i < 3; ++i) m.root[size_t(f) * 3 + size_t(i)] = lef(fr + 4 * i);
            for (int i = 0; i < 3 * n; ++i) m.rot[(size_t(f) * size_t(n)) * 3 + size_t(i)] = int16_t(le16(fr + 12 + 2 * i));
        }
        return m;
    }
    return std::nullopt;
}

} // namespace hotd::hotd2
