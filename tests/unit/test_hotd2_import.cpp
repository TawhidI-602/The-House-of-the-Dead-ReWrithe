// The HOTD2 importer (src/addon/hotd2) on made-up data only: no byte of any game.
#include "check.h"

#include "addon/hotd2/card_motion.h"
#include "addon/hotd2/character_passes.h"
#include "addon/hotd2/music.h"
#include "addon/hotd2/no_children.h"
#include "addon/hotd2/cart.h"
#include "addon/hotd2/formats.h"
#include "addon/hotd2/glb.h"
#include "addon/hotd2/mesh.h"
#include "addon/hotd2/png_pack.h"
#include "addon/hotd2/prs.h"
#include "addon/hotd2/tables.h"
#include "addon/hotd2/uv_mirror.h"
#include "assets/archive.h"

#include <cstring>
#include <filesystem>
#include <fstream>

using namespace hotd::hotd2;

namespace {

void put32(std::vector<uint8_t>& d, size_t at, uint32_t v)
{
    if (d.size() < at + 4) d.resize(at + 4);
    for (int i = 0; i < 4; ++i) d[at + size_t(i)] = uint8_t(v >> (8 * i));
}
void putf(std::vector<uint8_t>& d, size_t at, float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    put32(d, at, u);
}

// a zip of stored entries
std::vector<uint8_t> zipOf(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files)
{
    std::vector<uint8_t> z, dir;
    auto le = [](std::vector<uint8_t>& o, uint32_t v, int n) {
        for (int i = 0; i < n; ++i) o.push_back(uint8_t(v >> (8 * i)));
    };
    for (const auto& [name, data] : files) {
        const uint32_t at = uint32_t(z.size()), crc = hotd::crc32(data.data(), data.size()), n = uint32_t(data.size());
        le(z, 0x04034b50, 4), le(z, 20, 2), le(z, 0, 2), le(z, 0, 2), le(z, 0, 4), le(z, crc, 4), le(z, n, 4), le(z, n, 4);
        le(z, uint32_t(name.size()), 2), le(z, 0, 2);
        z.insert(z.end(), name.begin(), name.end());
        z.insert(z.end(), data.begin(), data.end());
        le(dir, 0x02014b50, 4), le(dir, 20, 2), le(dir, 20, 2), le(dir, 0, 2), le(dir, 0, 2), le(dir, 0, 4), le(dir, crc, 4);
        le(dir, n, 4), le(dir, n, 4), le(dir, uint32_t(name.size()), 2), le(dir, 0, 2), le(dir, 0, 2), le(dir, 0, 2);
        le(dir, 0, 2), le(dir, 0, 4), le(dir, at, 4);
        dir.insert(dir.end(), name.begin(), name.end());
    }
    const uint32_t dirAt = uint32_t(z.size());
    z.insert(z.end(), dir.begin(), dir.end());
    le(z, 0x06054b50, 4), le(z, 0, 4), le(z, uint32_t(files.size()), 2), le(z, uint32_t(files.size()), 2);
    le(z, uint32_t(dir.size()), 4), le(z, dirAt, 4), le(z, 0, 2);
    return z;
}

std::string tempFile(const char* name, const std::vector<uint8_t>& d)
{
    const auto p = std::filesystem::temp_directory_path() / name;
    std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size()));
    return p.string();
}

struct Fake {
    std::vector<uint8_t> prog = std::vector<uint8_t>(0x1000, 1), chip = std::vector<uint8_t>(0x2000, 2),
                         other = std::vector<uint8_t>(0x800, 3);
    CartLayout l;
    Fake()
    {
        l.programSize = 0x1000, l.chipSize = 0x2000, l.imageSize = 0x4000, l.programBase = 0x0C020000;
        l.data = {{"mpr-test.ic1", 1, hotd::crc32(chip.data(), chip.size())}};
        l.programs = {{CartSet::Hotd2, "hotd2", "epr-test.ic22", hotd::crc32(prog.data(), prog.size()), true, {}}};
        l.hotd1 = {hotd::crc32(other.data(), other.size())};
    }
    std::string verify(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files, bool* ok = nullptr) const
    {
        Cart c(l);
        const std::string path = tempFile("hotd2_unit.zip", zipOf(files));
        std::vector<std::string> log;
        c.offerPath(path, log);
        std::string err;
        const bool r = c.finish(err);
        if (ok) *ok = r;
        std::filesystem::remove(path);
        return err;
    }
};

