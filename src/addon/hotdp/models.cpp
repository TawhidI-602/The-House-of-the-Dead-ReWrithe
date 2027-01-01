// HOTD1 prototype add-on: the models (models.h). Our own code.
#include "addon/hotdp/models.h"

#include "util/png.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <set>

namespace hotd::hotdp {

namespace {

namespace fs = std::filesystem;

constexpr const char* kAxe = "axe-prototype";
// (no wings: the body parts that had them are the prototype's; the third kind, BO_dkillerb, has area 3's colors)
constexpr const char* kKenfis = "kenfis-prototype";
constexpr uint32_t kTextureBank = 0x200000;   // words

uint32_t rd16(const std::vector<uint8_t>& m, size_t a) { return a + 2 <= m.size() ? uint32_t(m[a]) | uint32_t(m[a + 1]) << 8 : 0; }
uint32_t rd32(const std::vector<uint8_t>& m, size_t a) { return rd16(m, a) | rd16(m, a + 2) << 16; }
float rdf(const std::vector<uint8_t>& m, size_t a)
{
    const uint32_t v = rd32(m, a);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
// The texture ROM by the game's word address. The region holds the two chip pairs whole, one after the other: an address
// below 0x200000 is in the first pair, 0x200000 and up in the second (its first half), 0x400000 and up in the second
// again (measured word by word against the final game's models)
uint16_t textureWord(const Regions& r, uint32_t a)
{
    const uint32_t at = a < kTextureBank ? a : a < 2 * kTextureBank ? a + kTextureBank : a;
    return uint16_t(rd16(r.textures, size_t(at) * 2));
}

// Kenfis in one version for every dog (user 12-27: "I thought there was different versions to choose from"): the three
// release types (0, 8, 40) share one part tree; each row is that type's part models in the same order (the tree's 20
// nodes, then its damage steps). A prototype part's ID is the release one less a fixed step (measured on both trees)
constexpr uint16_t kDogParts[3][30] = {
    {0x84A, 0x84C, 0x853, 0x840, 0x857, 0x84D, 0x854, 0x841, 0x858, 0x84E, 0x842, 0x83F, 0x848, 0x85A, 0x856, 0x85C, 0x846, 0x859, 0x855, 0x85B,
     0x843, 0x844, 0x845, 0x849, 0x847, 0x84F, 0x850, 0x851, 0x852, 0},
    {0x868, 0x869, 0x870, 0x85E, 0x874, 0x86A, 0x871, 0x85F, 0x875, 0x86B, 0x860, 0x85D, 0x866, 0x877, 0x873, 0x879, 0x864, 0x876, 0x872, 0x878,
     0x861, 0x862, 0x863, 0x867, 0x865, 0x86C, 0x86D, 0x86E, 0x86F, 0},
    {0xB86, 0xB87, 0xB8E, 0xB7C, 0xB92, 0xB88, 0xB8F, 0xB7D, 0xB93, 0xB89, 0xB7E, 0xB7B, 0xB84, 0xB95, 0xB91, 0xB97, 0xB82, 0xB94, 0xB90, 0xB96,
     0xB7F, 0xB80, 0xB81, 0xB85, 0xB83, 0xB8A, 0xB8B, 0xB8C, 0xB8D, 0},
};
constexpr const char* kDogMembers[3] = {"kenfis-1", "kenfis-2", "kenfis-3"};

uint16_t dogProto(int version, uint16_t release)
{
    return uint16_t(release - (version == 0 ? (release <= 0x84B ? 0x6F : 0x70) : version == 1 ? 0x70 : 0x75));
}

std::vector<ModelSwap> makeSwaps()
{
    std::vector<ModelSwap> swaps = {
        {kAxe, 0x5bb, 0x568, 1, {7, 147}},
        {kAxe, 0x5da, 0x587, 1, {7, 147}},
        {kAxe, 0x5bc, 0x569, 1, {7, 211}},
        {kAxe, 0x5bd, 0x56a, 1, {7, 211}},
        {kAxe, 0x5be, 0x56b, 1, {7, 211}},
        {kAxe, 0x5bf, 0x56c, 1, {7, 211}},
        {kAxe, 0x5c0, 0x56d, 1, {7, 211}},
        {kAxe, 0x5c1, 0x56e, 1, {7, 211}},
        {kAxe, 0x5c2, 0x56f, 1, {7, 211}},
        {kAxe, 0x5c3, 0x570, 1, {7, 211}},
        {kAxe, 0x5c4, 0x571, 1, {7, 211}},
        {kAxe, 0x5c5, 0x572, 1, {7, 211}},
        {kAxe, 0x5c6, 0x573, 1, {7, 211}},
        {kAxe, 0x5c7, 0x574, 1, {7, 211}},
        {kAxe, 0x5c8, 0x575, 1, {7, 211}},
        {kAxe, 0x5c9, 0x576, 1, {7, 211}},
        {kAxe, 0x5ca, 0x577, 1, {7, 211}},
        {kAxe, 0x5cb, 0x578, 1, {7, 211}},
        {kAxe, 0x5cc, 0x579, 1, {7, 211}},
        {kAxe, 0x5cd, 0x57a, 1, {7, 211}},
        {kAxe, 0x5ce, 0x57b, 1, {7, 211}},
        {kAxe, 0x5cf, 0x57c, 1, {7, 211}},
        {kAxe, 0x5d0, 0x57d, 1, {7, 211}},
        {kAxe, 0x5d1, 0x57e, 1, {7, 211}},
        {kAxe, 0x5d2, 0x57f, 1, {7, 211}},
        {kAxe, 0x5d3, 0x580, 1, {7, 211}},
        {kAxe, 0x5d4, 0x581, 1, {7, 211}},
        {kAxe, 0x5d5, 0x582, 1, {7, 211}},
        {kAxe, 0x5d6, 0x583, 1, {7, 211}},
        {kAxe, 0x5d7, 0x584, 1, {7, 211}},
        {kAxe, 0x5d8, 0x585, 1, {7, 211}},
        {kAxe, 0x5d9, 0x586, 1, {7, 211}},
        {kAxe, 0x5dd, 0x58a, 1, {7, 12, 211}},
        {kAxe, 0x5de, 0x58b, 1, {7, 12, 211}},
        {kKenfis, 0x842, 0x7d3, 1, {7, 537, 538, 539}},
        {kKenfis, 0x843, 0x7d4, 1, {4, 7, 12, 537, 538, 539}},
        {kKenfis, 0x844, 0x7d5, 1, {4, 12, 538, 539}},
        {kKenfis, 0x845, 0x7d6, 1, {12, 539}},
        {kKenfis, 0x84e, 0x7de, 1, {4, 538, 539}},
        {kKenfis, 0x84f, 0x7df, 1, {538, 539}},
        {kKenfis, 0x850, 0x7e0, 1, {538, 539}},
        {kKenfis, 0x851, 0x7e1, 1, {538, 539}},
        {kKenfis, 0x852, 0x7e2, 1, {538, 539}},
        {kKenfis, 0x860, 0x7f0, 1, {7, 10, 537, 538}},
        {kKenfis, 0x861, 0x7f1, 1, {4, 7, 10, 12, 537, 538}},
        {kKenfis, 0x862, 0x7f2, 1, {4, 10, 12, 538}},
        {kKenfis, 0x863, 0x7f3, 1, {10, 12}},
        {kKenfis, 0x868, 0x7f8, 1, {10, 542}},
        {kKenfis, 0x86b, 0x7fb, 1, {4, 10, 538, 539}},
        {kKenfis, 0x86c, 0x7fc, 1, {10, 538}},
        {kKenfis, 0x86d, 0x7fd, 1, {10, 538}},
        {kKenfis, 0x86e, 0x7fe, 1, {10, 538}},
        {kKenfis, 0x86f, 0x7ff, 1, {10, 538}},
        {kKenfis, 0xb7b, 0xb06, 3, {7, 852, 853}},
        {kKenfis, 0xb7c, 0xb07, 3, {853}},
        {kKenfis, 0xb7d, 0xb08, 3, {853}},
        {kKenfis, 0xb7e, 0xb09, 3, {7, 10, 852, 853}},
        {kKenfis, 0xb7f, 0xb0a, 3, {4, 7, 10, 12, 852, 853}},
        {kKenfis, 0xb80, 0xb0b, 3, {4, 10, 12, 853}},
        {kKenfis, 0xb81, 0xb0c, 3, {10, 12}},
        {kKenfis, 0xb82, 0xb0d, 3, {10}},
        {kKenfis, 0xb83, 0xb0e, 3, {10, 12}},
        {kKenfis, 0xb84, 0xb0f, 3, {10}},
        {kKenfis, 0xb85, 0xb10, 3, {10, 12}},
        {kKenfis, 0xb86, 0xb11, 3, {10, 532}},
        {kKenfis, 0xb87, 0xb12, 3, {10}},
        {kKenfis, 0xb88, 0xb13, 3, {10}},
        {kKenfis, 0xb89, 0xb14, 3, {4, 10, 853, 854}},
        {kKenfis, 0xb8a, 0xb15, 3, {10, 853}},
        {kKenfis, 0xb8b, 0xb16, 3, {10, 853}},
        {kKenfis, 0xb8c, 0xb17, 3, {10, 853}},
        {kKenfis, 0xb8d, 0xb18, 3, {10, 853}},
        {kKenfis, 0xb8e, 0xb19, 3, {10, 853}},
        {kKenfis, 0xb8f, 0xb1a, 3, {10, 853}},
        {kKenfis, 0xb90, 0xb1b, 3, {853}},
        {kKenfis, 0xb91, 0xb1c, 3, {853}},
        {kKenfis, 0xb92, 0xb1d, 3, {853}},
        {kKenfis, 0xb93, 0xb1e, 3, {853}},
        {kKenfis, 0xb94, 0xb1f, 3, {10, 853}},
        {kKenfis, 0xb95, 0xb20, 3, {10, 853}},
        {kKenfis, 0xb96, 0xb21, 3, {853}},
        {kKenfis, 0xb97, 0xb22, 3, {853}},
    };
    // (no palette entry of the target model counts as its own: the colours as the screen shows them, the same on all three)
    for (int k = 0; k < 3; ++k)
        for (int t = 0; t < 3; ++t)
            for (int i = 0; kDogParts[t][i]; ++i)
                swaps.push_back({kDogMembers[k], kDogParts[t][i], dogProto(k, kDogParts[k][i]), k == 2 ? 3 : 1, {}});
    // the wings and the red eyes by themselves (user 12-28: "for the kenfis make the wing a option, and the triangle red
    // eye"): the wings are on the release's chest, the eyes on the prototype's head; each with its damage steps
    const std::vector<ModelSwap> dogs = swaps;
    const auto within = [](uint16_t id, std::initializer_list<std::pair<uint16_t, uint16_t>> spans) {
        return std::any_of(spans.begin(), spans.end(), [&](const auto& s) { return id >= s.first && id <= s.second; });
    };
    for (const ModelSwap& d : dogs) {
        if (d.member != kKenfis) continue;
        const bool chest = within(d.id, {{0x84E, 0x852}, {0x86B, 0x86F}, {0xB89, 0xB8D}}), head = within(d.id, {{0x842, 0x845}, {0x860, 0x863}, {0xB7E, 0xB81}});
        if (!chest && !head) continue;
        ModelSwap theirs = d, own = {chest ? "kenfis-wings" : "kenfis-no-eyes", d.id, 0, d.area, {}};
        theirs.member = chest ? "kenfis-no-wings" : "kenfis-eyes";
        swaps.push_back(theirs), swaps.push_back(own);
    }
    return swaps;
}

// a texel of a 1024 x 2048 texture block (main_data, 4 bits a texel, a word 2 x 2 of them) as the 2048 x 1024 sheet the
// polygons address
int texel(const Regions& r, int block, int x, int y)
{
    x &= 2047, y &= 1023;
    const int ry = y + (x >= 1024 ? 1024 : 0), rx = x & 1023;
    const uint32_t w = rd16(r.main_data, size_t(block) * 0x100000 + size_t((ry / 2) * 512 + rx / 2) * 2);
    return int(w >> (12 - 4 * (rx & 1) - 8 * (ry & 1))) & 15;
}

// The colour a 5-bit palette component has at a brightness 0..63, as the game fills its colour table (maincpu 0x13F20's
// curve for the plain rows; rows 1, 3 ... 27 are the area's ramps in the program)
int rowColour(const Regions& r, const ModelLayout& l, int area, int channel, int row, int bright)
{
    if ((row & 1) && row <= 27) {
        const size_t p = rd32(r.maincpu, rd32(r.maincpu, l.rowLists + 4 * size_t(area)) + 4 * size_t(row / 2));
        auto at = [&](int b, int c) { const size_t a = p + size_t(b) * 3 + size_t(c); return a < r.maincpu.size() ? int(r.maincpu[a]) : 0; };
        // a ramp that ends before 63: its last colour (the steps after it are not colours)
        auto lum = [&](int b) { return 299 * at(b, 0) + 587 * at(b, 1) + 114 * at(b, 2); };
        for (int b = 48; b <= bright; ++b)
            if (at(b - 1, 0) >= 0xF0 && at(b - 1, 1) >= 0xF0 && at(b - 1, 2) >= 0xF0 && lum(b) * 10 < lum(b - 1) * 6) {
                bright = b - 1;
                break;
            }
        return at(bright, channel);
    }
    const float c = float(row * 8 + row / 4) / 255.0f;
    const float m = float(double(std::sqrt(c) * 0.5f) + 0.5 * double(c) * double(c));
    const float x = (float(bright) / 63.0f) * m;
    const float y = float(double(std::sqrt(x) * 0.5f) + 0.5 * double(x) * double(x));
    return std::min(int(y * 255.0f), 255);
}

struct Picture8 {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
};

// The picture of a polygon's texture (mirrored axes doubled, as the polygon's UVs expect). `own`: the game's model has
// the polygon's palette entry, so the values are those of the game's colour table (as hotd --export-models writes them,
// and the engine then draws them with the model's own colours); else the colours the screen shows at full light
Picture8 picture(const Regions& r, const ModelLayout& l, int area, const Polygon& p, bool own)
{
    const uint16_t* h = p.header;
    const bool textured = (h[0] >> 14) & 1, mirrorX = textured && ((h[0] >> 8) & 1), mirrorY = textured && ((h[0] >> 9) & 1);
    const bool translucent = textured && ((h[0] >> 13) & 1);
    const int w = textured ? 32 << (h[0] & 7) : 8, hh = textured ? 32 << ((h[0] >> 3) & 7) : 8;
    const int x0 = 32 * (h[2] & 63), y0 = 32 * ((h[2] >> 6) & 31), block = (h[2] >> 12) & 1 ? area : 0;
    const int entry = h[3] >> 6;
    uint32_t colour = 0x801F;   // entry 1023: the blood colour the game sets every frame (red)
    if (entry != 1023) {
        const size_t rec = l.palettes[entry < 500 ? 0 : size_t(area)];
        const uint32_t at = uint32_t(entry < 500 ? entry : entry - 500);
        colour = at < rd16(r.maincpu, rec) ? rd16(r.maincpu, rec + 2 + 2 * size_t(at)) : 0;
    }
    uint8_t shade[16][3];
    for (int s = 0; s < 16; ++s) {
        const size_t at = size_t(l.lumaTable) + size_t(h[1] & 255) * 128 + size_t(s) * 8;
        const int lum = textured && at < r.main_data.size() ? r.main_data[at] : 64;
        const int b = textured ? std::min(lum * 255 / 256, 63) : 63;
        for (int c = 0; c < 3; ++c) {
            int v = rowColour(r, l, area, c, int(colour >> (5 * c)) & 31, b);
            if (!own) v = std::clamp(((v - 64) * 255 + 95) / 191, 0, 255);
            shade[s][c] = uint8_t(v);
        }
    }
    Picture8 out;
    out.w = mirrorX ? 2 * w : w, out.h = mirrorY ? 2 * hh : hh;
    out.rgba.resize(size_t(out.w) * size_t(out.h) * 4);
    for (int y = 0; y < out.h; ++y)
        for (int x = 0; x < out.w; ++x) {
            const int sx = x < w ? x : 2 * w - 1 - x, sy = y < hh ? y : 2 * hh - 1 - y;
            const int s = textured ? texel(r, block, x0 + sx, y0 + sy) : 0;
            uint8_t* o = &out.rgba[4 * (size_t(y) * size_t(out.w) + size_t(x))];
            std::copy_n(shade[s], 3, o);
            o[3] = translucent && s == 15 ? 0 : 255;
        }
    return out;
}

// one material's triangles
struct Prim {
    std::vector<float> pos, nrm, uv;
    std::string image;
    bool cut = false;
    bool blood = false;   // the game's blood colour: follows the player's Blood Color (docs/modding/models.md, "shape")
};

bool writeGlb(const fs::path& file, const std::vector<Prim>& prims, std::string& err)
{
    std::string views, accessors, meshPrims, materials, images, textures;
    std::vector<uint8_t> bin;
    int accessor = 0;
    auto add = [&](const std::vector<float>& a, const char* type, int width, bool bounds) {
        char s[256];
        std::snprintf(s, sizeof s, "{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu}", bin.size(), a.size() * 4);
        views += (views.empty() ? "" : ",") + std::string(s);
        const size_t at = bin.size();
        bin.resize(at + a.size() * 4);
        std::memcpy(bin.data() + at, a.data(), a.size() * 4);
        std::snprintf(s, sizeof s, "{\"bufferView\":%d,\"componentType\":5126,\"count\":%zu,\"type\":\"%s\"", accessor,
                      a.size() / size_t(width), type);
        std::string acc = s;
        if (bounds) {
            float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
            for (size_t i = 0; i < a.size(); ++i) lo[i % 3] = std::min(lo[i % 3], a[i]), hi[i % 3] = std::max(hi[i % 3], a[i]);
            std::snprintf(s, sizeof s, ",\"min\":[%.9g,%.9g,%.9g],\"max\":[%.9g,%.9g,%.9g]", lo[0], lo[1], lo[2], hi[0], hi[1], hi[2]);
            acc += s;
        }
        accessors += (accessors.empty() ? "" : ",") + acc + "}";
        return accessor++;
    };
    for (size_t i = 0; i < prims.size(); ++i) {
        const Prim& p = prims[i];
        const int pos = add(p.pos, "VEC3", 3, true), nrm = add(p.nrm, "VEC3", 3, false), uv = add(p.uv, "VEC2", 2, false);
        const std::string n = std::to_string(i), sep = i ? "," : "";
        meshPrims += sep + "{\"attributes\":{\"POSITION\":" + std::to_string(pos) + ",\"NORMAL\":" + std::to_string(nrm) +
                     ",\"TEXCOORD_0\":" + std::to_string(uv) + "},\"material\":" + n + "}";
        materials += sep + "{\"name\":\"proto_" + n + "\"," + (p.cut ? "\"alphaMode\":\"MASK\"," : "") +
                     (p.blood ? "\"extras\":{\"blood\":\"shape\"}," : "") +
                     "\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":" + n + "}}}";
        images += sep + "{\"uri\":\"" + p.image + "\"}";
        textures += sep + "{\"source\":" + n + "}";
    }
    std::string json = "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],"
                       "\"meshes\":[{\"primitives\":[" + meshPrims + "]}],\"materials\":[" + materials + "],\"textures\":[" + textures +
                       "],\"images\":[" + images + "],\"accessors\":[" + accessors + "],\"bufferViews\":[" + views +
                       "],\"buffers\":[{\"byteLength\":" + std::to_string(bin.size()) + "}]}";
    while (json.size() % 4) json += ' ';
    std::ofstream out(file, std::ios::binary);
    auto u32 = [&](size_t v) {
        for (int k = 0; k < 4; ++k) out.put(char((v >> (8 * k)) & 255));
    };
    u32(0x46546C67), u32(2), u32(12 + 8 + json.size() + 8 + bin.size());
    u32(json.size()), u32(0x4E4F534A);
    out.write(json.data(), std::streamsize(json.size()));
    u32(bin.size()), u32(0x004E4942);
    out.write(reinterpret_cast<const char*>(bin.data()), std::streamsize(bin.size()));
    out.flush();
    if (!out) err = "Cannot write a model of the pack";
    return bool(out);
}

} // namespace

