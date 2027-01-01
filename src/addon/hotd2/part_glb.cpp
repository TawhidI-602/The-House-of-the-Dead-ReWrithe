// HOTD2 add-on: part GLBs (part_glb.h). Our own code.
#include "addon/hotd2/part_glb.h"

#include "addon/hotd2/glb.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/png_pack.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <optional>

namespace hotd::hotd2 {

namespace {

constexpr int kMaxTiles = 4;   // a picture repeated more often than this keeps its own material
constexpr int kPad = 2;

struct Group {
    int texture = -1;
    std::array<double, 3> tint{};
    BlendMode mode;
    std::array<bool, 2> flip{};
    std::vector<V3> p, n;
    std::vector<float> uv;   // 6 per triangle
    int tu = 1, tv = 1;
    bool tiled = false;
    Image cell;              // the atlas cell (tiles or a swatch); empty: a material of its own
    Image alone;
    bool blood = false;      // drawn as a blood shape (PartExtra::bloodTextures)
};

// HOTD2's wounds are green blood; HOTD1's is red
void greenBloodToRed(Image& img)
{
    for (size_t i = 0; i + 3 < img.rgba.size(); i += 4) {
        const int r = img.rgba[i], g = img.rgba[i + 1], b = img.rgba[i + 2];
        if (g <= r + 40 || g <= b + 40) continue;
        img.rgba[i] = uint8_t(g);
        img.rgba[i + 1] = uint8_t(int(r * 0.4));
        img.rgba[i + 2] = uint8_t(int(b * 0.4));
    }
}

void copyPixel(const Image& from, int fx, int fy, Image& to, int tx, int ty)
{
    std::memcpy(&to.rgba[4 * size_t(ty * to.w + tx)], &from.rgba[4 * size_t(fy * from.w + fx)], 4);
}

Image blank(int w, int h)
{
    Image i;
    i.w = w, i.h = h;
    i.rgba.assign(size_t(w) * size_t(h) * 4, 0);
    return i;
}

// the picture tu x tv times; along a mirrored axis every odd repeat turned over
Image tiles(const Image& img, int tu, int tv, std::array<bool, 2> flip)
{
    Image out = blank(img.w * tu, img.h * tv);
    for (int y = 0; y < out.h; ++y)
        for (int x = 0; x < out.w; ++x) {
            int sx = x % img.w, sy = y % img.h;
            if (flip[0] && (x / img.w) % 2) sx = img.w - 1 - sx;
            if (flip[1] && (y / img.h) % 2) sy = img.h - 1 - sy;
            copyPixel(img, sx, sy, out, x, y);
        }
    return out;
}

// "": all solid. BLEND: at least 1 % of the texels are partly see-through (only HOTD2's blended layers keep such alpha;
// cut out they drew solid). Else MASK: cut out at half.
const char* alphaMode(const Image& img)
{
    size_t holes = 0, partial = 0;
    for (size_t i = 3; i < img.rgba.size(); i += 4) {
        holes += img.rgba[i] < 255;
        partial += img.rgba[i] > 0 && img.rgba[i] < 255;
    }
    if (!holes) return "";
    if (double(partial) >= 0.01 * double(img.rgba.size() / 4)) return ",\"alphaMode\":\"BLEND\"";
    return ",\"alphaMode\":\"MASK\",\"alphaCutoff\":0.5";
}

struct Prims {
    Glb g;
    std::vector<std::string> list;
    int samplers = 0;
    std::string extras;   // of the next materials
    bool cutOut = false;

