// HOTD2 importer test tool (never shipped; needs the developer's own cartridge dump):
//   hotd2_check check <zip|folder|file>...      what the verification says
//   hotd2_check dump <zip> <out>                every model, skeleton and motion as GLB, the tables as text
//   hotd2_check member <zip> <member> <out> [<HOTD1 zip> <regions dir>]     one pack member
//   hotd2_check pack <zip> <packs dir> [<HOTD1 zip> <regions dir>] [--cancel-at <step>] [--free <MB>]  the whole pack
//   (pack and member also take --pc <HOTD2 PC folder|zip>, after the other arguments)
//   hotd2_check character <zip> <out> [body...]  rigged character GLBs (no body: the list)
//   hotd2_check music <zip> <out> [bank]               every song (20 s or longer) as <bank>_<request>_<index>.wav and .txt
//   hotd2_check hotd1 <HOTD1 arcade zip> <regions dir> <out file>   what the importer reads of HOTD1, for the checker
//   hotd2_check fuzz <zip> <n> <tmp folder>     n mutations of the cartridge's tables and files, then cut / damaged zips
// Every command ends with its time and peak memory.
#include "addon/hotd2/body_data.h"
#include "addon/hotd2/character.h"
#include "addon/hotd2/glb.h"
#include "addon/hotd2/hotd1_engine.h"
#include "addon/hotd2/import.h"
#include "addon/hotd2/mesh.h"
#include "addon/hotd2/music.h"
#include "addon/hotd2/pack_build.h"
#include "addon/hotd2/pc_crosshairs.h"
#include "addon/hotd2/pc_game.h"
#include "addon/hotd2/rebind.h"
#include "addon/hotd2/recap_looks_member.h"
#include "addon/hotd2/recap_rigs_member.h"
#include "addon/hotd2/recap_scene_member.h"
#include "addon/hotd2/pc_source.h"
#include "addon/hotd2/png_pack.h"
#include "addon/hotd2/prs.h"
#include "addon/hotd2/tables.h"
#include "game/files_check.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <set>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#endif

using namespace hotd::hotd2;
namespace fs = std::filesystem;

namespace {

bool load(Cart& cart, const std::vector<std::string>& paths)
{
    std::vector<std::string> log;
    for (const std::string& p : paths) cart.offerPath(p, log);
    std::string err;
    const bool ok = cart.finish(err);
    std::printf("%s\n", ok ? (std::string("verified: ") + setName(cart.set())).c_str() : err.c_str());
    return ok;
}

// ---------------------------------------------------------------- GLB export (the check's form of the models)
struct Writer {
    Glb g;
    std::map<std::string, int> images, materials;
    CartFiles& files;
    explicit Writer(CartFiles& f) : files(f) {}

    int material(const std::string& pol, const Primitive& p)
    {
        const std::array<double, 3> tint = p.tint;
        std::string info = "\"tex\":" + std::to_string(p.texture) + ",\"file\":" + Glb::str(pol) + ",\"tint\":" +
                           Glb::nums(tint.data(), 3) + ",\"double\":" + (p.doubleSided ? "true" : "false") + ",\"blend\":" +
                           Glb::str(blendName(p.mode.kind)) + ",\"alpha\":" + Glb::num(p.mode.alpha) + ",\"ignore\":" +
                           (p.mode.ignoreTexAlpha ? "true" : "false") + ",\"a\":" + Glb::num(p.diffuseAlpha);
        auto have = materials.find(info);
        if (have != materials.end()) return have->second;
        std::string pbr = "\"metallicFactor\":0,\"roughnessFactor\":1";
        const std::string key = pol + "|" + std::to_string(p.texture) + "|" + Glb::nums(tint.data(), 3) + "|" +
                                blendName(p.mode.kind) + (p.mode.ignoreTexAlpha ? "i" : "") + Glb::num(p.mode.alpha);
        auto im = images.find(key);
        if (im == images.end() && p.texture >= 0) {
            if (std::optional<Image> img = files.texture(pol, p.texture)) {
                applyRenderAlpha(*img, tint, p.mode);
                const int i = g.image(encodePng(img->w, img->h, img->rgba), pol + "_" + std::to_string(p.texture));
                im = images.emplace(key, g.add("textures", "\"source\":" + std::to_string(i))).first;
            }
        }
        if (im != images.end()) pbr += ",\"baseColorTexture\":{\"index\":" + std::to_string(im->second) + "}";
        std::string body = "\"pbrMetallicRoughness\":{" + pbr + "},\"extras\":{" + info + "}";
        if (p.doubleSided) body += ",\"doubleSided\":true";
        if (p.mode.kind != BlendMode::Opaque) body += ",\"alphaMode\":\"BLEND\"";
        const int m = g.add("materials", body);
        materials[info] = m;
        return m;
    }

