// HOTD2 add-on: HOTD2's bat on HOTD1's (bats_part.h). HOTD2 draws a bat as two figures (class 0x46 of its program,
// 0x0C037E38): the body, and the wings 1 over and 2 behind its node 1, tipped by 0xE800, with a motion of their own at
// the same tick; the skin between the wings are belts (belts.h). Here both are posed at one moment of the beat and
// written as one still model in HOTD1's space (z mirrored: HOTD2's bat looks to -z, HOTD1's to +z), as large as HOTD1's
// from wing tip to wing tip, its body where HOTD1's is. HOTD2's bat has no wounds: the shot ones keep HOTD1's own blood.
#include "addon/hotd2/bats_part.h"

#include "addon/hotd2/still_figure.h"
#include "addon/hotd2/uv_mirror.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>

namespace hotd::hotd2 {

namespace {

constexpr uint32_t kWing = 0x54, kShot = 0x68;
constexpr int kWingFrames = 20, kShotFrames = 2;
constexpr int kBodyFlap = 0x51F, kWingFlap = 0x1E;   // the cartridge's motions, always played together
constexpr double kTip = -(0x10000 - 0xE800) * 3.14159265358979323846 / 0x8000;

struct Bat {
    CharacterModel body, wings, look;   // look: both ones' pictures and materials
    CharClip bodyClip, wingClip;
    double scale = 1;
    V3 move{0, 0, 0};
};

std::vector<StillPrim> at(const Bat& b, size_t frame)
{
    const std::vector<Affine> body = worldOf(b.body, clipLocals(b.body, b.bodyClip, frame));
    std::vector<Affine> wings = worldOf(b.wings, clipLocals(b.wings, b.wingClip, frame));
    const double c = std::cos(kTip), s = std::sin(kTip);
    const Affine on{M3{{{1, 0, 0}, {0, c, -s}, {0, s, c}}}, body[1].m * V3{0, 1, -2} + body[1].t};
    for (Affine& w : wings) w = {on.m * w.m, on.m * w.t + on.t};
    std::vector<StillPrim> out = skinned(b.body, body);
    for (StillPrim& p : skinned(b.wings, wings)) {
        p.material += int(b.body.materials.size());
        out.push_back(std::move(p));
    }
    for (StillPrim& p : out)   // (skinned mirrors x; half a turn more is z mirrored)
        for (std::vector<V3>* list : {&p.p, &p.n})
            for (V3& v : *list) v[0] = -v[0], v[2] = -v[2];
    return out;
}

// between two frames of the beat (0 .. 1, round and round)
std::vector<StillPrim> pose(const Bat& b, double beat)
{
    const int n = std::min(b.bodyClip.frames, b.wingClip.frames) - 1;   // (the last frame is the first again)
    const double f = (beat - std::floor(beat)) * n;
    const int a = std::min(int(f), n - 1);
    std::vector<StillPrim> out = at(b, size_t(a));
    const std::vector<StillPrim> next = at(b, size_t(a + 1));
    const double t = f - a;
    for (size_t i = 0; i < out.size(); ++i)
        for (size_t k = 0; k < out[i].p.size(); ++k) {
            out[i].p[k] = (1 - t) * out[i].p[k] + t * next[i].p[k];
            const V3 nr = (1 - t) * out[i].n[k] + t * next[i].n[k];
            out[i].n[k] = (1.0 / std::max(length(nr), 1e-9)) * nr;
        }
    return out;
}

// the box of the corners within `half` of the middle: a bat's body without its wings
struct Box {
    V3 lo{1e30, 1e30, 1e30}, hi{-1e30, -1e30, -1e30};
    void add(const V3& v)
    {
        for (size_t c = 0; c < 3; ++c) lo[c] = std::min(lo[c], v[c]), hi[c] = std::max(hi[c], v[c]);
    }
    V3 middle() const { return 0.5 * (lo + hi); }
};

// HOTD1's own blood on a shot bat: its triangles in plain or pictured red, under the export's material name
bool isBlood(const H1Material& m)
{
    double r = 0, rest = 0;
    if (m.rgba.empty()) {
        r = m.rgb[0], rest = m.rgb[1] + m.rgb[2];
    } else {
        for (size_t i = 0; i + 3 < m.rgba.size(); i += 4)
            if (m.rgba[i + 3] > 127) r += m.rgba[i], rest += m.rgba[i + 1] + m.rgba[i + 2];
    }
    return r > 2.0 * rest && r > 0;
}
std::vector<StillPool> bloodOf(const H1Model& m)
{
    std::vector<StillPool> out(m.materials.size());
    for (const H1Triangle& t : m.tris) {
        if (!isBlood(m.materials[size_t(t.material)])) continue;
        StillPool& p = out[size_t(t.material)];
        p.material = m.materials[size_t(t.material)].name;
        for (int k = 0; k < 3; ++k) {
            p.p.push_back({t.p[k][0], t.p[k][1], t.p[k][2]});
            p.uv.push_back(t.uv[k][0]), p.uv.push_back(1.f - t.uv[k][1]);
        }
    }
    out.erase(std::remove_if(out.begin(), out.end(), [](const StillPool& p) { return p.p.empty(); }), out.end());
    return out;
}

bool load(CharacterBuilder& builder, const char* name, int motion, CharacterModel& model, CharClip& clip, std::string& err)
{
    const Body* body = builder.body(name);
    CharacterStats stats;
    if (!body) return err = std::string("the cartridge has no body ") + name, false;
    if (!builder.build(*body, model, stats, err)) return false;
    model = bakeMirrors(model);
    const std::optional<CharClip> beat = builder.motionClip(*body, motion);
    if (!beat || beat->frames < 2 || model.nodes.size() < 2) return err = std::string("the cartridge has no wing beat for ") + name, false;
    clip = *beat;
    return true;
}

} // namespace

std::vector<uint32_t> batModelIds()
{
    std::vector<uint32_t> ids;
    for (int i = 0; i < kWingFrames; ++i) ids.push_back(kWing + uint32_t(i));
    for (int i = 0; i < kShotFrames; ++i) ids.push_back(kShot + uint32_t(i));
    return ids;
}

std::string batGalleryEntry()
{
    std::string s = "\r\n[item]\r\nname = Devilon\r\ngroup = creature\r\n";
    for (int i = 0; i < 6; ++i) {   // (every third of the wing beat's 19 different frames: as HOTD1's own entry)
        char line[64];
        std::snprintf(line, sizeof line, "%s = models\\zabat_o%x.glb\r\n", i ? "step" : "file", unsigned(kWing) + unsigned(i) * 3);
        s += line;
    }
    return s;
}

double batBeat(int frame) { return double(frame) / (kWingFrames - 1); }   // (the last wing frame is the first again)

bool batParts(CharacterBuilder& builder, Hotd1Data& h1, const std::filesystem::path& member, std::string& ini, std::string& err)
{
    Bat b;
    if (!load(builder, "zabat", kBodyFlap, b.body, b.bodyClip, err) || !load(builder, "zabat_wing", kWingFlap, b.wings, b.wingClip, err))
        return false;
    b.look.images = b.body.images, b.look.materials = b.body.materials;
    for (CharMaterial m : b.wings.materials) {
        if (m.image >= 0) m.image += int(b.body.images.size());
        b.look.materials.push_back(std::move(m));
    }
    b.look.images.insert(b.look.images.end(), b.wings.images.begin(), b.wings.images.end());

    // as wide as HOTD1's bat at its widest, the body's middle on HOTD1's
    double theirs = 0, ours = 0;
    Box body1, body2;
    for (int i = 0; i < kWingFrames; ++i) {
        const H1Model* m = h1.model(kWing + uint32_t(i));
        if (!m) return err = "HOTD1's bat cannot be read", false;
        for (const H1Triangle& t : m->tris)
            for (const auto& p : t.p) {
                theirs = std::max(theirs, std::abs(double(p[0])));
                if (std::abs(p[0]) < 0.6f && i == 12) body1.add({p[0], p[1], p[2]});   // (12: the wings straight out)
            }
        for (const StillPrim& p : pose(b, batBeat(i)))
            for (const V3& v : p.p) {
                ours = std::max(ours, std::abs(v[0]));
                if (p.material < int(b.body.materials.size()) && i == 12) body2.add(v);
            }
    }
    if (ours <= 0) return err = "HOTD2's bat has no mesh", false;
    b.scale = theirs / ours;
    b.move = body1.middle() - b.scale * body2.middle();

    for (const uint32_t id : batModelIds()) {
        const bool shot = id >= kShot;
        const double beat = shot ? 0.25 * double(id - kShot) : batBeat(int(id - kWing));
        std::vector<StillPrim> prims = pose(b, beat);
        for (StillPrim& p : prims)
            for (V3& v : p.p) v = b.scale * v + b.move;
        std::vector<StillPool> blood;
        if (shot)
            if (const H1Model* m = h1.model(id)) blood = bloodOf(*m);
        char name[32], text[256];
        std::snprintf(name, sizeof name, "zabat_o%x", unsigned(id));
        if (!writeStill(b.look, prims, blood, name, member / "models" / (std::string(name) + ".glb"), err)) return false;
        std::snprintf(text, sizeof text,
                      "\r\n[model]\r\n; HOTD2's bat, body and wings at %.3f of the beat%s (x%.3f)\r\nid = %x\r\nfile = models\\%s.glb\r\n",
                      beat, blood.empty() ? "" : ", with HOTD1's blood", b.scale, unsigned(id), name);
        ini += text;
    }
    // the Gallery's own entry, under Creatures: the wing beat in steps as Motion's poses
    ini += batGalleryEntry();
    return true;
}

} // namespace hotd::hotd2
