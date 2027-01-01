// HOTD2 add-on: model triangles and the cartridge's files (mesh.h).
#include "addon/hotd2/mesh.h"
#include "addon/hotd2/cancel.h"

#include "addon/hotd2/prs.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace hotd::hotd2 {

namespace {
double round3(double x)
{
    char b[64];
    std::snprintf(b, sizeof b, "%.3f", x);
    return std::strtod(b, nullptr);
}
void cross(const double* a, const double* b, const double* c, double out[3])
{
    const double u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, v[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    out[0] = u[1] * v[2] - u[2] * v[1];
    out[1] = u[2] * v[0] - u[0] * v[2];
    out[2] = u[0] * v[1] - u[1] * v[0];
}
double length(const double v[3]) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
} // namespace

std::array<bool, 2> flipUv(const Chunk& c)
{
    const uint32_t t = c.hasWords ? c.words[2] : 0;
    return {((t >> 18) & 1) != 0, ((t >> 17) & 1) != 0};
}

void cellUv(const double in[6], std::array<bool, 2> flip, float out[6])
{
    double uv[6], lo[2];
    for (int i = 0; i < 3; ++i) uv[2 * i] = in[2 * i], uv[2 * i + 1] = 1.0 - in[2 * i + 1];
    for (int a = 0; a < 2; ++a) {
        lo[a] = std::floor(std::min(std::min(uv[a], uv[2 + a]), uv[4 + a]) + 1e-6);
        if (flip[size_t(a)]) lo[a] = 2 * std::floor(lo[a] / 2);
    }
    for (int i = 0; i < 6; ++i) out[i] = float(uv[i] - lo[i % 2]);
}

std::vector<Primitive> modelMesh(const Model& m)
{
    std::vector<Primitive> out;
    for (const Chunk& c : m.chunks) {
        Primitive key;
        key.texture = c.texture >= 0 && c.texture < 0x10000 ? int(c.texture) : -1;
        for (int i = 0; i < 3; ++i) key.tint[size_t(i)] = round3(std::min(std::max(double(c.diffuse[size_t(i)]), 0.0), 1.0));
        key.doubleSided = std::none_of(c.strips.begin(), c.strips.end(), [](const Strip& s) { return (s.ctrl & 3) >= 2; });
        key.mode = blendMode(c);
        key.diffuseAlpha = std::min(std::max(double(c.diffuse[3]), 0.0), 1.0);
        auto g = std::find_if(out.begin(), out.end(), [&](const Primitive& p) {
            return p.texture == key.texture && p.tint == key.tint && p.doubleSided == key.doubleSided && p.mode == key.mode;
        });
        if (g == out.end()) g = out.insert(out.end(), std::move(key));
        const std::array<bool, 2> flip = c.texture >= 0 ? flipUv(c) : std::array<bool, 2>{false, false};
        for (const Strip& s : c.strips)
            for (const auto& tri : stripTriangles(s)) {
                double P[3][3], N[3][3], T[6];
                for (int k = 0; k < 3; ++k) {
                    for (int i = 0; i < 3; ++i) P[k][i] = tri[size_t(k)]->v[i], N[k][i] = tri[size_t(k)]->v[3 + i];
                    T[2 * k] = tri[size_t(k)]->v[6], T[2 * k + 1] = tri[size_t(k)]->v[7];
                }
                double gn[3];
                cross(P[0], P[1], P[2], gn);
                if (length(gn) < 1e-12) continue;
                int order[3] = {0, 1, 2};
                double sum = 0;
                for (int i = 0; i < 3; ++i) sum += gn[i] * (N[0][i] + N[1][i] + N[2][i]);
                if (sum < 0) {   // wind so the face's front agrees with its normals
                    order[1] = 2, order[2] = 1;
                    for (double& x : gn) x = -x;
                }
                double t[6];
                float uv[6];
                for (int k = 0; k < 3; ++k) t[2 * k] = T[2 * order[k]], t[2 * k + 1] = T[2 * order[k] + 1];
                cellUv(t, flip, uv);
                const double gl = length(gn);
                for (int k = 0; k < 3; ++k) {
                    const double* p = P[order[k]];
                    const double* n = N[order[k]];
                    const double ln = length(n);
                    for (int i = 0; i < 3; ++i) {
                        g->pos.push_back(p[i]);
                        g->nrm.push_back(float(ln > 1e-6 ? n[i] / ln : gn[i] / gl));
                    }
                }
                g->uv.insert(g->uv.end(), uv, uv + 6);
            }
    }
    return out;
}

bool CartFiles::open(const Cart& cart, std::string& err)
{
    cart_ = &cart;
    dropCache();
    if (!cart.ready()) {
        err = "the cartridge is not complete";
        return false;
    }
    if (!cart.volume(Cart::kTexVolume, tex_, err) || !cart.volume(Cart::kPolVolume, pol_, err) ||
        !cart.volume(Cart::kMotVolume, mot_, err))
        return false;
    descs_ = cart.textureDescriptors();
    palettes_ = cart.palettes();
    return true;
}

const CartFiles::Pol* CartFiles::pol(const std::string& file)
{
    checkCancel();
    auto have = pols_.find(file);
    if (have != pols_.end()) return have->second.get();
    auto at = pol_.find(file);
    std::unique_ptr<Pol> p;
    if (at != pol_.end()) {
        p = std::make_unique<Pol>();
        p->data = prsLoad(cart_->bytes(at->second), at->second.size);
        p->entries = polEntries(p->data);
    }
    return (pols_[file] = std::move(p)).get();
}

std::optional<Image> CartFiles::texture(const std::string& file, int index)
{
    checkCancel();
    const auto d = descs_.find(file);
    if (d == descs_.end() || index < 0 || size_t(index) >= d->second.size()) return std::nullopt;
    auto t = texs_.find(file);
    if (t == texs_.end()) {
        const auto at = tex_.find(file);
        if (at == tex_.end()) return std::nullopt;
        t = texs_.emplace(file, prsLoad(cart_->bytes(at->second), at->second.size)).first;
    }
    const uint32_t lay = (d->second[size_t(index)].fmt >> 8) & 0xFF;
    const std::vector<uint16_t>* pal =
        (lay == 0x05 || lay == 0x07) && palettes_.size() == 2 ? &palettes_[lay == 0x05 ? 1 : 0] : nullptr;
    return decodeTexture(t->second.data(), t->second.size(), d->second[size_t(index)], pal);
}

std::optional<std::vector<uint8_t>> CartFiles::motFile(const std::string& file) const
{
    const auto at = mot_.find(file);
    if (at == mot_.end()) return std::nullopt;
    return std::vector<uint8_t>(cart_->bytes(at->second), cart_->bytes(at->second) + at->second.size);
}

} // namespace hotd::hotd2