    void add(const std::string& name, const Image& img, int sampler, const std::vector<float>& pos,
             const std::vector<float>& nrm, const std::vector<float>& uv)
    {
        const int im = g.image(encodePng(img.w, img.h, img.rgba), name);
        const int tex = g.add("textures", "\"sampler\":" + std::to_string(sampler) + ",\"source\":" + std::to_string(im));
        std::string mat = "\"name\":" + Glb::str(name) +
                          ",\"doubleSided\":true,\"pbrMetallicRoughness\":{\"metallicFactor\":0.0,\"roughnessFactor\":1.0,"
                          "\"baseColorTexture\":{\"index\":" + std::to_string(tex) + "}}";
        const char* alpha = alphaMode(img);
        mat += cutOut && *alpha ? ",\"alphaMode\":\"MASK\",\"alphaCutoff\":0.5" : alpha;
        if (!extras.empty()) mat += ",\"extras\":" + extras;
        const int mi = g.add("materials", mat);
        const int p = g.floats(pos.data(), pos.size() / 3, 3, Glb::kArrayBuffer, true);
        const int n = g.floats(nrm.data(), nrm.size() / 3, 3, Glb::kArrayBuffer);
        const int t = g.floats(uv.data(), uv.size() / 2, 2, Glb::kArrayBuffer);
        list.push_back("{\"attributes\":{\"POSITION\":" + std::to_string(p) + ",\"NORMAL\":" + std::to_string(n) +
                       ",\"TEXCOORD_0\":" + std::to_string(t) + "},\"material\":" + std::to_string(mi) + "}");
    }
};

void push3(std::vector<float>& out, const V3& v)
{
    for (const double c : v) out.push_back(float(c));
}

} // namespace

bool writePartGlb(const std::filesystem::path& path, CartFiles& files, const std::string& pol,
                  const std::vector<PartTri>& tris, const M3& m, const V3& t, const std::string& name, std::string& err,
                  const PartExtra* extra)
{
    return writePartGlb(path, [&](const std::string& p, int i) { return files.texture(p, i); }, pol, tris, m, t, name, err, extra);
}

bool writePartGlb(const std::filesystem::path& path, const std::function<std::optional<Image>(const std::string& pol, int)>& texture,
                  const std::string& pol, const std::vector<PartTri>& tris, const M3& m, const V3& t, const std::string& name,
                  std::string& err, const PartExtra* extra)
{
    const std::string stem = pol.size() > 4 ? pol.substr(0, pol.size() - 4) : pol;
    const M3 normals = transpose(inverse(m));
    std::vector<Group> groups;
    for (const PartTri& tri : tris) {
        const Chunk& c = *tri.chunk;
        std::array<double, 3> tint;
        for (int i = 0; i < 3; ++i)   // (rounded to 3 places)
            tint[size_t(i)] = std::nearbyint(std::min(std::max(double(c.diffuse[size_t(i)]), 0.0), 1.0) * 1000.0) / 1000.0;
        const int texture = int(c.texture);
        const BlendMode mode = blendMode(c);
        const std::array<bool, 2> flip = texture >= 0 ? flipUv(c) : std::array<bool, 2>{false, false};
        auto g = std::find_if(groups.begin(), groups.end(), [&](const Group& x) {
            return x.texture == texture && x.tint == tint && x.mode == mode && x.flip == flip;
        });
        if (g == groups.end()) {
            groups.push_back({});
            g = groups.end() - 1;
            g->texture = texture, g->tint = tint, g->mode = mode, g->flip = flip;
        }
        V3 q[3];
        for (int k = 0; k < 3; ++k) q[k] = m * tri.p[k] + t;
        V3 flat = cross(q[1] - q[0], q[2] - q[0]);
        flat = (1.0 / std::max(length(flat), 1e-12)) * flat;
        double in[6];
        for (int k = 0; k < 3; ++k) {
            const V3 n = normals * tri.n[k];
            const double ln = length(n);
            g->p.push_back(q[k]);
            g->n.push_back(ln > 1e-9 ? (1.0 / std::max(ln, 1e-12)) * n : flat);
            in[2 * k] = tri.t[k][0], in[2 * k + 1] = tri.t[k][1];
        }
        float uv[6];
        cellUv(in, flip, uv);
        g->uv.insert(g->uv.end(), uv, uv + 6);
    }

    std::vector<Group*> cells, alone;
    for (Group& g : groups) {
        std::optional<Image> img;
        if (g.texture >= 0) img = texture(pol, g.texture);
        if (!img) {   // a flat color: a small swatch
            g.cell = blank(4, 4);
            for (int i = 0; i < 16; ++i) {
                for (int c = 0; c < 3; ++c) g.cell.rgba[size_t(4 * i + c)] = uint8_t(g.tint[size_t(c)] * 255 + 0.5);
                g.cell.rgba[size_t(4 * i + 3)] = 255;
            }
            std::fill(g.uv.begin(), g.uv.end(), 0.5f);
            cells.push_back(&g);
            continue;
        }
        BlendMode mode = g.mode;
        if (extra && extra->bakeAlpha && mode.kind == BlendMode::Blend && mode.ignoreTexAlpha && mode.alpha < 1) {
            for (size_t i = 3; i < img->rgba.size(); i += 4) img->rgba[i] = uint8_t(std::nearbyint(mode.alpha * 255));
            mode.ignoreTexAlpha = false;
        }
        applyRenderAlpha(*img, g.tint, mode);
        if (extra && std::find(extra->bloodTextures.begin(), extra->bloodTextures.end(), g.texture) != extra->bloodTextures.end()) {
            for (size_t i = 0; i + 3 < img->rgba.size(); i += 4)   // (its shading kept: the brightest channel)
                img->rgba[i] = img->rgba[i + 1] = img->rgba[i + 2] = std::max({img->rgba[i], img->rgba[i + 1], img->rgba[i + 2]});
            g.alone = std::move(*img);
            g.blood = true;
            alone.push_back(&g);
            continue;
        }
        float mu = -1e30f, mv = -1e30f;
        for (size_t i = 0; i + 1 < g.uv.size(); i += 2) mu = std::max(mu, g.uv[i]), mv = std::max(mv, g.uv[i + 1]);
        const int tu = std::max(int(std::ceil(mu - 1e-6f)), 1), tv = std::max(int(std::ceil(mv - 1e-6f)), 1);
        if (tu > kMaxTiles || tv > kMaxTiles) {
            g.alone = std::move(*img);
            alone.push_back(&g);
            continue;
        }
        g.cell = tiles(*img, tu, tv, g.flip);
        g.tu = tu, g.tv = tv, g.tiled = true;
        cells.push_back(&g);
    }

    Prims out;
    const std::string additive = extra && extra->additive ? "{\"hotd2_blend\":\"add\",\"hotd2_alpha\":1.0}" : "";
    out.extras = additive;
    out.cutOut = extra && extra->cutOut;
    if (!cells.empty()) {
        // shelf packing, tallest first
        std::vector<size_t> order(cells.size());
        for (size_t i = 0; i < order.size(); ++i) order[i] = i;
        std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return cells[a]->cell.h > cells[b]->cell.h; });
        int widest = 0;
        double area = 0;
        for (const Group* g : cells) {
            widest = std::max(widest, g->cell.w + 2 * kPad);
            area += double(g->cell.h + 2 * kPad) * double(g->cell.w + 2 * kPad);
        }
        int width = 64;
        while (width < std::min(2048, std::max(widest, int(std::sqrt(area) * 1.2)))) width *= 2;
        width = std::max(width, widest);
        std::vector<std::array<int, 2>> at(cells.size());
        int x = 0, y = 0, row = 0;
        for (const size_t i : order) {
            const int h = cells[i]->cell.h + 2 * kPad, w = cells[i]->cell.w + 2 * kPad;
            if (x + w > width) x = 0, y += row, row = 0;
            at[i] = {x + kPad, y + kPad};
            x += w;
            row = std::max(row, h);
        }
        Image atlas = blank(width, y + row);
        for (size_t i = 0; i < cells.size(); ++i) {   // (wrap padding: repeats stay seamless under filtering)
            const Image& c = cells[i]->cell;
            for (int dy = -kPad; dy < c.h + kPad; ++dy)
                for (int dx = -kPad; dx < c.w + kPad; ++dx)
                    copyPixel(c, ((dx % c.w) + c.w) % c.w, ((dy % c.h) + c.h) % c.h, atlas, at[i][0] + dx, at[i][1] + dy);
        }
        if (stem.rfind("frog", 0) != 0) greenBloodToRed(atlas);
        std::vector<float> pos, nrm, uv;
        const int order3[2][3] = {{0, 1, 2}, {0, 2, 1}};
        const int* o = order3[det(m) < 0 ? 1 : 0];   // a mirroring turns the winding over
        for (size_t i = 0; i < cells.size(); ++i) {
            const Group& g = *cells[i];
            const double cw = double(g.cell.w) / g.tu, ch = double(g.cell.h) / g.tv;
            for (size_t tri = 0; tri * 3 < g.p.size(); ++tri) {
                for (int k = 0; k < 3; ++k) {
                    const size_t v = tri * 3 + size_t(o[k]);
                    push3(pos, g.p[v]);
                    push3(nrm, g.n[v]);
                    if (g.texture < 0 || !g.tiled) {
                        uv.push_back(float((at[i][0] + g.cell.w / 2.0) / atlas.w));
                        uv.push_back(float((at[i][1] + g.cell.h / 2.0) / atlas.h));
                    } else {   // (numpy: float32 uv times the cell's size in double)
                        uv.push_back(float((at[i][0] + double(g.uv[2 * v]) * cw) / atlas.w));
                        uv.push_back(float((at[i][1] + double(g.uv[2 * v + 1]) * ch) / atlas.h));
                    }
                }
            }
        }
        out.g.add("samplers", "\"magFilter\":9728,\"minFilter\":9728,\"wrapS\":33071,\"wrapT\":33071");
        out.samplers = 1;
        if (extra && extra->markBlood) out.extras = "{\"blood\":\"mark\"}";
        out.add("hotd2_" + stem + "_atlas", atlas, 0, pos, nrm, uv);
        out.extras = additive;
        PartOverlay over;
        if (extra && extra->overlay && extra->overlay(atlas, pos, nrm, uv, over)) {
            out.extras = over.extras;
            out.add(over.name, over.picture, 0, over.pos, over.nrm, over.uv);
            out.extras = additive;
        }
    }
    for (Group* g : alone) {
        Image img = std::move(g->alone);
        if (!g->blood && stem.rfind("frog", 0) != 0) greenBloodToRed(img);
        if (g->flip[0] || g->flip[1]) {   // the picture and its mirror side by side, the UVs halved along that axis
            img = tiles(img, g->flip[0] ? 2 : 1, g->flip[1] ? 2 : 1, g->flip);
            for (size_t i = 0; i + 1 < g->uv.size(); i += 2) {
                if (g->flip[0]) g->uv[i] /= 2;
                if (g->flip[1]) g->uv[i + 1] /= 2;
            }
        }
        if (out.samplers < 2) out.g.add("samplers", "\"magFilter\":9728,\"minFilter\":9728"), ++out.samplers;
        std::vector<float> pos, nrm;
        for (const V3& v : g->p) push3(pos, v);
        for (const V3& v : g->n) push3(nrm, v);
        out.extras = g->blood ? "{\"blood\":\"shape\"}" : additive;
        out.add("hotd2_" + stem + "_t" + std::to_string(g->texture), img, out.samplers - 1, pos, nrm, g->uv);
        out.extras = additive;
    }
    std::string prims;
    for (const std::string& s : out.list) prims += (prims.empty() ? "" : ",") + s;
    const int mesh = out.g.add("meshes", "\"name\":" + Glb::str(name) + ",\"primitives\":[" + prims + "]");
    out.g.scene.push_back(out.g.add("nodes", "\"name\":" + Glb::str(name) + ",\"mesh\":" + std::to_string(mesh)));
    return out.g.write(utf8Path(path), err);
}

bool writeEmptyGlb(const std::filesystem::path& path, std::string& err)
{
    Glb g;
    const float p[9] = {0, 0, 0, 1e-4f, 0, 0, 0, 0, 0};
    const int a = g.floats(p, 3, 3, Glb::kArrayBuffer, true);
    const int mesh = g.add("meshes", "\"name\":\"empty\",\"primitives\":[{\"attributes\":{\"POSITION\":" + std::to_string(a) + "}}]");
    g.scene.push_back(g.add("nodes", "\"name\":\"empty\",\"mesh\":" + std::to_string(mesh)));
    return g.write(utf8Path(path), err);
}

} // namespace hotd::hotd2
