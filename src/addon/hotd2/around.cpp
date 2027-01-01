// HOTD2 add-on: model parts and their GLB (around.h).
#include "addon/hotd2/around.h"

#include "addon/hotd2/glb.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/png_pack.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace hotd::hotd2 {

std::optional<Model> cartModel(CartFiles& files, const std::string& file, int index)
{
    const CartFiles::Pol* pol = files.pol(file);
    if (!pol || index < 0 || size_t(index) >= pol->entries.size()) return std::nullopt;
    return parseModel(pol->data, pol->entries[size_t(index)].root, pol->entries[size_t(index)].end);
}

namespace {

// the picture repeated rx x ry times, every odd repeat of a flipped axis mirrored
Image tiles(const Image& img, int rx, int ry, std::array<bool, 2> flip)
{
    Image t{img.w * rx, img.h * ry, {}};
    t.rgba.resize(size_t(t.w) * size_t(t.h) * 4);
    for (int y = 0; y < t.h; ++y)
        for (int x = 0; x < t.w; ++x) {
            int sx = x % img.w, sy = y % img.h;
            if (flip[0] && (x / img.w) % 2) sx = img.w - 1 - sx;
            if (flip[1] && (y / img.h) % 2) sy = img.h - 1 - sy;
            for (int k = 0; k < 4; ++k)
                t.rgba[4 * (size_t(y) * size_t(t.w) + size_t(x)) + size_t(k)] =
                    img.rgba[4 * (size_t(sy) * size_t(img.w) + size_t(sx)) + size_t(k)];
        }
    return t;
}

// moves the UVs to start in [0, ...) by whole repeats (mirrored axis: even), giving the repeats used per axis
bool startRepeats(std::vector<double>& uv, std::array<bool, 2> flip, double eps, int rep[2])
{
    for (int a = 0; a < 2; ++a) {
        double mn = 1e300, mx = -1e300;
        for (size_t i = size_t(a); i < uv.size(); i += 2) mn = std::min(mn, uv[i]);
        const double lo = flip[size_t(a)] ? 2 * std::floor((mn + 1e-6) / 2) : std::floor(mn + 1e-6);
        for (size_t i = size_t(a); i < uv.size(); i += 2) uv[i] -= lo, mx = std::max(mx, uv[i]);
        const double r = std::max(std::ceil(mx - eps), 1.0);
        if (!(r <= 16)) return false;
        rep[a] = int(r);
    }
    return true;
}

} // namespace

bool cartParts(CartFiles& files, const std::string& file, int index, const Xform& xform, std::vector<Part>& out, std::string& err)
{
    const std::optional<Model> m = cartModel(files, file, index);
    const std::string what = file + " model " + std::to_string(index);
    if (!m) {
        err = what + " cannot be read";
        return false;
    }
    const std::array<double, 3> ex = xform({1, 0, 0}, true), ey = xform({0, 1, 0}, true), ez = xform({0, 0, 1}, true);
    const bool swap = ex[0] * (ey[1] * ez[2] - ey[2] * ez[1]) - ex[1] * (ey[0] * ez[2] - ey[2] * ez[0]) +
                          ex[2] * (ey[0] * ez[1] - ey[1] * ez[0]) <
                      0;
    for (const Chunk& c : m->chunks) {
        Part p;
        p.mode = blendMode(c);
        p.tint = {c.diffuse[0], c.diffuse[1], c.diffuse[2]};
        if (c.texture >= 0) {
            p.img = files.texture(file, c.texture < 0x10000 ? int(c.texture) : -1);
            if (!p.img) {
                err = what + ": a picture cannot be read";
                return false;
            }
            applyRenderAlpha(*p.img, p.tint, p.mode);
        }
        for (const Strip& s : c.strips)
            for (const auto& tri : stripTriangles(s))
                for (int k = 0; k < 3; ++k) {
                    const Vertex* v = tri[size_t(swap && k ? 3 - k : k)];
                    const std::array<double, 3> at = xform({v->v[0], v->v[1], v->v[2]}, false), n = xform({v->v[3], v->v[4], v->v[5]}, true);
                    const float nf[3] = {float(n[0]), float(n[1]), float(n[2])};
                    const float len = std::max(std::sqrt(nf[0] * nf[0] + nf[1] * nf[1] + nf[2] * nf[2]), 1e-9f);
                    for (int i = 0; i < 3; ++i) p.pos.push_back(float(at[size_t(i)])), p.nrm.push_back(nf[i] / len);
                    p.uv.push_back(v->v[6]), p.uv.push_back(float(1.0 - v->v[7]));
                }
        const std::array<bool, 2> flip = flipUv(c);
        if (p.img && (flip[0] || flip[1]) && p.corners()) {
            std::vector<double> uv(p.uv.begin(), p.uv.end());
            int rep[2];
            if (!startRepeats(uv, flip, 1e-6, rep)) {
                err = what + ": a picture repeats too often";
                return false;
            }
            p.img = tiles(*p.img, rep[0], rep[1], flip);
            for (size_t i = 0; i < uv.size(); ++i) p.uv[i] = float(uv[i] / rep[i % 2]);
        }
        out.push_back(std::move(p));
    }
    return true;
}

