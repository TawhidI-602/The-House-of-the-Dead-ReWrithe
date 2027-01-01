// HOTD2 add-on: blood-pool-hotd2: HOTD2's pool and its bubbles on the HOTD2 Effects pool. common.bin model 749: a flat
// 5 x 5 square with the pool picture (texture 53), written as a blood shape and cut into 12 x 12 (the engine works out a flat
// decal's depth at its corners); models 676..705: the 30-frame loop of bubbles (texture 37, material color 0.89 0.97 1.0,
// never in the blood's color). The prototype's poolpack.py.
#include "addon/hotd2/around.h"
#include "addon/hotd2/blood_geometry.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/small_members.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace hotd::hotd2 {

namespace {

constexpr int kPoolModel = 749, kPoolTex = 53, kFoamFirst = 676, kFoamFrames = 30, kFoamTex = 37, kGrid = 12;
constexpr double kOwnRadius = 8.5;   // the engine draws the pool at its radius; the square's half is 2.5 x 4 = 10

// the square's corners again, kGrid x kGrid pieces: the same place and picture everywhere (both run evenly over it)
bool poolGrid(const Model& m, Surface& out)
{
    Surface q;
    corners(m, 4.0 / kOwnRadius, q);
    const size_t n = q.pos.size() / 3;
    if (!n) return false;
    double ata[3][3] = {}, atb[3][2] = {}, lo[2] = {1e300, 1e300}, hi[2] = {-1e300, -1e300};
    for (size_t i = 0; i < n; ++i) {
        const double r[3] = {q.pos[3 * i], q.pos[3 * i + 2], 1.0};
        for (int a = 0; a < 3; ++a) {
            for (int b = 0; b < 3; ++b) ata[a][b] += r[a] * r[b];
            for (int k = 0; k < 2; ++k) atb[a][k] += r[a] * q.uv[2 * i + size_t(k)];
        }
        for (int a = 0; a < 2; ++a) lo[a] = std::min(lo[a], r[a]), hi[a] = std::max(hi[a], r[a]);
    }
    for (int c = 0; c < 3; ++c) {   // least squares (Gauss-Jordan of the normal equations)
        if (std::fabs(ata[c][c]) < 1e-12) return false;
        for (int r = 0; r < 3; ++r) {
            if (r == c) continue;
            const double f = ata[r][c] / ata[c][c];
            for (int k = 0; k < 3; ++k) ata[r][k] -= f * ata[c][k];
            for (int k = 0; k < 2; ++k) atb[r][k] -= f * atb[c][k];
        }
    }
    double e[2][kGrid + 1];
    for (int a = 0; a < 2; ++a)
        for (int i = 0; i <= kGrid; ++i) e[a][i] = lo[a] + (hi[a] - lo[a]) * i / kGrid;
    for (int i = 0; i < kGrid; ++i)
        for (int k = 0; k < kGrid; ++k) {
            const int at[6][2] = {{i, k}, {i, k + 1}, {i + 1, k + 1}, {i, k}, {i + 1, k + 1}, {i + 1, k}};
            for (const auto& p : at) {
                const double x = e[0][p[0]], z = e[1][p[1]];
                out.pos.insert(out.pos.end(), {float(x), 0.f, float(z)});
                out.nrm.insert(out.nrm.end(), {0.f, 1.f, 0.f});
                for (int u = 0; u < 2; ++u)
                    out.uv.push_back(float(std::clamp((atb[0][u] / ata[0][0]) * x + (atb[1][u] / ata[1][1]) * z + atb[2][u] / ata[2][2], 0.0, 1.0)));
            }
        }
    return true;
}

} // namespace

BuildResult bloodPoolMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress, std::vector<std::string>&,
                            std::string& err)
{
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    const std::optional<Model> square = cartModel(files, "common.bin", kPoolModel);
    std::optional<Image> img = files.texture("common.bin", kPoolTex), foam = files.texture("common.bin", kFoamTex);
    const std::optional<Model> first = cartModel(files, "common.bin", kFoamFirst);
    Surface pool;
    if (!square || !img || !foam || !first || first->chunks.empty() || !poolGrid(*square, pool)) {
        err = "blood pool: HOTD2's pool cannot be read from common.bin";
        return BuildResult::Failed;
    }
    for (size_t i = 0; i < img->rgba.size(); i += 4)
        img->rgba[i] = img->rgba[i + 1] = img->rgba[i + 2] = std::max({img->rgba[i], img->rgba[i + 1], img->rgba[i + 2]});
    pool.material = "hotd2_pool";
    pool.img = std::move(*img);
    pool.extras = "\"blood\":\"shape\"";
    if (!writeSurfaces(root / "models" / "hotd2_pool.glb", pool.material, {pool}, true, err)) return BuildResult::Failed;
    // the material's color baked into the picture: the PC models draw a picture without its material's color
    for (size_t i = 0; i < foam->rgba.size(); i += 4)
        for (size_t c = 0; c < 3; ++c)
            foam->rgba[i + c] = uint8_t(std::clamp(foam->rgba[i + c] * double(first->chunks[0].diffuse[c]) + 0.5, 0.0, 255.0));
    for (int k = 0; k < kFoamFrames; ++k) {
        if (progress && !progress(k, kFoamFrames, "blood pool")) return BuildResult::Cancelled;
        const std::optional<Model> m = cartModel(files, "common.bin", kFoamFirst + k);
        if (!m) {
            err = "blood pool: a bubble frame cannot be read";
            return BuildResult::Failed;
        }
        Surface s;
        s.material = "hotd2_foam";
        corners(*m, 1.0, s);
        s.img = *foam;
        char name[32];
        std::snprintf(name, sizeof name, "hotd2_foam_%02d.glb", k);
        if (!writeSurfaces(root / "models" / name, s.material, {s}, true, err)) return BuildResult::Failed;
    }
    const char* ini = "; HOTD2's blood pool and its bubbles, built from your own copy\n[mod]\nname = Blood Pool\nauthor = ReWrithe\n"
                      "version = 2\ntype = models\nmodels = both\n\n[model]\nid = hotd2-blood-pool\nfile = models\\hotd2_pool.glb\n\n"
                      "; the bubbles: HOTD2's 30-frame loop, white whatever the blood's color\n[model]\nid = hotd2-pool-foam\n"
                      "frames = models\\hotd2_foam_%02d.glb\nframe_count = 30\nlighting = source\nscene_tint = 0\n"
                      "; HOTD2's light on them, measured on its footage\nsource_light = 1,0\n"
                      "; the bubbles burst open: only their outsides, as HOTD2 culls them\nsides = front\n";
    return writeText(root / "mod.ini", ini, err) ? BuildResult::Ok : BuildResult::Failed;
}

} // namespace hotd::hotd2