bool has(const std::string& s, const char* what) { return s.find(what) != std::string::npos; }

} // namespace

TEST(hotd2, cartridge_verification_names_what_is_wrong)
{
    Fake f;
    bool ok = false;
    CHECK(f.verify({{"epr-test.ic22", f.prog}, {"renamed.bin", f.chip}}, &ok).empty());
    CHECK(ok);
    CHECK(has(f.verify({{"epr-test.ic22", f.prog}}), "1 files are missing: mpr-test.ic1"));
    std::vector<uint8_t> bad = f.chip;
    bad[5] ^= 1;
    CHECK(has(f.verify({{"epr-test.ic22", f.prog}, {"mpr-test.ic1", bad}}), "mpr-test.ic1 is wrong: CRC"));
    bad.resize(0x1FFF);
    CHECK(has(f.verify({{"epr-test.ic22", f.prog}, {"mpr-test.ic1", bad}}), "mpr-test.ic1 is wrong: size 8191"));
    CHECK(has(f.verify({{"epr-19000.15", f.other}}), "the first game"));
    CHECK(has(f.verify({{"readme.txt", {1, 2, 3}}}), "no HOTD2 chips found"));
}

TEST(hotd2, a_cut_or_damaged_zip_is_refused_with_a_reason)
{
    Fake f;
    const std::vector<uint8_t> z = zipOf({{"epr-test.ic22", f.prog}, {"mpr-test.ic1", f.chip}});
    for (size_t n = 0; n < z.size(); n += 97) {
        Cart c(f.l);
        const std::string path = tempFile("hotd2_cut.zip", std::vector<uint8_t>(z.begin(), z.begin() + ptrdiff_t(n)));
        std::vector<std::string> log;
        c.offerPath(path, log);
        std::string err;
        CHECK(!c.finish(err) && !err.empty());
        std::filesystem::remove(path);
    }
}

TEST(hotd2, tables_outside_the_program_read_as_empty)
{
    Fake f;
    f.l.programs[0].tables.texNames = 0xFFFFFFF0u;
    f.l.programs[0].tables.idCounts = 0xFF0;
    f.l.programs[0].tables.idLists = 0x2000;
    f.l.programs[0].tables.attach = 0x10, f.l.programs[0].tables.attachCount = 1000000;
    f.l.programs[0].tables.texFiles = 20;
    Cart c(f.l);
    std::string why, err;
    c.offer("epr-test.ic22", f.prog.data(), f.prog.size(), why);
    c.offer("mpr-test.ic1", f.chip.data(), f.chip.size(), why);
    CHECK(c.finish(err));
    const Tables t(c);
    CHECK(t.models().empty());
    CHECK(t.attachments().empty());
    CHECK(t.typedRoots().empty());
    CHECK_EQ(t.ticks(1 << 20), 0);
}

TEST(hotd2, prs_round_trip_and_broken_streams)
{
    std::vector<uint8_t> d;
    for (int i = 0; i < 3000; ++i) d.push_back(uint8_t((i % 50) * (i / 700 + 1)));
    const std::vector<uint8_t> z = prsCompressSimple(d.data(), d.size());
    CHECK(z.size() < d.size());
    CHECK(prsLoad(z.data(), z.size()) == d);
    std::vector<uint8_t> out;
    const uint8_t back[] = {0x00, 0xFF};   // a copy from before the start
    CHECK(!prsDecompress(back, sizeof back, 0, out));
}

TEST(hotd2, textures_decode_and_oversized_ones_are_refused)
{
    // 2 x 2 twiddled ARGB1555: texel order (0,0) (0,1) (1,0) (1,1); rows are stored bottom up
    const uint16_t t[4] = {0xFC00, 0x83E0, 0x801F, 0x0000};
    const auto img = decodeTexture(reinterpret_cast<const uint8_t*>(t), sizeof t, {2, 2, 0x100, 0, 0}, nullptr);
    CHECK(img.has_value());
    CHECK(img->rgba == (std::vector<uint8_t>{0, 255, 0, 255, 0, 0, 0, 0, 255, 0, 0, 255, 0, 0, 255, 255}));
    CHECK(!decodeTexture(reinterpret_cast<const uint8_t*>(t), sizeof t, {4096, 4096, 0x100, 0, 0}, nullptr));
    CHECK(!decodeTexture(reinterpret_cast<const uint8_t*>(t), sizeof t, {64, 64, 0x300, 0, 0}, nullptr));
}

