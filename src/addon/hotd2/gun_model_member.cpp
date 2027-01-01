// HOTD2 add-on: the gun-model-hotd2 member (gun_model_member.h): the gun chunks of James's right hand, turned to lie
// square as HOTD1's gun-only model does (muzzle -y, slide up +z, flat in x: what the weapon icon and the shop turn it
// by), as long as HOTD1's and with its box on HOTD1's. Port of the prototype's buildpack.py build_gun_only /
// square_gun. Our own code.
#include "addon/hotd2/gun_model_member.h"

#include "addon/hotd2/character.h"
#include "addon/hotd2/part_fit.h"
#include "addon/hotd2/part_glb.h"
#include "addon/hotd2/part_tris.h"
#include "util/file64.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace hotd::hotd2 {

namespace {

constexpr uint32_t kGunOnly = 0xF1000719;   // the engine's "ter00a gun only": the gun without the hand
constexpr int kHandNode = 5;                // James's right hand
constexpr int kGunPicture = 12;             // the chunks of the hand drawn with the gun's picture

// the hand model's gun triangles, wound to agree with the normals
bool gunTriangles(const CharacterBuilder& b, std::string& pol, std::shared_ptr<Model>& data, std::vector<PartTri>& out,
                  std::string& err)
{
    const Body* body = b.body("player1");
    std::vector<SkelNode> nodes;
    if (!body || !readSkeleton(b.tables().block(), body->root, nodes, err) || nodes.size() <= size_t(kHandNode)) {
        err = "James's skeleton cannot be read from the cartridge";
        return false;
    }
    const auto at = b.models().find(int(nodes[size_t(kHandNode)].model));
    if (at != b.models().end()) data = loadModel(b, at->second.file, at->second.index);
    if (!data) {
        err = "James's gun hand cannot be read from the cartridge";
        return false;
    }
    pol = at->second.file;
    for (const PartTri& t : partTriangles(*data))
        if (t.chunk->texture == kGunPicture) out.push_back(t);
    if (out.empty()) err = "James's hand has no gun";
    return !out.empty();
}

// the eigenvector of the sum of v v^T whose eigenvalue has place `rank` (0: the smallest)
V3 axisOf(const std::vector<V3>& v, int rank)
{
    M3 a;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            a.m[i][j] = 0;
            for (const V3& p : v) a.m[i][j] += p[size_t(i)] * p[size_t(j)];
        }
    double value[3];
    M3 e;
    symmetricEigen(a, value, e);
    int order[3] = {0, 1, 2};
    std::sort(order, order + 3, [&](int x, int y) { return value[x] < value[y]; });
    const int k = order[rank];
    return {e.m[0][k], e.m[1][k], e.m[2][k]};
}

double sign(double v) { return v > 0 ? 1.0 : v < 0 ? -1.0 : 0.0; }

