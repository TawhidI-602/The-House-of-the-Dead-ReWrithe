// HOTD2 add-on: blood-spray-hotd2: HOTD2's hit spray and flying chunks on HOTD1's (HOTD2 kept HOTD1's routines). The spray:
// common.bin models 0..24, 0.3 their size, fading by the models' own alpha; the chunks: models 616.. in the order of the
// program's table at 0x0C0E0438, 57 frames. Its pictures are written as blood shapes (brightness only): the game draws them
// in the player's blood color; the sizes by hit are the engine's (blood_effect = hotd2). The prototype's spraypack.py.
#include "addon/hotd2/around.h"
#include "addon/hotd2/blood_geometry.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/small_members.h"
#include "addon/hotd2/tables.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace hotd::hotd2 {

namespace {

constexpr int kSprays = 25, kSpraySlots = 29, kChunks = 57, kChunkFirstId = 0x154B, kChunkFirstModel = 616;
constexpr uint64_t kChunkTable = 0x0C0E0438 - 0x0C020000;

void shape(Image& img, double fade)
{
    for (size_t i = 0; i < img.rgba.size(); i += 4) {
        const uint8_t v = std::max({img.rgba[i], img.rgba[i + 1], img.rgba[i + 2]});
        img.rgba[i] = img.rgba[i + 1] = img.rgba[i + 2] = v;
        img.rgba[i + 3] = uint8_t(std::nearbyint(img.rgba[i + 3] * fade));
    }
}

} // namespace

BuildResult bloodSprayMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress, std::vector<std::string>&,
                             std::string& err)
{
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    std::string ini = "; HOTD2's blood spray and flying chunks, built from your own copy\n[mod]\nname = Blood Spray\nauthor = ReWrithe\n"
                      "version = 1\ntype = models\nmodels = both\nlighting = flat\n";
    char line[96], name[32];
    auto member = [&](int id, const char* file) {
        std::snprintf(line, sizeof line, "\n[model]\nid = %x\nfile = models\\%s\nblood_effect = hotd2\n", unsigned(id), file);
        ini += line;
    };
    auto write = [&](const char* file, Surface& s) {
        s.extras = "\"blood\":\"shape\"";
        return writeSurfaces(root / "models" / file, s.material, {s}, false, err);
    };
    for (int f = 0; f < kSprays; ++f) {
        if (progress && !progress(f, kSprays + kChunks, "blood spray")) return BuildResult::Cancelled;
        const std::optional<Model> m = cartModel(files, "common.bin", f);
        std::optional<Image> img;
        if (m && !m->chunks.empty()) img = files.texture("scr_blood_green.bin", int(m->chunks[0].texture));
        if (!img) {
            err = "blood spray: common.bin model " + std::to_string(f) + " cannot be read";
            return BuildResult::Failed;
        }
        const Chunk& c = m->chunks[0];
        Surface s;
        s.material = "hotd2_spray";
        corners(*m, 0.3, s);
        shape(*img, ((c.words[2] >> 6) & 3) == 3 ? double(c.diffuse[3]) : 1.0);
        s.img = std::move(*img);
        std::snprintf(name, sizeof name, "spray_%02d.glb", f);
        if (!write(name, s)) return BuildResult::Failed;
        member(7 + f, name);
    }
    Surface none;
    none.material = "hotd2_spray";
    none.pos.assign(9, 0.f);
    none.nrm = {0, 1, 0, 0, 1, 0, 0, 1, 0};
    none.uv.assign(6, 0.f);
    none.img = Image{4, 4, std::vector<uint8_t>(64, 0)};
    if (!write("none.glb", none)) return BuildResult::Failed;
    for (int f = kSprays; f < kSpraySlots; ++f) member(7 + f, "none.glb");   // (HOTD1's last four frames: nothing)

    const uint8_t* order = Tables(cart).programBytes(kChunkTable, 2 * kChunks);
    std::optional<Image> img = files.texture("scr_blood_green.bin", 35);
    if (!order || !img) {
        err = "blood spray: the chunks' table or picture cannot be read";
        return BuildResult::Failed;
    }
    shape(*img, 1.0);
    for (size_t i = 3; i < img->rgba.size(); i += 4) img->rgba[i] = 255;   // (HOTD2 leaves this picture's alpha out)
    for (int f = 0; f < kChunks; ++f) {
        if (progress && !progress(kSprays + f, kSprays + kChunks, "blood chunks")) return BuildResult::Cancelled;
        const int id = order[2 * f] | order[2 * f + 1] << 8;
        const std::optional<Model> m = cartModel(files, "common.bin", kChunkFirstModel + id - kChunkFirstId);
        if (!m) {
            err = "blood spray: chunk " + std::to_string(f) + " cannot be read";
            return BuildResult::Failed;
        }
        Surface s;
        s.material = "hotd2_chunk";
        s.blend = false;
        corners(*m, 1.0, s);
        s.img = *img;
        std::snprintf(name, sizeof name, "chunk_%02d.glb", f);
        if (!write(name, s)) return BuildResult::Failed;
        member(0x46B + f, name);
    }
    return writeText(root / "mod.ini", ini, err) ? BuildResult::Ok : BuildResult::Failed;
}

} // namespace hotd::hotd2