TEST(hotd2, a_model_becomes_wound_mirrored_triangles)
{
    // root block at 0 (0x18), one material with flip-U, one strip of 3 vertices
    std::vector<uint8_t> d(0x18 + 0x50 + 8 + 3 * 32 + 4, 0);
    put32(d, 0x18, 0x80000000u);
    put32(d, 0x18 + 4 * 2, 1u << 29 | 1u << 18);   // ONE / ZERO, mirrored along u
    put32(d, 0x18 + 4 * 8, 0);
    for (int i = 11; i < 15; ++i) putf(d, 0x18 + 4 * size_t(i), 1.f);
    size_t at = 0x68;
    put32(d, at, 1), put32(d, at + 4, 3);
    at += 8;
    const float v[3][8] = {{0, 0, 0, 0, 0, -1, 1.5f, 1}, {1, 0, 0, 0, 0, -1, 2.5f, 1}, {0, 1, 0, 0, 0, -1, 1.5f, 0}};
    for (int k = 0; k < 3; ++k)
        for (int i = 0; i < 8; ++i) putf(d, at + 32 * size_t(k) + 4 * size_t(i), v[k][i]);
    const auto m = parseModel(d, 0, uint32_t(d.size()));
    CHECK(m.has_value());
    const std::vector<Primitive> p = modelMesh(*m);
    CHECK_EQ(p.size(), size_t(1));
    CHECK_EQ(p[0].corners(), size_t(3));
    // the face's front was +z, its normals say -z: the last two corners swapped
    CHECK_EQ(p[0].pos[3], 0.0);
    CHECK_EQ(p[0].pos[4], 1.0);
    // u from 1.5 on a mirrored axis moves by an even number (0): it stays 1.5
    CHECK_EQ(p[0].uv[0], 1.5f);
    CHECK_EQ(p[0].uv[1], 0.f);
    for (size_t n = 0; n < d.size(); ++n) parseModel(std::vector<uint8_t>(d.begin(), d.begin() + ptrdiff_t(n)), 0, uint32_t(d.size()));
}

TEST(hotd2, a_looping_skeleton_and_short_motions_are_refused)
{
    std::vector<uint8_t> d(64, 0);
    d[22] = 1;                  // one child
    put32(d, 24, 0x1000);       // itself
    std::vector<SkelNode> nodes;
    std::string err;
    CHECK(!readSkeleton(FlatView(d.data(), d.size(), 0x1000), 0x1000, nodes, err));
    std::vector<uint8_t> mot(4 + 2 * 20, 0);
    put32(mot, 0, 2);
    CHECK(parseMotion(mot.data(), mot.size()).has_value());
    put32(mot, 0, 90000);
    CHECK(!parseMotion(mot.data(), mot.size()));
}

TEST(hotd2, png_and_glb_are_well_formed)
{
    std::vector<uint8_t> rgba;
    for (int i = 0; i < 64 * 64 * 4; ++i) rgba.push_back(uint8_t((i / 256) * 7 + (i % 3)));
    const std::vector<uint8_t> png = encodePng(64, 64, rgba);
    CHECK(png.size() < rgba.size() / 2);
    std::vector<uint8_t> raw(64 * (64 * 4 + 1));
    CHECK(hotd::inflateRaw(png.data() + 8 + 25 + 8 + 2, png.size() - (8 + 25 + 8 + 2) - 4 - 4 - 12, raw.data(), raw.size()));
    for (int y = 0; y < 64; ++y) CHECK(std::memcmp(&raw[size_t(y) * 257 + 1], &rgba[size_t(y) * 256], 256) == 0);
    Glb g;
    const float p[6] = {0, 1, 2, -3, 4, 5};
    g.floats(p, 2, 3, Glb::kArrayBuffer, true);
    g.scene = {g.add("nodes", "\"name\":" + Glb::str("a\"b"))};
    const std::vector<uint8_t> b = g.bytes();
    CHECK(b.size() % 4 == 0 && std::memcmp(b.data(), "glTF", 4) == 0);
    CHECK_EQ(size_t(b[8]) | size_t(b[9]) << 8, b.size());
    const std::string js(b.begin() + 20, b.begin() + 20 + (size_t(b[12]) | size_t(b[13]) << 8));
    CHECK(has(js, "\"min\":[-3,1,2]") && has(js, "a\\\"b"));
}