const std::vector<ModelSwap>& modelSwaps()
{
    static const std::vector<ModelSwap> s = makeSwaps();
    return s;
}

bool hasModels(const Regions& r, const ModelLayout& l)
{
    return r.main_data.size() >= size_t(l.modelTable) + 16 * 0x13B6 && !r.polygons.empty() && !r.textures.empty();
}

bool decodeModel(const Regions& r, uint32_t protoId, std::vector<Polygon>& out, const ModelLayout& l)
{
    out.clear();
    if (protoId < 2) return false;
    const size_t rec = size_t(l.modelTable) + 16 * size_t(protoId - 2);
    size_t tp = rd32(r.main_data, rec), th = rd32(r.main_data, rec + 4);
    const uint32_t address = rd32(r.main_data, rec + 8), links = rd32(r.main_data, rec + 12);
    if ((address & 0xFF800000) != 0x800000 || links == 0 || links >= 4000) return false;
    size_t q = size_t(address & 0x7FFFFF) + 6;   // words
    float p0[3], p1[3];
    for (int k = 0; k < 3; ++k) p0[k] = rdf(r.polygons, (q - 6 + size_t(k)) * 4), p1[k] = rdf(r.polygons, (q - 3 + size_t(k)) * 4);
    for (uint32_t n = 0; n <= links + 1; ++n, q += 10) {
        if ((q + 10) * 4 > r.polygons.size()) return false;
        const uint32_t attr = rd32(r.polygons, q * 4);
        if ((attr & 3) == 0) break;
        float nrm[3], pa[3], pb[3];
        for (int k = 0; k < 3; ++k) {
            nrm[k] = rdf(r.polygons, (q + 1 + size_t(k)) * 4);
            pa[k] = rdf(r.polygons, (q + 4 + size_t(k)) * 4);
            pb[k] = rdf(r.polygons, (q + 7 + size_t(k)) * 4);
        }
        const int corners = attr & 1 ? 4 : 3, link = (attr >> 8) & 3;
        if (link != 0) {   // (0: hidden, only moves the edge)
            Polygon p;
            p.corners = corners;
            const float* v[4] = {p1, p0, pa, pb};
            for (int i = 0; i < corners; ++i) {
                std::copy_n(v[i], 3, p.pos[i]);
                p.uv[i][0] = float(textureWord(r, uint32_t(tp + 2 * size_t(i) + 1))) / 8.0f;   // v, u: 13.3 texels
                p.uv[i][1] = float(textureWord(r, uint32_t(tp + 2 * size_t(i)))) / 8.0f;
            }
            for (int i = 0; i < 4; ++i) p.header[i] = textureWord(r, uint32_t(th + size_t(i)));
            std::copy_n(nrm, 3, p.normal);
            out.push_back(p);
        }
        tp += 2 * size_t(corners);
        const int step = (attr >> 12) & 0x1F;
        th += size_t(ptrdiff_t(step & 0x10 ? step - 32 : step) * 4);
        if (corners == 3) std::copy_n(pa, 3, pb);
        if (link == 0 || link == 2) std::copy_n(pa, 3, p0), std::copy_n(pb, 3, p1);
        else if (link == 1) std::copy_n(pa, 3, p1);
        else std::copy_n(pb, 3, p0);
    }
    return !out.empty();
}