// (m, t) from the hand's node space (where the gun already points down -y) so that the gun lies square in `dst`'s box
void squareGun(const std::vector<PartTri>& tris, const std::vector<V3>& dst, M3& m, V3& t)
{
    std::vector<V3> edges, all;
    for (const PartTri& tri : tris)
        for (int i = 0; i < 3; ++i) edges.push_back(tri.p[(i + 1) % 3] - tri.p[i]), all.push_back(tri.p[i]);
    double longest = 0;
    for (const V3& e : edges) longest = std::max(longest, length(e));
    std::vector<V3> slide;   // the slide's long edges: the barrel's way
    for (const V3& e : edges)
        if (length(e) > 0.6 * longest) slide.push_back(e);
    V3 d = axisOf(slide, 2);
    d = -sign(d[1]) * d;
    V3 c{0, 0, 0};
    for (const V3& p : all) c = c + p;
    c = (1.0 / double(all.size())) * c;
    std::vector<V3> flat;
    for (const V3& p : all) {
        const V3 q = p - c;
        flat.push_back(q - dot(q, d) * d);
    }
    V3 thin = axisOf(flat, 1);   // (0: the barrel, taken out; 1: the gun's thickness)
    thin = sign(thin[0]) * thin;
    const V3 up = cross(thin, -1.0 * d);
    M3 r{{{thin[0], thin[1], thin[2]}, {-d[0], -d[1], -d[2]}, {up[0], up[1], up[2]}}};   // the gun's own axes -> x, y, z
    if (up[2] < 0) r = M3{{{-1, 0, 0}, {0, 1, 0}, {0, 0, -1}}} * r;
    // the slide's top face level (its long edges taper 3.5 degrees toward the muzzle): the rest of the pitch taken out
    double zlo = 1e300, zhi = -1e300;
    for (const V3& p : all) zlo = std::min(zlo, (r * p)[2]), zhi = std::max(zhi, (r * p)[2]);
    V3 top{0, 0, 0};
    for (const PartTri& tri : tris) {
        const V3 a = r * tri.p[0], b = r * tri.p[1], e = r * tri.p[2];
        V3 n = cross(b - a, e - a);
        if (n[2] < 0) n = -1.0 * n;
        if (n[2] > 0.9 * length(n) && std::min({a[2], b[2], e[2]}) > zhi - 0.3 * (zhi - zlo)) top = top + n;
    }
    const double pitch = std::atan2(top[1], top[2]);
    r = M3{{{1, 0, 0}, {0, std::cos(pitch), -std::sin(pitch)}, {0, std::sin(pitch), std::cos(pitch)}}} * r;
    V3 lo = r * all[0], hi = lo, dlo = dst[0], dhi = dst[0];
    for (const V3& p : all) {
        const V3 q = r * p;
        for (size_t a = 0; a < 3; ++a) lo[a] = std::min(lo[a], q[a]), hi[a] = std::max(hi[a], q[a]);
    }
    for (const V3& p : dst)
        for (size_t a = 0; a < 3; ++a) dlo[a] = std::min(dlo[a], p[a]), dhi[a] = std::max(dhi[a], p[a]);
    const double k = (dhi[1] - dlo[1]) / (hi[1] - lo[1]);   // as long as HOTD1's
    m = M3{{{k, 0, 0}, {0, k, 0}, {0, 0, k}}} * r;
    t = 0.5 * (dlo + dhi) - (0.5 * k) * (lo + hi);
}

} // namespace

BuildResult gunModelMember(const Cart& cart, Hotd1Data& h1, const std::filesystem::path& root, const Progress& progress,
                           std::vector<std::string>& notes, std::string& err)
{
    if (progress && !progress(0, 1, "gun")) return BuildResult::Cancelled;
    std::error_code ec;
    std::filesystem::create_directories(root / "models", ec);
    if (ec) {
        err = "cannot make the member's models folder: " + ec.message();
        return BuildResult::Failed;
    }
    std::vector<V3> dst;
    if (const H1Model* old = h1.model(kGunOnly))
        for (const H1Triangle& t : old->tris)
            for (const auto& p : t.p) dst.push_back({p[0], p[1], p[2]});
    if (dst.empty()) {
        err = "HOTD1's gun cannot be read";
        return BuildResult::Failed;
    }
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    CharacterBuilder builder(cart, files);
    std::string pol;
    std::shared_ptr<Model> data;
    std::vector<PartTri> tris;
    if (!gunTriangles(builder, pol, data, tris, err)) return BuildResult::Failed;
    M3 m;
    V3 t;
    squareGun(tris, dst, m, t);
    const char* file = "player1_gun_only_of1000719.glb";
    if (!writePartGlb(root / "models" / file, files, pol, tris, m, t, "gun_only", err)) return BuildResult::Failed;
    const std::string ini = std::string("; HOTD2's handgun on the Survival / Horde shop and pickups (built from your own HOTD2 copy; never share)\r\n"
                                        "[mod]\r\nname = Gun Model\r\nauthor = ReWrithe\r\nversion = 1\r\ntype = models\r\n"
                                        "models = both\r\nlighting = source\r\n\r\n[model]\r\n"
                                        "; the gun chunks of James's hand on HOTD1's gun without the hand\r\n"
                                        "id = f1000719\r\nfile = models\\") + file + "\r\n";
    const std::u8string u = (root / "mod.ini").u8string();
    std::FILE* f = hotd::fopenLong(std::string(u.begin(), u.end()), "wb");
    const bool ok = f && std::fwrite(ini.data(), 1, ini.size(), f) == ini.size();
    if (!f || std::fclose(f) != 0 || !ok) {
        err = "cannot write the member's mod.ini";
        return BuildResult::Failed;
    }
    notes.clear();
    return BuildResult::Ok;
}

} // namespace hotd::hotd2
