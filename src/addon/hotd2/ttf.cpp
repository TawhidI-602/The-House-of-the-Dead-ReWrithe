// HOTD2 add-on: the TrueType writer (ttf.h). Tables: OS/2 cmap glyf head hhea hmtx loca maxp name post.
#include "addon/hotd2/ttf.h"

#include <algorithm>
#include <map>

namespace hotd::hotd2 {

namespace {

struct Out {
    std::vector<uint8_t> d;
    void u8(uint32_t v) { d.push_back(uint8_t(v)); }
    void u16(uint32_t v) { u8(v >> 8), u8(v); }
    void u32(uint32_t v) { u16(v >> 16), u16(v); }
    void pad() { while (d.size() % 4) u8(0); }
};

uint32_t checksum(const std::vector<uint8_t>& d)
{
    uint32_t sum = 0;
    for (size_t i = 0; i < d.size(); ++i) sum += uint32_t(d[i]) << (24 - 8 * (i % 4));
    return sum;
}

} // namespace

std::vector<uint8_t> writeTtf(const TtfFont& f)
{
    const size_t n = f.glyphs.size();
    Out glyf, loca, hmtx;
    int xMin = 0, yMin = 0, xMax = 0, yMax = 0, maxAdvance = 0, minLsb = 0, minRsb = 0, maxExtent = 0;
    size_t maxPoints = 0, maxContours = 0;
    bool first = true;
    std::map<char32_t, size_t> chars;
    for (size_t g = 0; g < n; ++g) {
        const TtfGlyph& gl = f.glyphs[g];
        if (gl.code) chars[gl.code] = g;
        loca.u32(uint32_t(glyf.d.size()));
        hmtx.u16(uint32_t(gl.advance)), hmtx.u16(uint32_t(gl.bearing));
        maxAdvance = std::max(maxAdvance, gl.advance);
        if (gl.rects.empty()) continue;
        TtfRect box = gl.rects.front();
        for (const TtfRect& r : gl.rects)
            box = {std::min(box.x0, r.x0), std::min(box.y0, r.y0), std::max(box.x1, r.x1), std::max(box.y1, r.y1)};
        const int rsb = gl.advance - gl.bearing - (box.x1 - box.x0);
        xMin = first ? box.x0 : std::min(xMin, box.x0), yMin = first ? box.y0 : std::min(yMin, box.y0);
        xMax = first ? box.x1 : std::max(xMax, box.x1), yMax = first ? box.y1 : std::max(yMax, box.y1);
        minLsb = first ? gl.bearing : std::min(minLsb, gl.bearing), minRsb = first ? rsb : std::min(minRsb, rsb);
        maxExtent = std::max(maxExtent, gl.bearing + box.x1 - box.x0);
        first = false;
        maxContours = std::max(maxContours, gl.rects.size()), maxPoints = std::max(maxPoints, 4 * gl.rects.size());
        glyf.u16(uint32_t(gl.rects.size()));
        for (int v : {box.x0, box.y0, box.x1, box.y1}) glyf.u16(uint32_t(v));
        for (size_t i = 0; i < gl.rects.size(); ++i) glyf.u16(uint32_t(4 * i + 3));
        glyf.u16(0);                                            // no instructions
        for (size_t i = 0; i < 4 * gl.rects.size(); ++i) glyf.u8(1);   // on the curve, 16-bit steps
        std::vector<int> xs, ys;
        for (const TtfRect& r : gl.rects) {   // clockwise
            xs.insert(xs.end(), {r.x0, r.x0, r.x1, r.x1});
            ys.insert(ys.end(), {r.y0, r.y1, r.y1, r.y0});
        }
        for (const std::vector<int>* v : {&xs, &ys}) {
            int last = 0;
            for (int p : *v) glyf.u16(uint32_t(p - last)), last = p;
        }
        glyf.pad();
    }
    loca.u32(uint32_t(glyf.d.size()));

    Out cmap;
    {
        const size_t segs = chars.size() + 1;   // one a character, and the closing one
        cmap.u16(0), cmap.u16(1), cmap.u16(3), cmap.u16(1), cmap.u32(12);
        cmap.u16(4), cmap.u16(uint32_t(16 + 8 * segs)), cmap.u16(0), cmap.u16(uint32_t(2 * segs));
        uint32_t power = 1, log = 0;
        while (power * 2 <= segs) power *= 2, ++log;
        cmap.u16(2 * power), cmap.u16(log), cmap.u16(uint32_t(2 * (segs - power)));
        for (const auto& [c, g] : chars) cmap.u16(c);
        cmap.u16(0xFFFF), cmap.u16(0);
        for (const auto& [c, g] : chars) cmap.u16(c);
        cmap.u16(0xFFFF);
        for (const auto& [c, g] : chars) cmap.u16(uint32_t(g) - c);
        cmap.u16(1);
        for (size_t i = 0; i < segs; ++i) cmap.u16(0);
    }

    Out head;
    head.u32(0x00010000), head.u32(0x00010000), head.u32(0), head.u32(0x5F0F3CF5);
    head.u16(3), head.u16(uint32_t(f.unitsPerEm));
    for (int i = 0; i < 4; ++i) head.u32(0);   // dates
    for (int v : {xMin, yMin, xMax, yMax}) head.u16(uint32_t(v));
    head.u16(0), head.u16(8), head.u16(2), head.u16(1), head.u16(0);   // 32-bit loca

    Out hhea;
    hhea.u32(0x00010000);
    for (int v : {f.ascent, -f.descent, 0, maxAdvance, minLsb, minRsb, maxExtent, 1, 0, 0, 0, 0, 0, 0, 0})
        hhea.u16(uint32_t(v));
    hhea.u16(uint32_t(n));

    Out maxp;
    maxp.u32(0x00010000);
    for (size_t v : {n, maxPoints, maxContours, size_t(0), size_t(0), size_t(2), size_t(0), size_t(0), size_t(0),
                     size_t(0), size_t(0), size_t(0), size_t(0), size_t(0)})
        maxp.u16(uint32_t(v));

    Out os2;
    size_t advances = 0;
    for (const TtfGlyph& g : f.glyphs) advances += size_t(g.advance);
    os2.u16(4), os2.u16(uint32_t(advances / std::max<size_t>(n, 1))), os2.u16(400), os2.u16(5), os2.u16(0);
    for (int i = 0; i < 11; ++i) os2.u16(0);   // sub / superscript, strikeout, family class
    for (int i = 0; i < 10; ++i) os2.u8(0);    // panose
    os2.u32(1), os2.u32(0), os2.u32(0), os2.u32(0);
    for (char c : {'R', 'W', 'R', 'T'}) os2.u8(uint8_t(c));
    os2.u16(0x40), os2.u16(chars.empty() ? 0 : chars.begin()->first), os2.u16(chars.empty() ? 0 : chars.rbegin()->first);
    os2.u16(uint32_t(f.ascent)), os2.u16(uint32_t(-f.descent)), os2.u16(0);
    os2.u16(uint32_t(f.ascent)), os2.u16(uint32_t(f.descent));
    os2.u32(1), os2.u32(0);
    os2.u16(0), os2.u16(0), os2.u16(0), os2.u16(32), os2.u16(0);

    Out name;
    {
        const std::string texts[6] = {f.family, "Regular", f.unique, f.family, "Version 1.000", f.postScript};
        name.u16(0), name.u16(6), name.u16(6 + 12 * 6);
        size_t at = 0;
        for (int i = 0; i < 6; ++i) {
            name.u16(3), name.u16(1), name.u16(0x409), name.u16(uint32_t(i + 1));
            name.u16(uint32_t(2 * texts[i].size())), name.u16(uint32_t(at));
            at += 2 * texts[i].size();
        }
        for (const std::string& t : texts)
            for (char c : t) name.u16(uint8_t(c));
    }

    Out post;
    post.u32(0x00030000), post.u32(0), post.u32(0);
    for (int i = 0; i < 5; ++i) post.u32(0);

    const std::pair<const char*, const Out*> tables[] = {{"OS/2", &os2},  {"cmap", &cmap}, {"glyf", &glyf}, {"head", &head},
                                                         {"hhea", &hhea}, {"hmtx", &hmtx}, {"loca", &loca}, {"maxp", &maxp},
                                                         {"name", &name}, {"post", &post}};
    constexpr uint32_t count = uint32_t(std::size(tables));
    Out font;
    font.u32(0x00010000), font.u16(count), font.u16(128), font.u16(3), font.u16(count * 16 - 128);
    size_t at = 12 + 16 * count, headAt = 0;
    for (const auto& [tag, t] : tables) {
        for (int i = 0; i < 4; ++i) font.u8(uint8_t(tag[i]));
        font.u32(checksum(t->d)), font.u32(uint32_t(at)), font.u32(uint32_t(t->d.size()));
        if (t == &head) headAt = at;
        at += (t->d.size() + 3) / 4 * 4;
    }
    for (const auto& [tag, t] : tables) {
        font.d.insert(font.d.end(), t->d.begin(), t->d.end());
        font.pad();
    }
    const uint32_t adjust = 0xB1B0AFBAu - checksum(font.d);
    for (int i = 0; i < 4; ++i) font.d[headAt + 8 + size_t(i)] = uint8_t(adjust >> (24 - 8 * i));
    return font.d;
}

} // namespace hotd::hotd2