bool writeModels(const Regions& r, const std::string& member, const fs::path& dir, std::string& sections, std::string& err,
                 const ModelLayout& l)
{
    const fs::path models = dir / "models";
    std::error_code ec;
    fs::create_directories(models, ec);
    std::set<std::string> written;
    for (const ModelSwap& m : modelSwaps()) {
        if (member != m.member) continue;
        if (m.proto == 0) {   // the game's own
            char own[96];
            std::snprintf(own, sizeof own, "\n[model]\nid = %x\nfile = game:%x\n", unsigned(m.id), unsigned(m.id));
            sections += own;
            continue;
        }
        std::vector<Polygon> polys;
        if (!decodeModel(r, m.proto, polys, l)) {
            err = "A model cannot be read from the prototype's files.";
            return false;
        }
        std::vector<Prim> prims;
        std::map<std::string, size_t> byImage;
        for (const Polygon& p : polys) {
            const uint16_t* h = p.header;
            const bool textured = (h[0] >> 14) & 1;
            const bool own = std::find(m.own.begin(), m.own.end(), h[3] >> 6) != m.own.end();
            // one picture per texture, colour and mode: named by what it is made of
            char name[96];
            if (textured)
                std::snprintf(name, sizeof name, "t%d_%04x_%02x_%04x_%03x%s.png", m.area, unsigned(h[0] & 0x233F), unsigned(h[1] & 255),
                              unsigned(h[2] & 0x17FF), unsigned(h[3] >> 6), own ? "" : "s");
            else
                std::snprintf(name, sizeof name, "u%d_%03x%s.png", m.area, unsigned(h[3] >> 6), own ? "" : "s");
            Picture8 pic = written.count(name) ? Picture8() : picture(r, l, m.area, p, own);
            if (bloodEntry(h[3] >> 6))   // a blood shape: its brightness only, the colour is the player's
                for (size_t i = 0; i + 3 < pic.rgba.size(); i += 4)
                    pic.rgba[i] = pic.rgba[i + 1] = pic.rgba[i + 2] = std::max({pic.rgba[i], pic.rgba[i + 1], pic.rgba[i + 2]});
            if (pic.w) {
                if (!writePngRgba((models / name).string(), pic.w, pic.h, pic.rgba)) {
                    err = "Cannot write a picture of the pack";
                    return false;
                }
                written.insert(name);
            }
            auto [it, fresh] = byImage.try_emplace(name, prims.size());
            if (fresh) prims.push_back({{}, {}, {}, name, textured && ((h[0] >> 13) & 1), bloodEntry(h[3] >> 6)});
            Prim& out = prims[it->second];
            const float w = textured ? float((32 << (h[0] & 7)) << ((h[0] >> 8) & 1)) : 1.0f;
            const float hh = textured ? float((32 << ((h[0] >> 3) & 7)) << ((h[0] >> 9) & 1)) : 1.0f;
            static constexpr int kTris[2][3] = {{0, 1, 2}, {0, 2, 3}};
            for (int t = 0; t < p.corners - 2; ++t)
                for (int i : kTris[t]) {
                    out.pos.insert(out.pos.end(), p.pos[i], p.pos[i] + 3);
                    out.nrm.insert(out.nrm.end(), p.normal, p.normal + 3);
                    out.uv.insert(out.uv.end(), {textured ? p.uv[i][0] / w : 0.5f, textured ? p.uv[i][1] / hh : 0.5f});
                }
        }
        char file[32], section[96];
        std::snprintf(file, sizeof file, "m%04x.glb", unsigned(m.id));
        if (!writeGlb(models / file, prims, err)) return false;
        std::snprintf(section, sizeof section, "\n[model]\nid = %x\nfile = models\\%s\n", unsigned(m.id), file);
        sections += section;
    }
    return true;
}

} // namespace hotd::hotdp