void bounds(const std::vector<Part>& parts, double lo[3], double hi[3])
{
    for (int i = 0; i < 3; ++i) lo[i] = 1e300, hi[i] = -1e300;
    for (const Part& p : parts)
        for (size_t k = 0; k < p.pos.size(); ++k)
            lo[k % 3] = std::min(lo[k % 3], double(p.pos[k])), hi[k % 3] = std::max(hi[k % 3], double(p.pos[k]));
}

namespace {

bool atlas(std::vector<Part>& parts, bool blend, std::string& err)
{
    std::vector<Image> cells;
    std::vector<size_t> cellOf;
    std::vector<std::vector<double>> uvs;
    for (const Part& p : parts) {
        Image img;
        if (p.img)
            img = *p.img;
        else {
            img = Image{4, 4, std::vector<uint8_t>(64, 255)};
            for (size_t i = 0; i < 16; ++i)
                for (size_t c = 0; c < 3; ++c) img.rgba[4 * i + c] = uint8_t(std::nearbyint(p.tint[c] * 255));
        }
        std::vector<double> uv(p.uv.begin(), p.uv.end());
        int rep[2];
        {
            for (int a = 0; a < 2; ++a) {
                double mn = 1e300, mx = -1e300;
                for (size_t i = size_t(a); i < uv.size(); i += 2) mn = std::min(mn, uv[i]);
                const double lo = std::floor(mn + 1e-6);
                for (size_t i = size_t(a); i < uv.size(); i += 2) uv[i] -= lo, mx = std::max(mx, uv[i]);
                const double r = std::max(std::ceil(mx - 1e-5), 1.0);
                if (!(r <= 16)) {
                    err = "a picture repeats too often";
                    return false;
                }
                rep[a] = int(r);
            }
        }
        img = tiles(img, rep[0], rep[1], {false, false});
        for (size_t i = 0; i < uv.size(); ++i) uv[i] /= rep[i % 2];
        if (blend && p.mode.alpha < 1)
            for (size_t i = 3; i < img.rgba.size(); i += 4) img.rgba[i] = uint8_t(std::nearbyint(img.rgba[i] * p.mode.alpha));
        size_t k = 0;
        while (k < cells.size() && !(cells[k].w == img.w && cells[k].h == img.h && cells[k].rgba == img.rgba)) ++k;
        if (k == cells.size()) cells.push_back(std::move(img));
        cellOf.push_back(k);
        uvs.push_back(std::move(uv));
    }
    int widest = 0, sum = 0;
    for (const Image& c : cells) widest = std::max(widest, c.w), sum += c.w + 4;
    const int width = std::max(widest + 4, std::min(1024, sum));
    std::vector<size_t> order(cells.size());
    std::iota(order.begin(), order.end(), size_t(0));
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return cells[a].h > cells[b].h; });
    std::vector<std::array<int, 2>> at(cells.size());
    int x = 0, y = 0, row = 0;
    for (size_t k : order) {
        const int h = cells[k].h + 4, w = cells[k].w + 4;
        if (x + w > width) x = 0, y += row, row = 0;
        at[k] = {x + 2, y + 2};
        x += w, row = std::max(row, h);
    }
    const int height = y + row;
    if (width > 2048 || height > 2048) {
        err = "a model's pictures do not fit one sheet";
        return false;
    }
    Image sheet{width, height, std::vector<uint8_t>(size_t(width) * size_t(height) * 4, 0)};
    for (size_t k = 0; k < cells.size(); ++k) {
        const Image& c = cells[k];
        for (int j = -2; j < c.h + 2; ++j)   // (a 2 pixel border of its own edge)
            for (int i = -2; i < c.w + 2; ++i) {
                const int sx = std::clamp(i, 0, c.w - 1), sy = std::clamp(j, 0, c.h - 1);
                std::copy_n(&c.rgba[4 * (size_t(sy) * size_t(c.w) + size_t(sx))], 4,
                            &sheet.rgba[4 * (size_t(at[k][1] + j) * size_t(width) + size_t(at[k][0] + i))]);
            }
    }
    Part all;
    all.mode.kind = parts[0].mode.kind;
    for (size_t n = 0; n < parts.size(); ++n) {
        const size_t k = cellOf[n];
        all.pos.insert(all.pos.end(), parts[n].pos.begin(), parts[n].pos.end());
        all.nrm.insert(all.nrm.end(), parts[n].nrm.begin(), parts[n].nrm.end());
        for (size_t i = 0; i < uvs[n].size(); ++i)
            all.uv.push_back(float((at[k][i % 2] + uvs[n][i] * (i % 2 ? cells[k].h : cells[k].w)) / (i % 2 ? height : width)));
    }
    all.img = std::move(sheet);
    parts = {std::move(all)};
    return true;
}

} // namespace