namespace {

// a made-up bank: one request, one sequence: a command, a segment with running status and a long delta, a jump back
std::vector<uint8_t> fakeBank()
{
    std::vector<uint8_t> b(0x200, 0);
    auto put = [&](size_t at, std::initializer_list<uint8_t> v) {
        for (uint8_t x : v) b[at++] = x;
    };
    auto word = [&](size_t at, uint32_t v) {
        for (int i = 0; i < 4; ++i) b[at + size_t(i)] = uint8_t(v >> (8 * i));
    };
    put(0, {'D', 'T', 'P', 'K'});
    word(0x2C, 0x60);                       // section 3: the sequences
    word(0x60, 0);                          // one request
    word(0x64, 0xA8000008);                 // its list at +8
    word(0x68, 0);                          // one sequence
    word(0x6C, 0x10);                       // at +0x10 = 0x70
    b[0x70] = 0x40;                         // a word list at 0x74
    word(0x74, 0x80A00012);                 // command A0 00 12
    word(0x78, 0x20);                       // segment at 0x90
    word(0x7C, 0x90000008);                 // jump back to 0x78
    put(0x90, {0x91, 60, 100, 10,           // note on, then 10 ticks
               62, 0x80 | 90,               // running status, no time after it
               0x81, 60, 0x81, 0x00,        // note off, then 128 ticks
               0xE1, 70, 5,                 // bend
               0xFF});
    return b;
}

} // namespace

TEST(hotd2, a_sequence_reads_with_running_status_long_times_and_its_loop)
{
    const std::vector<uint8_t> b = fakeBank();
    CHECK(requestCount(b) == 1 && sequenceCount(b, 0) == 1);
    Sequence s;
    std::string err;
    CHECK(readSequence(b, 0, 0, s, err));
    CHECK(s.events.size() == 5);
    if (s.events.size() == 5) {
        CHECK(s.events[0].status == 0xA0 && s.events[0].data2 == 0x12);
        CHECK(s.events[1].tick == 0 && s.events[1].status == 0x91 && s.events[1].data1 == 60 && s.events[1].data2 == 100);
        CHECK(s.events[2].tick == 10 && s.events[2].data1 == 62 && s.events[2].data2 == 90);
        CHECK(s.events[3].tick == 10 && s.events[3].status == 0x81);
        CHECK(s.events[4].tick == 138 && s.events[4].status == 0xE1 && s.events[4].data2 == 70);
    }
    CHECK(s.loops && s.loopTick == 0 && s.loopEvent == 1 && s.ticks == 143);
    CHECK(sequenceCount(b, 1) == 0 && !readSequence(b, 1, 0, s, err));
    CHECK(requestCount(std::vector<uint8_t>(8, 0)) == 0);
}

TEST(hotd2, the_pitch_register_takes_its_octave_and_reads_the_table_as_the_chip_cpu_does)
{
    std::vector<uint8_t> d(0x5A00, 0);
    for (int i = 0; i < 0x300; ++i) d[0x5248 + 2 * size_t(i)] = uint8_t(i), d[0x5249 + 2 * size_t(i)] = uint8_t(i >> 8);
    CHECK(pitchRegister(d, 0) == 0);
    CHECK(pitchRegister(d, 4 * 5) == 5);
    CHECK(pitchRegister(d, 0xC00 + 4 * 5) == 0x800 + 5);
    CHECK(pitchRegister(d, -0xC00 + 4 * 5) == 0x7800 + 5);
    CHECK(pitchRegister(d, -4) == 0x7800 + 0x2FF);
}

TEST(hotd2, no_child_body_passes_the_list)
{
    for (const char* child : {"hito_boyaa", "hito_garl", "hito_garl2", "hitoc"}) CHECK(isChildBody(child));
    CHECK(!isChildBody("hito_gal") && !isChildBody("player1"));
}