    std::string primitive(const std::string& pol, const Primitive& p, const double off[3], int joint)
    {
        std::vector<float> pos(p.pos.size());
        for (size_t i = 0; i < p.pos.size(); ++i) pos[i] = float(p.pos[i] + off[i % 3]);
        const size_t n = p.corners();
        std::string a = "\"POSITION\":" + std::to_string(g.floats(pos.data(), n, 3, Glb::kArrayBuffer, true)) +
                        ",\"NORMAL\":" + std::to_string(g.floats(p.nrm.data(), n, 3, Glb::kArrayBuffer)) +
                        ",\"TEXCOORD_0\":" + std::to_string(g.floats(p.uv.data(), n, 2, Glb::kArrayBuffer));
        if (joint >= 0) {
            std::vector<uint16_t> j(4 * n);
            std::vector<float> w(4 * n);
            for (size_t i = 0; i < n; ++i) j[4 * i] = uint16_t(joint), w[4 * i] = 1;
            a += ",\"JOINTS_0\":" + std::to_string(g.shorts(j.data(), n, 4, Glb::kArrayBuffer)) +
                 ",\"WEIGHTS_0\":" + std::to_string(g.floats(w.data(), n, 4, Glb::kArrayBuffer));
        }
        return "{\"attributes\":{" + a + "},\"material\":" + std::to_string(material(pol, p)) + "}";
    }
};

std::string join(const std::vector<std::string>& v)
{
    std::string o;
    for (const std::string& s : v) o += (o.empty() ? "" : ",") + s;
    return o;
}

struct DumpCounts {
    int files = 0, models = 0, unread = 0, trees = 0, motions = 0, badMotions = 0, failed = 0;
};

void dumpPols(const Cart& cart, CartFiles& files, const fs::path& out, DumpCounts& c)
{
    const Tables t(cart);
    const std::vector<std::string> names = t.polNames();
    std::string err;
    for (const auto& [name, at] : files.polVolume()) {
        const CartFiles::Pol* pol = files.pol(name);
        const auto n = std::find(names.begin(), names.end(), name);
        const std::vector<int> ids = n != names.end() ? t.modelIdsOfFile(int(n - names.begin()) + 1) : std::vector<int>{};
        Writer w(files);
        for (size_t i = 0; i < pol->entries.size(); ++i) {
            const PolEntry& e = pol->entries[i];
            if (e.flag) continue;
            const std::optional<Model> m = parseModel(pol->data, e.root, e.end);
            if (!m) {
                ++c.unread;
                continue;
            }
            std::vector<std::string> prims;
            const double zero[3] = {0, 0, 0};
            for (const Primitive& p : modelMesh(*m))
                if (p.corners()) prims.push_back(w.primitive(name, p, zero, -1));
            if (prims.empty()) continue;
            const std::string label = std::to_string(i) + "_m" + std::to_string(i < ids.size() ? ids[i] : 0);
            const int mesh = w.g.add("meshes", "\"name\":" + Glb::str(label) + ",\"primitives\":[" + join(prims) + "]");
            w.g.scene.push_back(w.g.add("nodes", "\"name\":" + Glb::str(label) + ",\"mesh\":" + std::to_string(mesh)));
            ++c.models;
        }
        if (!w.g.write((out / "pol" / (name + ".glb")).string(), err)) ++c.failed;
        ++c.files;
        files.dropCache();
    }
}

void dumpSkeletons(const Cart& cart, CartFiles& files, const fs::path& out, DumpCounts& c)
{
    const Tables t(cart);
    const std::map<int, FilePart> models = t.models();
    std::set<uint32_t> valid = {0};
    for (const auto& [id, p] : models) valid.insert(uint32_t(id));
    const FlatView block = t.block();
    std::set<uint64_t> roots;
    for (uint64_t r : findNodeTrees(block, block.base(), block.base() + block.size(), valid)) roots.insert(r);
    for (uint64_t r : t.typedRoots()) roots.insert(r);
    std::string err;
    for (uint64_t root : roots) {
        std::vector<SkelNode> nodes;
        if (!readSkeleton(block, root, nodes, err)) {
            ++c.failed;
            continue;
        }
        Writer w(files);
        std::vector<std::array<double, 3>> world(nodes.size());
        std::vector<std::string> prims;
        for (size_t i = 0; i < nodes.size(); ++i) {
            const SkelNode& nd = nodes[i];
            for (size_t k = 0; k < 3; ++k) world[i][k] = (i ? double(nd.offset[k]) : 0.0) + (nd.parent >= 0 ? world[size_t(nd.parent)][k] : 0.0);
            std::vector<int> kids;
            for (size_t j = 0; j < nodes.size(); ++j)
                if (nodes[j].parent == int(i)) kids.push_back(int(j));
            const double tr[3] = {i ? nd.offset[0] : 0.0, i ? nd.offset[1] : 0.0, i ? nd.offset[2] : 0.0};
            std::string body = "\"translation\":" + Glb::nums(tr, 3) + ",\"extras\":{\"model\":" + std::to_string(nd.model) +
                               ",\"slot\":" + std::to_string(nd.slot) + ",\"flags\":" + std::to_string(nd.flags) + "}";
            if (!kids.empty()) body += ",\"children\":" + Glb::list(kids);
            w.g.add("nodes", body);
            const auto m = nd.model ? models.find(int(nd.model)) : models.end();
            if (m == models.end()) continue;
            const CartFiles::Pol* pol = files.pol(m->second.file);
            if (!pol || size_t(m->second.index) >= pol->entries.size()) continue;
            const PolEntry& e = pol->entries[size_t(m->second.index)];
            if (const std::optional<Model> mm = parseModel(pol->data, e.root, e.end))
                for (const Primitive& p : modelMesh(*mm))
                    if (p.corners()) prims.push_back(w.primitive(m->second.file, p, world[i].data(), int(i)));
        }
        std::vector<int> joints;
        std::vector<float> ibm(16 * nodes.size(), 0.f);
        for (size_t i = 0; i < nodes.size(); ++i) {
            joints.push_back(int(i));
            for (int k = 0; k < 4; ++k) ibm[16 * i + 5 * size_t(k)] = 1;
            for (int k = 0; k < 3; ++k) ibm[16 * i + 12 + size_t(k)] = float(-world[i][size_t(k)]);
        }
        const int acc = w.g.floats(ibm.data(), nodes.size(), 16);
        const int skin = w.g.add("skins", "\"joints\":" + Glb::list(joints) + ",\"skeleton\":0,\"inverseBindMatrices\":" + std::to_string(acc));
        w.g.scene = {0};
        if (!prims.empty()) {
            const int mesh = w.g.add("meshes", "\"primitives\":[" + join(prims) + "]");
            w.g.scene.push_back(w.g.add("nodes", "\"mesh\":" + std::to_string(mesh) + ",\"skin\":" + std::to_string(skin)));
        }
        char name[32];
        std::snprintf(name, sizeof name, "%08llx.glb", static_cast<unsigned long long>(root));
        if (!w.g.write((out / "skel" / name).string(), err)) ++c.failed;
        ++c.trees;
        files.dropCache();
    }
}

// HOTD2's rotation Rx * Ry * Rz (row vectors) as a column-vector quaternion: qz * qy * qx
void engineQuat(const int16_t* r, double q[4])
{
    constexpr double kAngle = 2 * 3.14159265358979323846 / 65536.0;
    auto axis = [&](int a, int v, double out[4]) {
        const double h = v * kAngle / 2;
        out[0] = out[1] = out[2] = 0;
        out[a] = std::sin(h);
        out[3] = std::cos(h);
    };
    auto mul = [](const double a[4], const double b[4], double o[4]) {
        o[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
        o[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
        o[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
        o[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
    };
    double x[4], y[4], z[4], zy[4];
    axis(0, r[0], x), axis(1, r[1], y), axis(2, r[2], z);
    mul(z, y, zy);
    mul(zy, x, q);
}

void dumpMotions(const CartFiles& files, const fs::path& out, DumpCounts& c)
{
    std::string err;
    for (const auto& [name, at] : files.motVolume()) {
        const std::vector<uint8_t> d = *files.motFile(name);
        const auto u32 = [&](size_t o) { return uint32_t(d[o]) | uint32_t(d[o + 1]) << 8 | uint32_t(d[o + 2]) << 16 | uint32_t(d[o + 3]) << 24; };
        const size_t count = d.size() >= 4 ? u32(0) / 4 : 0;
        Glb g;
        std::vector<int> used;   // nodes made so far
        auto node = [&](int i) {
            while (int(used.size()) <= i) used.push_back(g.add("nodes", "\"name\":\"n" + std::to_string(used.size()) + "\""));
            return used[size_t(i)];
        };
        for (size_t k = 0; k < count && 4 * count <= d.size(); ++k) {
            const size_t a = u32(4 * k), b = k + 1 < count ? u32(4 * k + 4) : d.size();
            if (a > b || b > d.size()) {
                ++c.badMotions;
                continue;
            }
            if (a == b) continue;
            const std::optional<Motion> m = parseMotion(d.data() + a, b - a);
            if (!m) {
                ++c.badMotions;
                continue;
            }
            const size_t F = size_t(m->frames);
            std::vector<float> times(F);
            for (size_t f = 0; f < F; ++f) times[f] = float(f) / 30.0f;
            const int tAcc = g.floats(times.data(), F, 1, 0, true);
            std::vector<std::string> samplers, channels;
            auto channel = [&](int acc, int n, const char* path) {
                channels.push_back("{\"sampler\":" + std::to_string(samplers.size()) + ",\"target\":{\"node\":" + std::to_string(n) +
                                   ",\"path\":\"" + path + "\"}}");
                samplers.push_back("{\"input\":" + std::to_string(tAcc) + ",\"output\":" + std::to_string(acc) + "}");
            };
            for (int i = 0; i < m->nodes; ++i) {
                std::vector<float> q(4 * F);
                for (size_t f = 0; f < F; ++f) {
                    double v[4];
                    engineQuat(&m->rot[(f * size_t(m->nodes) + size_t(i)) * 3], v);
                    for (int j = 0; j < 4; ++j) q[4 * f + size_t(j)] = float(v[j]);
                }
                for (size_t f = 1; f < F; ++f) {   // the short way round from the frame before
                    double dot = 0;   // (in double, as the prototype's numpy: two quaternions at right angles give exactly 0)
                    for (int j = 0; j < 4; ++j) dot += double(q[4 * f + size_t(j)]) * double(q[4 * f - 4 + size_t(j)]);
                    if (dot < 0)
                        for (int j = 0; j < 4; ++j) q[4 * f + size_t(j)] = -q[4 * f + size_t(j)];
                }
                channel(g.floats(q.data(), F, 4), node(i), "rotation");
                if (i == 0) channel(g.floats(m->root.data(), F, 3), node(0), "translation");
            }
            g.add("animations", "\"name\":\"" + std::to_string(k) + "\",\"samplers\":[" + join(samplers) + "],\"channels\":[" +
                                    join(channels) + "]");
            ++c.motions;
        }
        g.scene = used;
        if (!g.write((out / "mot" / (name + ".glb")).string(), err)) ++c.failed;
    }
}

void dumpTables(const Cart& cart, const fs::path& out)
{
    const Tables t(cart);
    std::FILE* f = std::fopen((out / "tables.txt").string().c_str(), "wb");
    if (!f) return;
    for (const auto& [id, p] : t.models()) std::fprintf(f, "model %d %s %d\n", id, p.file.c_str(), p.index);
    for (const auto& [id, p] : t.motions()) std::fprintf(f, "motion %d %s %d %d\n", id, p.file.c_str(), p.index, t.ticks(id));
    for (const Attachment& a : t.attachments()) std::fprintf(f, "attach %d %d\n", a.model, a.node);
    for (const DamageBlock& b : t.damage()) {
        std::fprintf(f, "damage");
        for (const auto& row : b)
            for (int v : row) std::fprintf(f, " %d", v);
        std::fprintf(f, "\n");
    }
    for (uint64_t r : t.typedRoots()) std::fprintf(f, "typed %llx\n", static_cast<unsigned long long>(r));
    std::fclose(f);
}

// ---------------------------------------------------------------- fuzz
struct Fuzz {
    std::mt19937 rng{12345};
    uint32_t pick(size_t n) { return uint32_t(rng() % (n ? n : 1)); }
    // change up to 16 places in [at, at + n); the old bytes are returned to put back
    std::vector<std::pair<size_t, uint8_t>> mutate(std::vector<uint8_t>& d, size_t at, size_t n)
    {
        std::vector<std::pair<size_t, uint8_t>> undo;
        static constexpr uint32_t kEdge[] = {0, 1, 0x7F, 0x80, 0xFF, 0x7FFF, 0x8000, 0xFFFF, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0x10000};
        for (uint32_t k = 1 + pick(16); k-- && n;) {
            const size_t p = at + pick(n);
            const uint32_t v = pick(2) ? kEdge[pick(12)] : uint32_t(rng());
            const size_t w = size_t(1) << pick(3);
            for (size_t i = 0; i < w && p + i < d.size(); ++i) {
                undo.push_back({p + i, d[p + i]});
                d[p + i] = uint8_t(v >> (8 * i));
            }
        }
        return undo;
    }
    static void restore(std::vector<uint8_t>& d, const std::vector<std::pair<size_t, uint8_t>>& undo)
    {
        for (auto it = undo.rbegin(); it != undo.rend(); ++it) d[it->first] = it->second;
    }
};

int fuzz(Cart& cart, int n, const fs::path& tmp, const std::string& zip)
{
    Fuzz fz;
    std::vector<uint8_t>& img = cart.imageForFuzzing();
    const Tables good(cart);
    const ProgramTables& T = cart.program()->tables;
    CartFiles files;
    std::string err;
    if (!files.open(cart, err)) return 1;
    std::vector<std::string> polNames, motNames;
    for (const auto& kv : files.polVolume()) polNames.push_back(kv.first);
    for (const auto& kv : files.motVolume()) motNames.push_back(kv.first);
    const std::vector<uint64_t> typed = good.typedRoots();
    const uint32_t tableAt[] = {T.texNames, T.texCounts, T.texDescPtrs, T.palettes, T.motNames, T.idLists, T.idCounts,
                                T.motLists, T.motCounts, T.ticks, T.attach, T.damage};
    long parsed = 0, refused = 0;
    for (int it = 0; it < n; ++it) {
        const int kind = it % 6;
        if (kind == 0) {   // the program's tables
            const auto undo = fz.mutate(img, tableAt[fz.pick(12)], 0x400);
            const Tables t(cart);
            parsed += long(t.models().size() + t.motions().size() + t.attachments().size() + t.damage().size());
            t.ticks(int(fz.pick(70000)) - 10);
            cart.textureDescriptors(), cart.palettes();
            Fuzz::restore(img, undo);
        } else if (kind == 1) {   // a volume's descriptor, directory and TRANS.TBL
            const uint32_t base = fz.pick(2) ? Cart::kPolVolume : Cart::kTexVolume;
            const auto undo = fz.mutate(img, base + 0x8000, fz.pick(2) ? 0x800 : 0x8000);
            Volume v;
            if (!cart.volume(base, v, err)) ++refused;
            for (const auto& [name, f] : v)
                if (uint64_t(f.offset) + f.size > img.size()) return std::printf("FAIL a file outside the image\n"), 1;
            Fuzz::restore(img, undo);
        } else if (kind == 2) {   // a pol file, compressed (PRS) and decoded
            const std::string& name = polNames[fz.pick(polNames.size())];
            const CartFile f = files.polVolume().at(name);
            const auto undo = fz.mutate(img, f.offset, f.size);
            const std::vector<uint8_t> d = prsLoad(img.data() + f.offset, f.size);
            std::vector<uint8_t> dd = d;
            Fuzz::restore(img, undo);
            fz.mutate(dd, 0, dd.size());
            for (const PolEntry& e : polEntries(dd)) {
                if (const std::optional<Model> m = parseModel(dd, e.root, e.end)) parsed += long(modelMesh(*m).size());
                else ++refused;
                if (fz.pick(4) == 0) break;
            }
        } else if (kind == 3) {   // a picture: its descriptor and bytes
            std::vector<uint8_t> buf(size_t(64) << fz.pick(12));
            for (size_t i = 0; i < buf.size(); i += 7) buf[i] = uint8_t(fz.rng());
            const int sides[] = {0, 1, 2, 3, 8, 64, 255, 1024, 2048, 4096, 65535};
            TexDesc d{sides[fz.pick(11)], sides[fz.pick(11)], uint32_t(fz.pick(16)) << 8 | fz.pick(8), uint32_t(fz.rng() % (buf.size() * 2)), 0};
            const std::vector<std::vector<uint16_t>> pal = cart.palettes();
            if (decodeTexture(buf.data(), buf.size(), d, fz.pick(2) ? &pal[fz.pick(2)] : nullptr)) ++parsed;
            else ++refused;
        } else if (kind == 4) {   // the data block's node trees
            const size_t at = size_t(typed[fz.pick(typed.size())] - cart.layout().blockBase) + cart.layout().blockOffset;
            const auto undo = fz.mutate(img, at, 0x400);
            const Tables t(cart);
            const FlatView b = t.block();
            std::vector<SkelNode> nodes;
            for (uint64_t r : typed)
                if (!readSkeleton(b, r, nodes, err)) ++refused;
            if (it % 600 == 4) {   // (the whole search is slow)
                const uint64_t lo = typed[fz.pick(typed.size())] - 0x2000;
                parsed += long(findNodeTrees(b, lo, lo + 0x8000, {0, 1, 2, 3}).size());
            }
            Fuzz::restore(img, undo);
        } else {   // a motion file
            std::vector<uint8_t> d = *files.motFile(motNames[fz.pick(motNames.size())]);
            const size_t len = 8 + fz.pick(4000);
            d.resize(std::min(d.size(), len + size_t(2000)));
            fz.mutate(d, 0, d.size());
            const size_t a = fz.pick(d.size()), size = fz.pick(d.size() - a + 1);
            if (parseMotion(d.data() + a, size)) ++parsed;
            else ++refused;
        }
    }
    std::printf("fuzz: %d table / file mutations, no crash (%ld things still read, %ld refused)\n", n, parsed, refused);
    // the player's zip: cut short, and with bytes changed
    std::vector<uint8_t> z;
    {
        std::FILE* f = std::fopen(zip.c_str(), "rb");
        if (!f) return 1;
        std::fseek(f, 0, SEEK_END);
        z.resize(size_t(std::ftell(f)));
        std::fseek(f, 0, SEEK_SET);
        const bool ok = std::fread(z.data(), 1, z.size(), f) == z.size();
        std::fclose(f);
        if (!ok) return 1;
    }
    const std::string path = (tmp / "fuzz.zip").string();
    int accepted = 0;
    const int kZips = 24;
    for (int i = 0; i < kZips; ++i) {
        std::vector<uint8_t> d = z;
        if (i < 10) d.resize(i == 0 ? 0 : i == 1 ? 10 : z.size() / 10 * size_t(i - 1) + fz.pick(1000));
        else if (i < 17) fz.mutate(d, d.size() - 1500, 1500);   // the central directory
        else fz.mutate(d, fz.pick(d.size() - 70000), 70000);
        std::FILE* f = std::fopen(path.c_str(), "wb");
        if (!f || std::fwrite(d.data(), 1, d.size(), f) != d.size()) return 1;
        std::fclose(f);
        Cart c;
        std::vector<std::string> log;
        c.offerPath(path, log);
        std::string e;
        if (c.finish(e)) ++accepted;
        else if (e.empty()) return std::printf("FAIL zip %d refused without a reason\n", i), 1;
        if (i == 5) std::printf("cut zip says: %.200s\n", e.c_str());
        std::remove(path.c_str());
    }
    std::printf("fuzz: %d cut / damaged zips, no crash, %d still complete\n", kZips, accepted);
    return 0;
}

bool writeWav(const fs::path& path, const std::vector<int16_t>& pcm)
{
    std::FILE* f = std::fopen(path.string().c_str(), "wb");
    if (!f) return false;
    const uint32_t bytes = uint32_t(pcm.size() * 2), rate = kMusicRate;
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f), u32(36 + bytes), std::fwrite("WAVEfmt ", 1, 8, f), u32(16);
    u16(1), u16(2), u32(rate), u32(rate * 4), u16(4), u16(16), std::fwrite("data", 1, 4, f), u32(bytes);
    const bool ok = std::fwrite(pcm.data(), 2, pcm.size(), f) == pcm.size();
    return std::fclose(f) == 0 && ok;
}

int music(const Cart& cart, const fs::path& out, const std::string& only)
{
    Volume v;
    std::string err;
    if (!cart.volume(Cart::kSoundVolume, v, err)) return std::printf("%s\n", err.c_str()), 1;
    auto file = [&](const CartFile& f) { return std::vector<uint8_t>(cart.bytes(f), cart.bytes(f) + f.size); };
    const auto drv = v.find("AICADRV.BIN");
    if (drv == v.end()) return std::printf("no AICADRV.BIN\n"), 1;
    const std::vector<uint8_t> driver = file(drv->second);
    fs::create_directories(out);
    if (std::FILE* t = std::fopen((out / "pitch.txt").string().c_str(), "w")) {
        for (int p = -6144; p <= 6144; ++p) std::fprintf(t, "%d %u\n", p, unsigned(pitchRegister(driver, p)));
        std::fclose(t);
    }
    int songs = 0, failed = 0;
    for (const auto& [name, at] : v) {
        if (!only.empty() && name != "HOD2DAT_" + only + ".bin") continue;
        const std::vector<uint8_t> bank = file(at);
        for (int r = 0; r < requestCount(bank); ++r)
            for (int i = 0; i < sequenceCount(bank, r); ++i) {
                Sequence seq;
                if (!readSequence(bank, r, i, seq, err)) {
                    std::printf("%s %d %d: %s\n", name.c_str(), r, i, err.c_str()), ++failed;
                    continue;
                }
                if (seq.ticks * kTickSamples < 4u * kMusicRate) continue;   // jingles and effects
                Song song;
                if (!renderSong(bank, driver, r, i, song, err)) {
                    std::printf("%s %d %d: %s\n", name.c_str(), r, i, err.c_str()), ++failed;
                    continue;
                }
                const std::string stem = name.substr(8, name.size() - 12) + "_" + std::to_string(r) + "_" + std::to_string(i);
                std::FILE* t = std::fopen((out / (stem + ".txt")).string().c_str(), "w");
                if (t) {
                    std::fprintf(t, "ticks %u loops %d looptick %u loopstart %zu loopend %zu notes %d stolen %d dsp %d\n",
                                 seq.ticks, seq.loops ? 1 : 0, seq.loopTick, song.loopStart, song.loopEnd, song.notes,
                                 song.stolen, song.dspSends);
                    for (const SeqEvent& e : seq.events)
                        std::fprintf(t, "%u %u %u %u\n", e.tick, e.status, e.data1, e.data2);
                    std::fclose(t);
                }
                if (!writeWav(out / (stem + ".wav"), song.pcm)) ++failed;
                std::printf("%-20s %7.2f s, loop %s %.2f-%.2f, notes %d, stolen %d, dsp %d, peak %.0f, limited %.2f %%\n", stem.c_str(),
                            double(seq.ticks) * kTickSamples / kMusicRate, seq.loops ? "yes" : "no ",
                            double(song.loopStart) / kMusicRate, double(song.loopEnd) / kMusicRate, song.notes, song.stolen,
                            song.dspSends, song.peak,
                            100.0 * double(song.limited) / double(std::max<size_t>(1, song.pcm.size())));
                ++songs;
            }
    }
    std::printf("songs %d, failures %d\n", songs, failed);
    return failed ? 1 : 0;
}

// binary, little endian: the checker (private) reads it back
// the PC version for --pc: opened and checked as the setup does
std::unique_ptr<PcSource> openPc(const std::string& path)
{
    auto pc = std::make_unique<PcSource>();
    std::string err;
    if (!pc->open(path, err)) {
        std::printf("PC version: %s\n", err.c_str());
        return nullptr;
    }
    const PcCheck c = checkPc(*pc);
    for (const std::string& f : c.missing) std::printf("PC version: missing %s\n", f.c_str());
    for (const std::string& f : c.changed) std::printf("PC version: changed %s\n", f.c_str());
    if (!c.ok()) return nullptr;
    return pc;
}

int hotd1Dump(const std::string& zip, const std::string& regions, const std::string& out)
{
    const hotd::game::CheckReport r = hotd::game::checkArcade(zip, regions, false);
    if (!r.ok) return std::printf("the arcade ROMs did not pass the files check\n"), 1;
    std::string err;
    std::unique_ptr<Hotd1Data> d = openArcadeHotd1(regions, err);
    if (!d) return std::printf("%s\n", err.c_str()), 1;
    std::FILE* f = std::fopen(out.c_str(), "wb");
    if (!f) return std::printf("cannot write %s\n", out.c_str()), 1;
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto fnv = [](uint32_t h, const void* p, size_t n) {
        for (size_t i = 0; i < n; ++i) h = (h ^ static_cast<const uint8_t*>(p)[i]) * 16777619u;
        return h;
    };
    u32(uint32_t(d->bodyCount()));
    for (int b = 0; b < d->bodyCount(); ++b) {
        u32(uint32_t(d->bodyJoints(b))), u32(uint32_t(d->body(b).size()));
        for (const H1Node& n : d->body(b))
            u32(n.model), std::fwrite(n.offset, 4, 3, f), u32(uint32_t(n.joint)), u32(uint32_t(n.parent));
    }
    u32(uint32_t(d->motionCount()));
    for (int m = 0; m < d->motionCount(); ++m) {
        const int frames = d->motionFrames(m), joints = d->motionJoints(m);
        uint32_t h = 2166136261u;
        for (int i = 0; joints > 0 && i < frames; ++i) {
            const H1Frame fr = d->frame(m, i);
            h = fnv(h, fr.root, sizeof fr.root);
            h = fnv(h, fr.angles.data(), fr.angles.size() * 6);
        }
        u32(uint32_t(frames)), u32(uint32_t(joints)), u32(h);
    }
    u32(uint32_t(d->modelIds().size()));
    size_t tris = 0;
    for (uint32_t id : d->modelIds()) {
        const H1Model* m = d->model(id);
        u32(id), u32(uint32_t(m->name.size())), std::fwrite(m->name.data(), 1, m->name.size(), f);
        u32(uint32_t(m->tris.size())), tris += m->tris.size();
        for (const H1Triangle& t : m->tris) {
            const H1Material& mat = m->materials[size_t(t.material)];
            std::fwrite(t.p, 4, 9, f), std::fwrite(t.uv, 4, 6, f);
            u32(uint32_t(mat.width)), u32(uint32_t(mat.height));
            if (mat.width)
                u32(fnv(2166136261u, mat.rgba.data(), mat.rgba.size()));
            else
                u32((uint32_t(mat.rgb[0] * 255) << 16) | (uint32_t(mat.rgb[1] * 255) << 8) | uint32_t(mat.rgb[2] * 255));
        }
    }
    std::fclose(f);
    std::printf("bodies %d, motions %d, models %zu, triangles %zu\n", d->bodyCount(), d->motionCount(), d->modelIds().size(), tris);
    return 0;
}

int run(const std::vector<std::string>& a)
{
    if (a.size() < 2) return std::printf("see the top of hotd2_check.cpp\n"), 2;
    if (a[0] == "hotd1" && a.size() == 4) return hotd1Dump(a[1], a[2], a[3]);
    Cart cart;
    if (a[0] == "check") return load(cart, {a.begin() + 1, a.end()}) ? 0 : 1;
    if (!load(cart, {a[1]})) return 1;
    std::string err;
    if (a[0] == "dump" && a.size() == 3) {
        const fs::path out = a[2];
        for (const char* d : {"pol", "skel", "mot"}) fs::create_directories(out / d);
        CartFiles files;
        if (!files.open(cart, err)) return std::printf("%s\n", err.c_str()), 1;
        DumpCounts c;
        dumpPols(cart, files, out, c);
        dumpSkeletons(cart, files, out, c);
        dumpMotions(files, out, c);
        dumpTables(cart, out);
        std::printf("pol files %d, models %d (unreadable %d), skeletons %d, motions %d (unreadable %d), write failures %d\n",
                    c.files, c.models, c.unread, c.trees, c.motions, c.badMotions, c.failed);
        return c.failed ? 1 : 0;
    }
    if (a[0] == "music" && (a.size() == 3 || a.size() == 4)) return music(cart, a[2], a.size() == 4 ? a[3] : std::string());
    if (a[0] == "pack" && a.size() >= 3) {
        std::vector<std::string> args(a.begin() + 3, a.end());
        long cancelAt = -1;
        uint64_t freeBytes = 0;
        std::unique_ptr<PcSource> pc;
        for (size_t i = 0; i + 1 < args.size();) {
            if (args[i] == "--pc") {
                if (!(pc = openPc(args[i + 1]))) return 1;
            } else if (args[i] == "--cancel-at") cancelAt = std::stol(args[i + 1]);
            else if (args[i] == "--free") freeBytes = uint64_t(std::stoull(args[i + 1])) << 20;
            else { ++i; continue; }
            args.erase(args.begin() + long(i), args.begin() + long(i) + 2);
        }
        std::unique_ptr<Hotd1Data> h1;
        if (args.size() == 2 && (!hotd::game::checkArcade(args[0], args[1], false).ok || !(h1 = openArcadeHotd1(args[1], err))))
            return std::printf("HOTD1: %s\n", err.c_str()), 1;
        long step = 0;
        PackResult result;
        // Cancel is only seen at a progress call: the longest time between two is the slowest it can be
        using Clock = std::chrono::steady_clock;
        Clock::time_point last = Clock::now(), cancelled{};
        double gap = 0;
        std::string gapAt;
        const BuildResult r = buildPack(cart, a[2], h1.get(), [&](int, int, const std::string& what) {
            const Clock::time_point now = Clock::now();
            const double g = std::chrono::duration<double>(now - last).count();
            if (g > gap) gap = g, gapAt = what;
            if (g > 0.8) std::printf("gap %.2f s before \"%s\"\n", g, what.c_str());
            last = now;
            if (step++ != cancelAt) return true;
            cancelled = now;
            return false;
        }, result, err, freeBytes, {}, pc.get());
        const Clock::time_point end = Clock::now();
        if (std::chrono::duration<double>(end - last).count() > gap) gap = std::chrono::duration<double>(end - last).count(), gapAt = "the end";
        std::printf("longest time between two cancel checks %.2f s, before \"%s\"\n", gap, gapAt.c_str());
        if (cancelled != Clock::time_point{}) std::printf("cancel done %.2f s after it\n", std::chrono::duration<double>(end - cancelled).count());
        for (const PackItem& i : result.items) {
            if (i.built) std::printf("built   %-22s %6.2f s\n", i.member.c_str(), i.seconds);
            else std::printf("not     %-22s %s\n", i.member.c_str(), i.why.c_str());
            for (const std::string& n : i.notes) std::printf("  note: %s\n", n.c_str());
        }
        std::printf("%s %s (%ld steps)\n", r == BuildResult::Ok ? "built" : r == BuildResult::Cancelled ? "cancelled" : "failed",
                    r == BuildResult::Ok ? result.dir.c_str() : err.c_str(), step);
        return r == BuildResult::Ok ? 0 : r == BuildResult::Cancelled ? 3 : 1;
    }
    // the PC version's bodies as <out>/<name>.glb, as they are (none named: list them)
    if ((a[0] == "pcbody" || a[0] == "pcstand") && a.size() >= 4) {
        const bool stand = a[0] == "pcstand";   // (re-bound standing, as the pack has them)
        const std::unique_ptr<PcSource> pc = openPc(a[2]);
        PcGame game;
        if (!pc || !game.open(*pc, err)) return std::printf("%s\n", err.c_str()), 1;
        if (a.size() == 4)
            for (const Body& x : game.bodies()) std::printf("body %s type %d slots %d root %llx\n", x.name.c_str(), x.type, x.slots, (unsigned long long)x.root);
        fs::create_directories(a[3]);
        int failed = 0;
        for (size_t i = 4; i < a.size(); ++i) {
            const Body* x = game.body(a[i]);
            CharacterModel m;
            CharacterStats s;
            if (!x || !buildBody(game, *x, m, s, err) || !(!stand || standRecapBody(m, err)) || !writeCharacterGlb(m, (fs::path(a[3]) / (a[i] + ".glb")).string(), err)) {
                std::printf("failed %s %s\n", a[i].c_str(), x ? err.c_str() : "not in the program's body table"), ++failed;
                continue;
            }
            std::printf("%s nodes %d parts %d tris %d belt %d tex %d clips %d\n", a[i].c_str(), s.nodes, s.parts, s.triangles, s.belts, s.textures, s.clips);
        }
        return failed ? 1 : 0;
    }
    // the recap's boss rig members into <out>/<member>
    if (a[0] == "pcrigs" && a.size() >= 5) {
        const std::unique_ptr<PcSource> pc = openPc(a[2]);
        PcGame game;
        if (!pc || !game.open(*pc, err)) return std::printf("%s\n", err.c_str()), 1;
        int failed = 0;
        for (size_t i = 4; i < a.size(); ++i)
            if (recapRigMember(a[i], game, fs::path(a[3]) / a[i], {}, err) != BuildResult::Ok)
                std::printf("failed %s %s\n", a[i].c_str(), err.c_str()), ++failed;
            else std::printf("built %s\n", a[i].c_str());
        return failed ? 1 : 0;
    }
    // the recap's looks on HOTD1's parts into <out>/<member>: pclooks <zip> <pc> <out> <HOTD1 zip> <regions> <member>...
    if (a[0] == "pclooks" && a.size() >= 7) {
        const std::unique_ptr<PcSource> pc = openPc(a[2]);
        PcGame game;
        if (!pc || !game.open(*pc, err)) return std::printf("%s\n", err.c_str()), 1;
        std::unique_ptr<Hotd1Data> h1;
        if (!hotd::game::checkArcade(a[4], a[5], false).ok || !(h1 = openArcadeHotd1(a[5], err)))
            return std::printf("HOTD1: %s\n", err.c_str()), 1;
        int failed = 0;
        for (size_t i = 6; i < a.size(); ++i)
            if (recapLookMember(a[i], game, *h1, fs::path(a[3]) / a[i], {}, err) != BuildResult::Ok)
                std::printf("failed %s %s\n", a[i].c_str(), err.c_str()), ++failed;
            else std::printf("built %s\n", a[i].c_str());
        return failed ? 1 : 0;
    }
    // the recap scene into <out>: pcscene <zip> <pc> <out> <font>
    if (a[0] == "pcscene" && a.size() == 5) {
        const std::unique_ptr<PcSource> pc = openPc(a[2]);
        PcGame game;
        if (!pc || !game.open(*pc, err)) return std::printf("%s\n", err.c_str()), 1;
        if (recapSceneMember(game, *pc, a[3], a[4], {}, err) != BuildResult::Ok) return std::printf("failed %s\n", err.c_str()), 1;
        std::printf("built scene\n");
        return 0;
    }
    // the crosshairs of one PC source (folder, zip or CD image) into <out>, and with <installed> every file of that
    // installed copy read from the source and compared
    if (a[0] == "pcsame" && (a.size() == 4 || a.size() == 5)) {
        using Clock = std::chrono::steady_clock;
        const Clock::time_point t0 = Clock::now();
        const std::unique_ptr<PcSource> pc = openPc(a[2]);
        if (!pc) return 1;
        std::printf("opened and checked in %.3f s\n", std::chrono::duration<double>(Clock::now() - t0).count());
        if (!addPcCrosshairs(*pc, a[3], err)) return std::printf("%s\n", err.c_str()), 1;
        if (a.size() == 4) return 0;
        int same = 0, differ = 0, absent = 0;
        for (const fs::directory_entry& e : fs::recursive_directory_iterator(a[4])) {
            if (!e.is_regular_file()) continue;
            std::string rel = e.path().lexically_relative(a[4]).generic_string();
            std::transform(rel.begin(), rel.end(), rel.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; });
            std::ifstream in(e.path(), std::ios::binary);
            const std::vector<uint8_t> want{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
            const std::optional<std::vector<uint8_t>> got = pc->read(rel);
            if (got && *got == want) ++same;
            else std::printf("%s %s\n", got ? "differs" : "not given", rel.c_str()), ++(got ? differ : absent);
        }
        std::printf("files equal %d, differ %d, not given %d\n", same, differ, absent);
        return differ ? 1 : 0;
    }
    if (a[0] == "member" && (a.size() == 4 || a.size() == 6 || a.size() == 8)) {
        std::unique_ptr<PcSource> pc;
        if (a.size() == 8 && (a[6] != "--pc" || !(pc = openPc(a[7])))) return 1;
        std::vector<std::string> notes;
        std::unique_ptr<Hotd1Data> h1;
        if (a.size() >= 6) {
            if (!hotd::game::checkArcade(a[4], a[5], false).ok || !(h1 = openArcadeHotd1(a[5], err)))
                return std::printf("HOTD1: %s\n", err.c_str()), 1;
        }
        const BuildResult r = buildMember(cart, a[2], a[3], [](int, int, const std::string&) { return true; }, err, &notes, h1.get(), pc.get());
        for (const std::string& n : notes) std::printf("note: %s\n", n.c_str());
        std::printf("%s %s\n", r == BuildResult::Ok ? "built" : "failed", err.c_str());
        return r == BuildResult::Ok ? 0 : 1;
    }
    if (a[0] == "character" && a.size() >= 3) {   // every named body (none: list them) as <out>/<name>.glb
        CartFiles files;
        if (!files.open(cart, err)) return std::printf("%s\n", err.c_str()), 1;
        CharacterBuilder b(cart, files);
        if (a.size() == 3)
            for (const Body& x : b.bodies()) std::printf("body %s type %d slots %d root %llx\n", x.name.c_str(), x.type, x.slots, (unsigned long long)x.root);
        fs::create_directories(a[2]);
        int failed = 0;
        for (size_t i = 3; i < a.size(); ++i) {
            const Body* x = b.body(a[i]);
            CharacterStats s;
            if (!x || !b.write(*x, (fs::path(a[2]) / (a[i] + ".glb")).string(), s, err)) {
                std::printf("failed %s %s\n", a[i].c_str(), x ? err.c_str() : "not on the cartridge"), ++failed;
                continue;
            }
            std::printf("%s nodes %d parts %d tris %d belt %d tex %d clips %d\n", a[i].c_str(), s.nodes, s.parts, s.triangles, s.belts, s.textures, s.clips);
            files.dropCache();
        }
        return failed ? 1 : 0;
    }
    if (a[0] == "fuzz" && a.size() == 4) return fuzz(cart, std::stoi(a[2]), a[3], a[1]);
    return std::printf("unknown command\n"), 2;
}

} // namespace

int main(int argc, char** argv)
{
    const auto t0 = std::chrono::steady_clock::now();
    const int rc = run({argv + 1, argv + argc});
    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    size_t peak = 0;
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS pm{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pm, sizeof pm)) peak = pm.PeakWorkingSetSize;
#endif
    std::printf("time %.2f s, peak memory %zu MB\n", s, peak >> 20);
    return rc;
}