bool writeParts(const std::filesystem::path& path, const std::vector<Part>& in, bool blend, std::string& err)
{
    std::vector<Part> parts = in;
    int wrap = 10497;
    if (parts.size() > 1) {
        if (blend)
            for (const Part& p : parts)
                if (p.mode.kind != parts[0].mode.kind) {
                    err = utf8Path(path) + ": mixed blend modes";
                    return false;
                }
        if (!atlas(parts, blend, err)) return false;
        wrap = 33071;
    }
    const std::string stem = utf8Path(path.stem());
    Glb g;
    std::string prims;
    bool sampler = false;
    for (size_t k = 0; k < parts.size(); ++k) {
        const Part& p = parts[k];
        std::string pbr = "\"metallicFactor\":0", mat = "\"name\":\"m" + std::to_string(k) + "\",\"doubleSided\":true";
        double factor[4] = {1, 1, 1, 1};
        if (p.img) {
            if (!sampler)
                g.add("samplers", "\"magFilter\":9729,\"minFilter\":9729,\"wrapS\":" + std::to_string(wrap) + ",\"wrapT\":" + std::to_string(wrap));
            sampler = true;
            const int im = g.image(encodePng(p.img->w, p.img->h, p.img->rgba), stem + "_" + std::to_string(k));
            pbr += ",\"baseColorTexture\":{\"index\":" + std::to_string(g.add("textures", "\"sampler\":0,\"source\":" + std::to_string(im))) + "}";
        } else {
            for (int i = 0; i < 3; ++i) factor[i] = p.tint[size_t(i)];
        }
        if (blend) {
            mat += ",\"alphaMode\":\"BLEND\"";
            factor[3] = p.mode.alpha;
            if (p.mode.kind == BlendMode::Add) mat += ",\"extras\":{\"hotd2_blend\":\"add\"}";
        } else if (p.img) {
            for (size_t i = 3; i < p.img->rgba.size(); i += 4)
                if (p.img->rgba[i] < 255) {
                    mat += ",\"alphaMode\":\"MASK\"";
                    break;
                }
        }
        pbr += ",\"baseColorFactor\":" + Glb::nums(factor, 4);
        const size_t n = p.corners();
        const int a = g.floats(p.pos.data(), n, 3, Glb::kArrayBuffer, true), b = g.floats(p.nrm.data(), n, 3, Glb::kArrayBuffer),
                  c = g.floats(p.uv.data(), n, 2, Glb::kArrayBuffer);
        const int m = g.add("materials", mat + ",\"pbrMetallicRoughness\":{" + pbr + "}");
        prims += std::string(k ? "," : "") + "{\"attributes\":{\"POSITION\":" + std::to_string(a) + ",\"NORMAL\":" + std::to_string(b) +
                 ",\"TEXCOORD_0\":" + std::to_string(c) + "},\"material\":" + std::to_string(m) + "}";
    }
    const int mesh = g.add("meshes", "\"primitives\":[" + prims + "]");
    g.scene = {g.add("nodes", "\"name\":\"around\",\"mesh\":" + std::to_string(mesh))};
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    return g.write(utf8Path(path), err);
}

} // namespace hotd::hotd2