TEST(hotd2, the_chest_moves_under_the_hips_and_stays_where_it_was)
{
    CharacterModel m;
    m.nodes.resize(10);
    for (int i = 1; i < 10; ++i) m.nodes[size_t(i)].parent = 0, m.nodes[0].children.push_back(i);
    m.nodes[1].translation = {0, 3, 0};
    m.nodes[9].translation = {0, 1, 0};
    CharClip c;
    c.frames = 1;
    const float half = 0.70710677f;   // the hips turned a quarter about z, the chest not
    c.channels.push_back({9, true, {0, 0, half, half}});
    c.channels.push_back({1, true, {0, 0, 0, 1}});
    m.clips.push_back(c);
    std::string err;
    CHECK(chestUnderHips(m, err));
    CHECK(m.nodes[1].parent == 9 && m.nodes[0].children.size() == 8 && m.nodes[1].translation[1] == 2.0);
    // the chest's place in its parent: (0, 2, 0) from the hips in the world, seen from the turned hips: (2, 0, 0)
    const ClipChannel& place = m.clips[0].channels.back();
    CHECK(place.node == 1 && !place.rotation);
    CHECK(std::fabs(place.values[0] - 2.0f) < 1e-5f && std::fabs(place.values[1]) < 1e-5f);
    CHECK(std::fabs(m.clips[0].channels[1].values[2] + half) < 1e-5f);   // and turned back
}

TEST(hotd2, green_wounds_turn_red_and_other_pixels_stay)
{
    CharacterModel m;
    m.body = "znken";
    m.images.push_back({"znken_4_naomi", {2, 1, {10, 200, 20, 255, 90, 100, 90, 255}}});
    m.images.push_back({"other", {1, 1, {90, 100, 90, 255}}});
    redBlood(m);
    CHECK(m.images[0].picture.rgba[0] == 200 && m.images[0].picture.rgba[1] == 4 && m.images[0].picture.rgba[2] == 8);
    CHECK(m.images[0].picture.rgba[4] == 100 && m.images[0].picture.rgba[5] == 90);
    CHECK(m.images[1].picture.rgba[0] == 90 && m.images[1].picture.rgba[1] == 100);
}

TEST(hotd2, a_mirrored_picture_is_baked_beside_its_mirror_image)
{
    CharacterModel m;
    m.images.push_back({"skin", {2, 1, {255, 0, 0, 255, 0, 255, 0, 255}}});
    CharMaterial mat;
    mat.image = 0;
    mat.mirror = {true, false};
    m.materials.push_back(mat);
    mat.mirror = {false, false};
    m.materials.push_back(mat);   // (the same picture, not mirrored: untouched)
    Triangle t{};
    t.uv[0][0] = 1.25f, t.uv[1][0] = 1.75f, t.uv[2][0] = 1.25f;
    m.parts = {{t}, {t}};
    const CharacterModel out = bakeMirrors(m);
    // HOTD2 shows u = 1.25 as u = 0.75 (green): the baked picture read with plain repeat must give the same
    const Image& img = out.images[size_t(out.materials[0].image)].picture;
    CHECK_EQ(img.w, 4);
    const size_t x = size_t(out.parts[0][0].uv[0][0] * float(img.w)) % size_t(img.w);
    CHECK_EQ(int(img.rgba[4 * x + 1]), 255);
    CHECK_EQ(out.parts[0][0].uv[0][0], 0.625f);   // (halved along the doubled axis)
    CHECK_EQ(out.materials[1].image, 0);
    CHECK_EQ(out.parts[1][0].uv[0][0], 1.25f);
}

// (a pose names its opacity before its size: a half-faded handwriting line is not a half-sized one)
TEST(hotd2, card_poses_keep_size_and_opacity_apart)
{
    int found = 0;
    for (const hotd::hotd2::CardMove& m : hotd::hotd2::cardMoves()) {
        const std::string layer = m.layer;
        if (layer == "U" && m.f0 == 46) { ++found; CHECK(m.from[2] == 1 && m.from[3] == 1 && m.from[4] == .5); }
        if (layer == "U" && m.f0 == 71) { ++found; CHECK(m.from[2] == .7 && m.from[3] == .7 && m.from[4] == 1); }
    }
    CHECK(found == 2);
}
