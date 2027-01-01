// The HOTD2 Effects mod (game/hotd2fx.h, docs/modding/hotd2-effects.md). Draw only: nothing here writes the address
// space. HOTD2's timings from HOTD2RE by GitFist (MIT; its notes, not its code).
//
// Per frame (after the frame's logic, Runtime::frame):
//  1. The draw list's body parts (DrawModel::body / part) are grouped by body. A creature body (not a player, a person
//     or a boss) whose routine is a death or a corpse (game/ragdoll.h creatureDying, the Ragdoll mod's list) is
//     followed; while the game draws it, its models (and skins) are kept.
//  2. The first frame the game leaves a dying body out (HOTD1's corpse blinking, every other frame for 40 frames, or
//     its removal) starts its corpse: from then on it is drawn every frame (the kept models where the game drew none),
//     sinking and dissolving by hotd2fxCorpseLook, with a blood pool under it, until the corpse time ends.
//  3. A body the Ragdoll mod draws is left to the Ragdoll mod (its own fade).
#include "game/hotd2fx.h"
#include "game/body_blood.h"
#include "game/poolfloor.h"
#include "game/cosmods.h"
#include "game/draw_space.h"
#include "game/bodies_stay.h"
#include "game/ragdoll.h"
#include "game/runtime.h"

#include "assets/arcade_categories.h"
#include "assets/assets.h"
#include "assets/mods.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <map>
#include <vector>

namespace hotd::game {

namespace {

std::string valueOf(const std::map<std::string, std::string>& values, const char* k, const char* def)
{
    auto it = values.find(k);
    return it != values.end() ? it->second : std::string(def);
}

// a deterministic 0..1 from an integer (the pool's ragged edge, its turn): the same in every run
float hash01(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return float(x & 0xFFFFFF) / float(0x1000000);
}

// h2body: an On pack gives the pool's bubbles (then the pool plays HOTD2's own sequence, hotd2fxPoolLook)
bool foamGiven()
{
    static uint64_t gen = ~0ull;
    static bool foam = false;
    const hotd::TexturePacks& tp = hotd::texturePacks();
    if (tp.generation() != gen) {
        gen = tp.generation();
        foam = false;
        for (const ModPack& p : tp.active())
            for (const ModPack::ModelRepl& m : p.modelRepls) foam = foam || m.id == kPoolFoamModel;
    }
    return foam;
}

} // namespace

// a creature body whose corpse the mod draws: the enemies (not the players, the people, the bosses)
bool corpseType(int type)
{
    if (type < 0 || type >= 94)
        return false;
    static const int kBoss[] = {35, 36, 50, 55, 64, 69, 76};   // (as Big Head's: the Chariot, the Hangedman's fly-by ...)
    if (std::find(std::begin(kBoss), std::end(kBoss), type) != std::end(kBoss))
        return false;
    const Category c = CreatureCategories::ofType(type);
    return c != Category::Bosses && c != Category::Humans;
}

namespace {

} // namespace

Hotd2FxSettings& hotd2fxSettings()
{
    static Hotd2FxSettings s;
    return s;
}

void hotd2fxConfigure(bool on, const std::map<std::string, std::string>& values)
{
    Hotd2FxSettings s;
    s.on = on;
    s.sink = valueOf(values, "sink", "On") != "Off";
    s.fade = valueOf(values, "dissolve", "On") != "Off";
    s.corpseFrames = valueOf(values, "time", "HOTD2") == "Arcade" ? 40 : 120;
    s.pool = valueOf(values, "pool", "On") != "Off";
    const std::string size = valueOf(values, "poolsize", "Normal");
    s.poolRadius = size == "Small" ? 4.0f : size == "Large" ? 8.5f : 6.0f;
    s.bleed = valueOf(values, "bleed", "On") != "Off";
    s.fadeIn = valueOf(values, "fadein", "Off") == "On";
    hotd2fxSettings() = s;
}

CorpseLook hotd2fxCorpseLook(const Hotd2FxSettings& s, int64_t frame)
{
    CorpseLook l;
    if (frame < 0 || frame >= s.corpseFrames)
        return l;
    l.drawn = true;
    if (s.sink)
        l.sink = kSinkPerFrame * float(frame);
    // the dissolve over the last third (HOTD2's fading kinds: Enemy_SetupKind 2 / 3 / 9 / 0x12), reaching 255 on the
    // last frame drawn
    const int span = std::max(1, s.corpseFrames / 3), from = s.corpseFrames - span;
    if (s.fade && frame >= from)
        l.dissolve = uint8_t(std::clamp(int((frame - from + 1) * 255 / span), 0, 255));
    if (s.pool) {
        // the spread: fast at first, slowing (an ease-out over HOTD2's 58 frames)
        const float t = std::min(float(frame + 1), float(kPoolGrowFrames)) / float(kPoolGrowFrames);
        l.pool = s.poolRadius * (1.0f - (1.0f - t) * (1.0f - t));
    }
    return l;
}

PoolLook hotd2fxPoolLook(int64_t frame)
{
    PoolLook l;
    if (frame < 0 || frame >= kPoolSpread + kPoolHold + kPoolFade - 1)   // (its task ends on the 40th fade frame, undrawn)
        return l;
    l.drawn = true;
    constexpr float kQuarter = 1.57079633f;
    if (frame < kPoolSpread) {
        const float left = float(kPoolSpread - 1 - frame) / float(kPoolSpread) * kQuarter;
        l.size = std::cos(left);
        const float in = 2.0f * std::sin(left);
        l.foams = 4;
        l.foam[0] = {in, 2 * in, 0.5f, 0};
        l.foam[1] = {-in, 2 * in, 0.5f, 8};
        l.foam[2] = {in, -2 * in, 0.5f, 24};
        l.foam[3] = {-in, -2 * in, 0.5f, 16};
        return l;
    }
    l.foams = 1;
    l.foam[0] = {0, 0, 0.3f, 0};
    l.size = 1;
    if (frame >= kPoolSpread + kPoolHold) {
        const float k = float(frame - kPoolSpread - kPoolHold + 1) / float(kPoolFade);
        l.size = std::cos(k * kQuarter);
        l.alpha = 1.0f - k;
    }
    return l;
}

uint8_t hotd2fxPoolShadeLit(int bloodColor)
{
    return bloodColor == 1 ? 0x92 : bloodColor == 3 ? 0x78 : 0x66;
}

int64_t hotd2fxPoolFrame(int64_t sinceStart, int64_t sinceBody)
{
    constexpr int64_t whole = kPoolSpread + kPoolHold;
    if (sinceStart < whole) return sinceStart;
    return sinceBody < 0 ? whole - 1 : std::min(sinceStart, whole + sinceBody);
}

bool hotd2fxLies(float lowest, float highest, float floorY)
{
    return highest - floorY < kLyingHigh && lowest - floorY > -kLyingHigh;   // (not one that has fallen off, far under the floor)
}

int hotd2fxBurstFrame(const Hotd2FxSettings& s, int64_t frame, int k)
{
    if (!s.bleed || k < 0 || k >= kBleedBursts || frame >= s.corpseFrames)
        return -1;
    const int64_t f = frame - int64_t(k) * kBleedApart;
    return f >= 0 && f < kBurstFrames ? int(f) : -1;
}

uint8_t hotd2fxFadeIn(const Hotd2FxSettings& s, int64_t frame)
{
    if (!s.fadeIn || frame < 0 || frame >= kFadeInFrames)
        return 0;
    return uint8_t(std::clamp(int(255 - (frame + 1) * 255 / kFadeInFrames), 0, 255));
}

// ---- the blood pool's model ----

void hotd2fxAddModels(StageData& stage)
{
    if (stage.models.count(kBloodPoolModel))
        return;
    auto src = stage.models.find(6);   // akabushu00a: the blood spray's first frame (blood_burst_spawn's model 6)
    if (src == stage.models.end())
        return;
    const bool pc = stage.source == Source::PC;
    constexpr int kN = 24;   // the outline's points
    float ro[kN], ri[kN];
    for (int k = 0; k < kN; ++k) {
        ro[k] = 0.86f + 0.14f * hash01(0xB100u + uint32_t(k));   // the ragged outer edge (the spray's speckles)
        ri[k] = 0.55f + 0.10f * hash01(0xB200u + uint32_t(k));   // the solid middle's edge
    }
    Model m;
    m.key = kBloodPoolModel;
    m.name = "hotd2_blood_pool";
    for (const Mesh& sm : src->second.meshes) {
        const Vertex* proto = nullptr;
        for (const Vertex& v : sm.vertices)
            if (v.flags & kTextured) {
                proto = &v;
                break;
            }
        if (!proto)
            continue;
        Mesh mesh;
        mesh.textureSet = sm.textureSet;
        mesh.variant = sm.variant;
        Vertex base = *proto;
        base.normal[0] = 0, base.normal[1] = 1, base.normal[2] = 0;
        base.flags = uint16_t((base.flags & ~(kMirrorU | kMirrorV | kChecker)) | kDoubleSided | kInsideRect);   // (solid: no checker see-through)
        if (!pc)   // (arcade: sorted by its nearest corner, as the floor's decals)
            base.layer = uint16_t((base.layer & ~(kSortMask | kSortQuadFirst | kSortQuadSecond)) | (kSortMin << kSortShift));
        // the part of the texture the spray draws (its texture points' box: the PC's spray is a corner of a shared page)
        float u0 = 1e30f, v0 = 1e30f, u1 = -1e30f, v1 = -1e30f;
        for (const Vertex& v : sm.vertices)
            if ((v.flags & kTextured) && v.layer == proto->layer && std::equal(v.rect, v.rect + 4, proto->rect)) {
                u0 = std::min(u0, v.uv[0]), u1 = std::max(u1, v.uv[0]);
                v0 = std::min(v0, v.uv[1]), v1 = std::max(v1, v.uv[1]);
            }
        u0 = std::max(u0, 0.0f), v0 = std::max(v0, 0.0f);
        u1 = std::min(u1, float(base.rect[2])), v1 = std::min(v1, float(base.rect[3]));
        if (!(u1 > u0 + 1) || !(v1 > v0 + 1))
            u0 = 0, v0 = 0, u1 = float(base.rect[2]), v1 = float(base.rect[3]);
        const float w = u1 - u0, h = v1 - v0;
        // the solid middle: arcade untextured in the blood's palette entry (1023: Blood Color, Custom, Rainbow); PC: the
        // texture at its most common opaque texel (the blood page's own colour: B_<colour>.VMC and Rainbow's marks)
        Vertex mid = base;
        float mu = u0 + w * 0.5f, mv = v0 + h * 0.5f;
        if (!pc) {
            mid.flags = uint16_t(mid.flags & ~(kTextured | kTranslucent));
        } else if (sm.textureSet >= 0 && size_t(sm.textureSet) < stage.textureSets.size()) {
            const TextureSet& ts = stage.textureSets[size_t(sm.textureSet)];
            if (base.layer < ts.layers.size() && ts.width > 0) {
                const std::vector<uint8_t>& px = ts.layers[base.layer];
                std::map<uint32_t, std::pair<int, std::pair<int, int>>> count;   // colour -> count, a texel
                for (int y = int(v0); y < int(v1); ++y)
                    for (int x = int(u0); x < int(u1); ++x) {
                        const size_t at = (size_t(base.rect[1] + y) * size_t(ts.width) + size_t(base.rect[0] + x)) * 4;
                        if (at + 3 >= px.size() || px[at + 3] == 0)
                            continue;
                        // (only the strongly colored texels: the blood, not the page's other pictures around it)
                        const int hi = std::max({px[at], px[at + 1], px[at + 2]}), lo = std::min({px[at], px[at + 1], px[at + 2]});
                        if (hi < 40 || (hi - lo) * 10 < hi * 4)
                            continue;
                        const uint32_t c = uint32_t(px[at] >> 3) << 10 | uint32_t(px[at + 1] >> 3) << 5 | uint32_t(px[at + 2] >> 3);
                        auto& e = count[c];
                        if (e.first++ == 0) e.second = {x, y};
                    }
                int best = 0;
                for (const auto& [c, e] : count)
                    if (e.first > best) best = e.first, mu = float(e.second.first) + 0.5f, mv = float(e.second.second) + 0.5f;
            }
        }
        auto put = [&](const Vertex& proto2, float x, float z, float u, float v) {
            Vertex o = proto2;
            o.pos[0] = x, o.pos[1] = 0, o.pos[2] = z;
            o.uv[0] = u, o.uv[1] = v;
            mesh.vertices.push_back(o);
        };
        auto ringUv = [&](float x, float z, float& u, float& v) {   // the spray's picture across the whole pool
            u = u0 + std::clamp(w * (0.5f + 0.5f * x), 0.0f, w);
            v = v0 + std::clamp(h * (0.5f + 0.5f * z), 0.0f, h);
        };
        for (int k = 0; k < kN; ++k) {
            const int k2 = (k + 1) % kN;
            const float a0 = 6.2831853f * float(k) / kN, a1 = 6.2831853f * float(k2) / kN;
            const float c0 = std::cos(a0), s0 = std::sin(a0), c1 = std::cos(a1), s1 = std::sin(a1);
            // the middle (a fan), winding up (+y) seen from above
            put(mid, 0, 0, mu, mv);
            put(mid, ri[k2] * c1, ri[k2] * s1, mu, mv);
            put(mid, ri[k] * c0, ri[k] * s0, mu, mv);
            // the ragged ring: the spray's texture
            float u[4], v[4];
            const float p[4][2] = {{ri[k] * c0, ri[k] * s0}, {ri[k2] * c1, ri[k2] * s1}, {ro[k2] * c1, ro[k2] * s1}, {ro[k] * c0, ro[k] * s0}};
            for (int q = 0; q < 4; ++q) ringUv(p[q][0], p[q][1], u[q], v[q]);
            put(base, p[0][0], p[0][1], u[0], v[0]);
            put(base, p[2][0], p[2][1], u[2], v[2]);
            put(base, p[1][0], p[1][1], u[1], v[1]);
            put(base, p[0][0], p[0][1], u[0], v[0]);
            put(base, p[3][0], p[3][1], u[3], v[3]);
            put(base, p[2][0], p[2][1], u[2], v[2]);
        }
        m.meshes.push_back(std::move(mesh));
    }
    if (m.meshes.empty())
        return;
    m.computeBounds();
    // h2body: the bubbles' place: nothing to see until a pack's model takes it (as kMagicianAuraModel)
    Model foam;
    foam.key = kPoolFoamModel;
    foam.name = "hotd2_pool_foam";
    foam.meshes.push_back(m.meshes[0]);
    foam.meshes[0].vertices.resize(3);
    for (Vertex& v : foam.meshes[0].vertices) v.pos[0] = v.pos[1] = v.pos[2] = 0;
    foam.computeBounds();
    const float lo[3] = {-6, 0, -7}, hi[3] = {6, 2, 7};   // (the pack's model's room: not flat, so drawn as a solid thing over the pool)
    std::copy(lo, lo + 3, foam.boundsMin), std::copy(hi, hi + 3, foam.boundsMax);
    stage.models[kPoolFoamModel] = std::move(foam);
    stage.models[kBloodPoolModel] = std::move(m);
    stage.groundModels.insert(kBloodPoolModel), stage.groundModels.insert(kPoolFoamModel);   // P41
}

// ---- the frame pass ----

class Hotd2Fx {
public:
    void frame(Runtime& rt);
    void clear() { corpses_.clear(); born_.clear(); critters_.clear(); }

private:
    struct Corpse {
        uint32_t body = 0;
        int32_t serial = 0;
        uint32_t id = 0;              // its own number (the kept models' task / body once the slot is another's)
        int64_t start = -1;           // the frame its corpse began (-1: still in its death motion)
        bool gone = false;            // the game no longer has it (removed, the slot reused)
        int64_t drawnAt = -1;         // the last frame the game drew it
        int64_t poolStart = -1;       // h2play: the frame its pool began (it lay still)
        int lying = 0;                // h2play: frames in a row it has lain
        bool poolSet = false;
        bool poolSaid = false;        // (HOTD_HOTD2FX_TRACE: its pool's first frame said)
        int type = -1;                // its creature type when it began dying
        int8_t pack = -1;             // DrawModel::bloodPack of its bursts and pool
        float poolAt[3] = {};         // the pool's middle (world: x, the floor, z)
        float poolTurn = 0;
        float poolScale = 1;          // packlooks2: a small creature's share of a body's pool
        // P41 (game/poolfloor.h): the ground it lies on: none: no pool (nothing under the body); uneven: laid on `ground`; and what
        // the game draws itself under it (a lift, water): its draw and its place when the pool was laid; the pool goes with it
        bool poolNone = false;
        std::shared_ptr<GroundPatch> ground;
        std::vector<float> groundWas;  // ground's triangles when it was laid
        float groundY = 0, laidAt[3] = {}, laidY[2] = {};
        bool floorKnown = false;
        uint32_t propModel = 0, propTask = 0;
        float propWas[12] = {}, propNow[12] = {};
        // whose each of groundWas's triangles is (0: what the middle lies on, else besides[n - 1]) while they still lie together: a lift that
        // leaves parts the pool: what lies on it goes, the rest stays
        struct Beside { uint32_t model = 0, task = 0; float was[12] = {}; bool world = false; };
        std::vector<Beside> besides;
        std::vector<int> whose;
        float hue = -2.0f;            // h2body: Rainbow Blood's colour of the body (kept once it is gone): its pool's too
        std::vector<DrawModel> cache;  // the models of the last frame the game drew it
        std::vector<Runtime::SkinDraw> skins;
        StayHold hold;                 // Bodies Stay (game/bodies_stay.h)
        int64_t heldFrom = -1;         // ... and the frame it began (its bleeding goes by it, not again when it is let go)
    };
    std::vector<Corpse> corpses_;
    std::vector<Corpse> critters_;   // packlooks2: the pools of the creatures without a body (critterPools)
    static constexpr float kCritterLanded = 3.0f;   // (over the floor: it has come down)
    void layPool(Runtime& rt, Corpse& c, const float* cam, float radius);
    void critterPools(Runtime& rt, const float* cam, bool advance, int64_t now, const Hotd2FxSettings& s, bool foam);
    static bool propPlace(const Runtime& rt, const float* cam, uint32_t model, uint32_t task, float at[12]);
    void partPool(Runtime& rt, Corpse& c, const float* cam);
    void moveWithProp(Runtime& rt, Corpse& c, const float* cam, bool advance, bool drawn);
    struct Born { int32_t serial; int64_t first, last; };
    std::map<uint32_t, Born> born_;   // #9: each body's first frame drawn (its serial: a new creature in the slot)
    std::shared_ptr<DrawModel> burstLook_;   // #4: the last blood burst the game drew (a template for the bleeding)
    uint64_t lastFrame_ = 0;
    uint32_t nextId_ = 1;
    int chapter_ = -1;
    bool started_ = false;
};

namespace {

// the camera's world-to-camera rotation applied to a world vector (DrawModel::m's layout: the images of x, y, z)

// a camera-space matrix (DrawModel::m) into the world (the camera is rigid: its transpose) and back: the kept models
// follow the camera of the frame they are drawn in
void sinkModel(const float* cam, float sink, float* m)
{
    const float down[3] = {0, -sink, 0};
    float d[3];
    camDir(cam, down, d);
    for (int i = 0; i < 3; ++i)
        m[9 + i] += d[i];
}

// a pool (its model at radius r, flat on the floor, turned its own way) and, with HOTD2's sequence, its bubbles; the pool's draw back
DrawModel drawPool(Runtime& rt, const float* cam, const float at[3], float turn, float r, float unit, const PoolLook& seq, uint8_t dissolve, float hue, uint32_t task)
{
    DrawModel p{};
    p.model = kBloodPoolModel;
    const float cs = std::cos(turn), sn = std::sin(turn);
    const float ax[3] = {r * cs, 0, -r * sn}, ay[3] = {0, 1, 0}, az[3] = {r * sn, 0, r * cs};
    camDir(cam, ax, p.m);
    camDir(cam, ay, p.m + 3);
    camDir(cam, az, p.m + 6);
    camDir(cam, at, p.m + 9);
    for (int i = 0; i < 3; ++i) p.m[9 + i] += cam[9 + i];
    p.dissolve = dissolve;
    p.alpha = uint8_t(std::lround(255.0f * seq.alpha));
    p.blendAll = seq.drawn;
    p.bloodHue = hue;
    // a pool is darker than the spray (HOTD2's pool picture: a deep red): the arcade's fade level (the colour table
    // scaled) and ReWrithe's own for the PC models; the colour itself stays the blood's (Blood Color, Rainbow)
    p.fade = seq.drawn ? hotd2fxPoolShadeLit(rainbowBloodSettings().blood() ? -1 : rt.mem.at<uint8_t>(A::G::blood_color)) : kPoolShade, p.ownFade = seq.drawn ? kPoolShadePc : kPoolShade;
    p.task = task;
    rt.drawList.push_back(p);
    for (int k = 0; k < seq.foams; ++k) {   // h2body: its bubbles, in HOTD2's units at the pool's size, turned with it
        const PoolFoam& f = seq.foam[k];
        const float fs = f.scale * unit, fx = f.x * unit, fz = -f.z * unit;   // (HOTD2's space is HOTD1's mirror: z)
        DrawModel b{};
        b.model = kPoolFoamModel;
        const float bx[3] = {fs * cs, 0, -fs * sn}, by[3] = {0, fs, 0}, bz[3] = {fs * sn, 0, fs * cs};
        const float to[3] = {at[0] + fx * cs + fz * sn, at[1], at[2] - fx * sn + fz * cs};
        camDir(cam, bx, b.m);
        camDir(cam, by, b.m + 3);
        camDir(cam, bz, b.m + 6);
        camDir(cam, to, b.m + 9);
        for (int i = 0; i < 3; ++i) b.m[9 + i] += cam[9 + i];
        b.alpha = p.alpha;
        b.loopAhead = uint8_t(f.ahead);
        b.onPool = true;
        b.task = p.task;
        rt.drawList.push_back(b);
    }
    return p;
}

// testing: HOTD_POOL_VIEW=<file>, a line a frame "<frame> <pool frame> <pitch> <height> <x> <z> <turn> <loop frame>": HOTD2's pool drawn
// before the camera as if it stood <height> over the floor, looking down <pitch> radians (P39: a frame of HOTD2's footage again)
void drawPoolView(Runtime& rt, int64_t now, float radius)
{
    static const std::map<int64_t, std::array<float, 7>> views = [] {
        std::map<int64_t, std::array<float, 7>> v;
        const char* e = std::getenv("HOTD_POOL_VIEW");
        FILE* f = e ? std::fopen(e, "r") : nullptr;
        long long n = 0;
        std::array<float, 7> a{};
        while (f && std::fscanf(f, "%lld %f %f %f %f %f %f %f", &n, &a[0], &a[1], &a[2], &a[3], &a[4], &a[5], &a[6]) == 8) v[n] = a;
        if (f) std::fclose(f);
        return v;
    }();
    const auto it = views.find(now);
    if (it == views.end()) return;
    const auto& a = it->second;
    const float c = std::cos(a[1]), n = std::sin(a[1]);
    const float cam[12] = {1, 0, 0, 0, c, -n, 0, n, c, 0, 0, 0}, at[3] = {a[3], -a[2], a[4]};
    PoolLook seq = hotd2fxPoolLook(int64_t(a[0]));
    for (PoolFoam& f : seq.foam) f.ahead = int(((int64_t(a[6]) + f.ahead - now) % 30 + 30) % 30);
    drawPool(rt, cam, at, a[5], radius * seq.size, radius / kPoolOwnRadius, seq, 0, -1.0f, 0xF3800000u);
}

// P41: m (the images of x, y, z and the middle, world space) times the inverse of `was`: how what stood in `was` has moved
bool moved(const float was[12], const float now[12], float out[12])
{
    const float a = was[0], b = was[3], c = was[6], d = was[1], e = was[4], f = was[7], g = was[2], h = was[5], i = was[8];   // (rows)
    const float det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    if (std::fabs(det) < 1e-9f) return false;
    const float v[9] = {(e * i - f * h) / det, (c * h - b * i) / det, (b * f - c * e) / det, (f * g - d * i) / det, (a * i - c * g) / det,
                        (c * d - a * f) / det, (d * h - e * g) / det, (b * g - a * h) / det, (a * e - b * d) / det};   // (rows)
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 3; ++col) out[col * 3 + row] = now[row] * v[col] + now[3 + row] * v[3 + col] + now[6 + row] * v[6 + col];
    for (int row = 0; row < 3; ++row) out[9 + row] = now[9 + row] - (out[row] * was[9] + out[3 + row] * was[10] + out[6 + row] * was[11]);
    return true;
}
void through(const float m[12], const float p[3], float o[3])
{
    const float q[3] = {p[0], p[1], p[2]};
    for (int i = 0; i < 3; ++i) o[i] = m[i] * q[0] + m[3 + i] * q[1] + m[6 + i] * q[2] + m[9 + i];
}

} // namespace

// P41: where a pool begins: the world's ground under it
// packlooks2 (user 2026-12-24: "even if they are hotd1 then the blood pool should still apply"): the creatures that are
// not bodies (their own task draws them: the slugs, the Murrers, the bats, the rats, the insects, the frogs of the
// scenery) leave a pool too, where they die on the floor, smaller than a body's. Draw only
void Hotd2Fx::critterPools(Runtime& rt, const float* cam, bool advance, int64_t now, const Hotd2FxSettings& s, bool foam)
{
    using F = A::F;
    auto& mem = rt.mem;
    if (advance && s.pool) {
        const size_t n = rt.drawList.size();
        for (size_t i = 0; i < n; ++i) {
            const DrawModel& d = rt.drawList[i];
            const uint32_t t = d.task;
            if (d.body != 0 || d.shadow || d.background || !mem.mapped(t) || !mem.mapped(t + 0x60))
                continue;
            const uint32_t r = mem.u32(t);
            if (r == F::severed_part_fall || (r != F::kind141_slug_burst && !creatureDying(rt, t)))   // (the slug: not in that list)
                continue;
            const int32_t serial = int32_t(mem.u32(t + 8));
            if (std::any_of(critters_.begin(), critters_.end(), [&](const Corpse& c) { return c.body == t && c.serial == serial; }))
                continue;
            const float x = mem.f32(t + 0x20), y = mem.f32(t + 0x24), z = mem.f32(t + 0x28);
            // (a Murrer lies its type's height over the ground it fell on, molb_floor_y. On Chapter 1's bridge that is not the
            // chapter's floor but 12 over it, in both modes: measured from floor_y they never "came down" and left no pool)
            const bool molb = r == F::kind35_molb_fall || r == F::kind35_molb_dead_wait || r == F::kind39_molb_dying;
            if (r == F::kind35_molb_fall) continue;   // (still falling: kind35_molb_dead_wait is where it lies)
            const float floor = r == F::kind35_molb_dead_wait ? y - mem.f32(A::G::creature_floor_height + 4 * uint32_t(mem.at<uint16_t>(t + 0xCC)))
                                                              : mem.f32(A::G::floor_y);
            if (!(y - floor < kCritterLanded && y - floor > -10.0f))   // (still in the air: when it lands)
                continue;
            // the pool's size by the creature, as a share of a body's
            const float size = r == F::kind141_slug_burst || r == F::kind142_slug_fall ? 0.7f
                             : molb ? 0.5f
                             : r == F::kind175_rat_shot || r == F::prop083_kyochuu_fall ? 0.25f
                                                                                         : 0.35f;
            // one pool where several pieces of one creature come down together (a Murrer's segments)
            const float near = 0.5f * size * s.poolRadius;
            const bool joined = std::any_of(critters_.begin(), critters_.end(), [&](const Corpse& c) {
                return now - c.start < 30 && std::fabs(c.poolAt[0] - x) < near && std::fabs(c.poolAt[2] - z) < near;
            });
            Corpse c;
            c.body = t, c.serial = serial, c.id = nextId_++;
            c.start = c.poolStart = now;
            c.poolAt[0] = x, c.poolAt[1] = floor, c.poolAt[2] = z;
            c.poolTurn = 6.2831853f * hash01(c.id * 2654435761u);
            c.hue = creatureBloodHue(t);
            c.pack = !d.hotd1Look && bodyblood::packModel(d.model) ? 1 : 0;
            c.poolScale = size;
            c.poolNone = joined;
            if (!joined) {
                c.poolSet = true;
                layPool(rt, c, cam, s.poolRadius * size);
            }
            if (!joined && rt.log && std::getenv("HOTD_HOTD2FX_TRACE"))
                rt.log("hotd2fx: small pool " + std::to_string(c.id) + " share " + std::to_string(size) + " frame " + std::to_string(now));
            critters_.push_back(std::move(c));
        }
    }
    for (Corpse& c : critters_) {
        const CorpseLook look = hotd2fxCorpseLook(s, now - c.start);
        const PoolLook seq = foam ? hotd2fxPoolLook(hotd2fxPoolFrame(now - c.poolStart, now - c.start - s.corpseFrames)) : PoolLook{};
        const float r = c.poolScale * (seq.drawn ? s.poolRadius * seq.size : foam || !look.drawn ? 0.0f : look.pool);
        c.gone = !look.drawn && !seq.drawn && now - c.start > 600;   // (kept that long: a slot's one death is one pool)
        if (c.poolNone || r <= 0.01f)
            continue;
        if (!c.besides.empty()) partPool(rt, c, cam);
        if (c.propModel) moveWithProp(rt, c, cam, advance, false);
        const size_t from = rt.drawList.size();
        drawPool(rt, cam, c.poolAt, c.poolTurn, r, c.poolScale * s.poolRadius / kPoolOwnRadius, seq, seq.drawn ? uint8_t(0) : look.dissolve, c.hue,
                 0xF3900000u | c.id);
        for (size_t i = from; i < rt.drawList.size(); ++i) rt.drawList[i].bloodType = int16_t(c.type), rt.drawList[i].bloodPack = c.pack;
        if (c.ground) {
            for (size_t i = from; i < rt.drawList.size(); ++i) rt.drawList[i].ground = int16_t(rt.groundPatches.size());
            rt.groundPatches.push_back(c.ground);
        }
    }
    if (advance)
        critters_.erase(std::remove_if(critters_.begin(), critters_.end(), [](const Corpse& c) { return c.gone; }), critters_.end());
}

void Hotd2Fx::layPool(Runtime& rt, Corpse& c, const float* cam, float radius)
{
    const RagdollWalls* w = rt.ragdollWorld ? rt.ragdollWorld() : nullptr;
    static const bool off = std::getenv("HOTD_POOL_FLAT") != nullptr;   // testing: as before P41
    if (!w || off) return;
    // what the game draws itself, moved to this frame's place (its geometry is the last drawn frame's)
    std::vector<RagdollWalls::Prop> props = w->props;
    {
        for (RagdollWalls::Prop& p : props) {
            float at[12], m[12];
            if (!propPlace(rt, cam, p.model, p.task, at) || !moved(p.m, at, m)) continue;
            std::copy(at, at + 12, p.m);
            for (std::vector<float>* v : {&p.o.floors, &p.o.tris})
                for (size_t t = 0; t + 11 < v->size(); t += 12)
                    for (size_t k = 0; k < 9; k += 3) through(m, &(*v)[t + k], &(*v)[t + k]);
            for (int k = 0; k < 3; ++k) p.o.lo[k] += std::min(m[9 + k], 0.0f) - 2.0f, p.o.hi[k] += std::max(m[9 + k], 0.0f) + 2.0f;
        }
    }
    PoolGround g = poolGround(w, c.poolAt[0], c.poolAt[1], c.poolAt[2], radius * 10.0f / kPoolOwnRadius, radius, &props);
    if (!g.world) return;
    if (!g.found) {
        c.poolNone = true;
        return;
    }
    c.floorKnown = true, c.groundY = c.laidY[0] = g.y, c.laidY[1] = g.hi;
    if (!g.flat) {
        c.groundWas = g.tris;
        c.ground = std::make_shared<GroundPatch>(g);
    }
    if (!g.props.empty()) {
        c.groundWas = g.tris;
        std::map<int, int> number{{g.prop, 0}};
        for (const int t : g.whose) {
            const auto [it, fresh] = number.try_emplace(t, int(c.besides.size()) + 1);
            if (fresh) {
                Corpse::Beside b;
                b.world = t < 0;
                if (t >= 0) {
                    const RagdollWalls::Prop& p = props[size_t(t)];
                    b.model = p.model, b.task = p.task;
                    std::copy(p.m, p.m + 12, b.was);
                }
                c.besides.push_back(b);
            }
            c.whose.push_back(it->second);
        }
    }
    if (g.prop >= 0) {
        const RagdollWalls::Prop& p = props[size_t(g.prop)];
        c.propModel = p.model, c.propTask = p.task;
        std::copy(p.m, p.m + 12, c.propWas), std::copy(p.m, p.m + 12, c.propNow);
        std::copy(c.poolAt, c.poolAt + 3, c.laidAt);
    }
}

// the world place of what the game draws as (model, task) this frame; false: not drawn
bool Hotd2Fx::propPlace(const Runtime& rt, const float* cam, uint32_t model, uint32_t task, float at[12])
{
    for (const DrawModel& d : rt.drawList)
        if (d.model == model && d.task == task && d.body == 0 && !d.shadow) {
            std::copy(d.m, d.m + 12, at);
            matToWorld(cam, at);
            return true;
        }
    return false;
}

// the pool lies on several things and one of them has left: the triangles of its other side
void Hotd2Fx::partPool(Runtime& rt, Corpse& c, const float* cam)
{
    auto left = [&](uint32_t model, uint32_t task, const float* was) {
        float at[12], most = 0;
        if (!propPlace(rt, cam, model, task, at)) return true;
        for (int i = 0; i < 12; ++i) most = std::max(most, std::fabs(at[i] - was[i]));
        return most > 0.3f;
    };
    float at[12];
    const bool goes = c.propModel && propPlace(rt, cam, c.propModel, c.propTask, at) && left(c.propModel, c.propTask, c.propWas);
    bool any = false;
    for (size_t n = 0; n < c.besides.size(); ++n) {
        const Corpse::Beside& b = c.besides[n];
        if (std::find(c.whose.begin(), c.whose.end(), int(n) + 1) == c.whose.end() || !(goes || (!b.world && left(b.model, b.task, b.was)))) continue;
        size_t to = 0;
        for (size_t t = 0; t < c.whose.size(); ++t)
            if (c.whose[t] != int(n) + 1) {
                std::copy(c.groundWas.begin() + std::ptrdiff_t(t * 9), c.groundWas.begin() + std::ptrdiff_t(t * 9 + 9), c.groundWas.begin() + std::ptrdiff_t(to * 9));
                c.whose[to++] = c.whose[t];
            }
        c.whose.resize(to), c.groundWas.resize(to * 9);
        any = true;
    }
    if (!any) return;
    auto g = std::make_shared<GroundPatch>();
    g->tris = c.groundWas, g->y = c.laidY[0], g->hi = c.laidY[1];
    c.ground = g;
    c.propNow[0] = 1e9f;   // (moveWithProp: laid out anew where its floor is now)
}

void Hotd2Fx::moveWithProp(Runtime& rt, Corpse& c, const float* cam, bool advance, bool drawn)
{
    float at[12], m[12];
    if (!propPlace(rt, cam, c.propModel, c.propTask, at)) return;
    float most = 0;
    for (int i = 0; i < 12; ++i) most = std::max(most, std::fabs(at[i] - c.propNow[i]));
    if (most < 1e-4f) return;
    if (advance && !drawn && c.propNow[0] < 1e8f && moved(c.propNow, at, m)) {   // (a body the game no longer has, lying on it)
        auto carry = [&](float* q) {
            float p[3];
            through(m, q + 9, p);
            std::copy(p, p + 3, q + 9);
        };
        for (DrawModel& d : c.cache)
            if (!d.shadow) carry(d.m);
        for (Runtime::SkinDraw& sd : c.skins) carry(sd.a), carry(sd.b);
    }
    std::copy(at, at + 12, c.propNow);
    if (!moved(c.propWas, at, m)) return;
    through(m, c.laidAt, c.poolAt);
    const float mid[3] = {c.laidAt[0], c.laidY[0], c.laidAt[2]};
    float to[3];
    through(m, mid, to);
    c.groundY = to[1];
    if (c.ground) {
        auto g = std::make_shared<GroundPatch>();
        g->tris = c.groundWas;
        for (size_t t = 0; t + 2 < g->tris.size(); t += 3) through(m, &g->tris[t], &g->tris[t]);
        g->y = to[1], g->hi = c.laidY[1] + to[1] - c.laidY[0];
        c.ground = g;
    }
}

void Hotd2Fx::frame(Runtime& rt)
{
    const Hotd2FxSettings& s = hotd2fxSettings();
    auto& mem = rt.mem;
    const int chapter = mem.at<int8_t>(A::G::chapter);
    // a new game / chapter, or a seek back: start over. A netplay rollback's re-run of frames already stepped only draws
    bool advance = rt.frameCount > lastFrame_;
    if (!started_ || chapter != chapter_ || rt.frameCount + 600 < lastFrame_) {
        clear();
        chapter_ = chapter;
        started_ = advance = true;
    }
    if (advance)
        lastFrame_ = rt.frameCount;
    const int64_t now = int64_t(rt.frameCount);
    // the pool check (HOTD_HOTD2FX_TRACE, tools: each enemy the shots killed, and each pool's first frame, by body and
    // serial): every killed enemy should get a pool (the same predicate as the corpses': corpseType)
    static const bool trace = std::getenv("HOTD_HOTD2FX_TRACE") != nullptr;
    if (trace && advance && rt.log)
        for (uint32_t obj : rt.killedThisFrame)
            if (mem.mapped(obj + 0x100) && corpseType(mem.at<int16_t>(obj + 0xCC)) && !rt.ragdoll_has(obj)) {
                char b[96];
                std::snprintf(b, sizeof b, "hotd2fx: kill %X#%d type %d frame %lld", obj, int32_t(mem.u32(obj + 8)), int(mem.at<int16_t>(obj + 0xCC)), (long long)now);
                rt.log(b);
            }
    const float* cam = rt.camera;
    rt.groundPatches.clear();
    static const bool floorTrace = std::getenv("HOTD_POOL_FLOOR") != nullptr;
    if (floorTrace && rt.ragdollWorld && rt.ragdollWorld()) {   // (testing: each thing the game draws itself that a pool may lie on, once)
        static std::map<uint32_t, int> said;
        for (const RagdollWalls::Prop& p : rt.ragdollWorld()->props)
            if (said[p.model]++ == 0)
                std::printf("groundprop %llu model %X routine %X at %.1f %.1f %.1f size %.1f %.1f %.1f\n", (unsigned long long)rt.frameCount, p.model, rt.mem.mapped(p.task) ? rt.mem.u32(p.task) : 0u, p.m[9], p.m[10], p.m[11],
                            p.o.hi[0] - p.o.lo[0], p.o.hi[1] - p.o.lo[1], p.o.hi[2] - p.o.lo[2]);
    }
    const bool foam = foamGiven();
    if (foam) drawPoolView(rt, now, s.poolRadius);
    const size_t nList = rt.drawList.size(), nSkin = rt.skinDraws.size();
    for (size_t i = 0; i < nList; ++i)   // #4: the game's own burst draws, the bleeding's template
        if (rt.drawList[i].model >= 7 && rt.drawList[i].model <= 0x23 && !rt.drawList[i].shadow)
            burstLook_ = std::make_shared<DrawModel>(rt.drawList[i]);
    // 1. the bodies drawn this frame (their parts and their shadows)
    std::map<uint32_t, std::vector<size_t>> drawnBy;
    for (size_t i = 0; i < nList; ++i) {
        const DrawModel& d = rt.drawList[i];
        if (d.body != 0 && d.part != 0 && !d.background && d.body < 0xF0000000u)
            drawnBy[d.body].push_back(i);
    }
    auto find = [&](uint32_t body, int32_t serial) -> Corpse* {
        for (Corpse& c : corpses_)
            if (c.body == body && c.serial == serial && !c.gone) return &c;
        return nullptr;
    };
    for (const auto& [body, idx] : drawnBy) {
        if (!mem.mapped(body) || !mem.mapped(body + 0x100))
            continue;
        const int32_t serial = int32_t(mem.u32(body + 8));
        Corpse* c = find(body, serial);
        if (!c) {
            if (!advance || !corpseType(mem.at<int16_t>(body + 0xCC)) || !creatureDying(rt, body) || rt.ragdoll_has(body))
                continue;
            corpses_.push_back({});
            c = &corpses_.back();
            c->body = body, c->serial = serial, c->id = nextId_++;
            c->type = mem.at<int16_t>(body + 0xCC);
        }
        if (rt.ragdoll_has(body))   // (the Ragdoll mod switched on meanwhile: its body now)
            continue;
        c->drawnAt = now;
        c->hue = creatureBloodHue(body);
        if (!idx.empty()) c->pack = rt.drawList[idx.front()].hotd1Look ? 0 : -1;   // (a Mixed pack's HOTD1-look body)
        if (advance) {   // the models kept for the frames the game leaves it out
            c->cache.clear();
            for (size_t i : idx) {
                c->cache.push_back(rt.drawList[i]);
                matToWorld(cam, c->cache.back().m);   // (kept in the world: drawn with each later frame's camera)
                DrawModel& kd = c->cache.back();
                kd.keptType = int16_t(c->type);   // (h2play: for its rig when the game's body is gone)
                kd.bloodType = int16_t(c->type);
                if (kd.part != 0 && mem.mapped(kd.part + 0x38)) kd.keptJoint = int16_t(mem.u32(kd.part + 0x38));
            }
            c->skins.clear();
            for (size_t i = 0; i < nSkin; ++i)
                if (rt.skinDraws[i].body == body) {
                    c->skins.push_back(rt.skinDraws[i]);
                    matToWorld(cam, c->skins.back().a);
                    matToWorld(cam, c->skins.back().b);
                }
        }
    }
    // Bodies Stay on: a corpse begins to sink and dissolve only when its rule lets it go (the newest first: the oldest are
    // the ones too many)
    if (const StayRule* rule = bodiesStayRule(rt)) {
        size_t kept = 0;
        for (auto c = corpses_.rbegin(); c != corpses_.rend(); ++c) {
            if (c->start < 0 || c->cache.empty()) continue;
            const StayRule::Is is = rule->ask(c->hold, bodiesStaySettings().frames, advance);
            if (is == StayRule::Gone) c->cache.clear(), c->skins.clear();
            else if (is == StayRule::Fades || ++kept > size_t(StayRule::kMost)) c->hold.over = true;
            else if (advance) {
                if (c->heldFrom < 0) c->heldFrom = c->start;
                c->start = now;
            }
        }
        if (advance)
            corpses_.erase(std::remove_if(corpses_.begin(), corpses_.end(), [](const Corpse& c) { return c.start >= 0 && c.cache.empty(); }), corpses_.end());
    }
    // 2. the corpses: started at the first frame the game leaves a dying body out
    for (Corpse& c : corpses_) {
        const bool drawn = c.drawnAt == now && !c.gone;
        if (advance && !drawn) {
            if (c.start < 0) {
                c.start = now;
                if (trace && rt.log)   // (testing: each corpse's start)
                    rt.log("hotd2fx: corpse " + std::to_string(c.id) + " (type " + std::to_string(mem.mapped(c.body + 0xCC) ? mem.at<int16_t>(c.body + 0xCC) : -1) +
                           ") from frame " + std::to_string(now));
            }
            if (!c.gone && (!mem.mapped(c.body + 0x100) || int32_t(mem.u32(c.body + 8)) != c.serial || !creatureDying(rt, c.body)))
                c.gone = true;
        }
        if (c.cache.empty())
            continue;
        // its floor (its shadows') and where its parts are over it (the kept models: world space)
        float sum[3] = {}, floorY = mem.f32(A::G::floor_y), lowest = 1e30f, highest = -1e30f;
        int n = 0;
        bool shadowFloor = false;
        for (const DrawModel& d : c.cache) {
            if (d.shadow) {
                if (!shadowFloor) floorY = d.shadowFloor, shadowFloor = true;
                continue;
            }
            for (int k = 0; k < 3; ++k) sum[k] += d.m[9 + k];
            lowest = std::min(lowest, d.m[10]), highest = std::max(highest, d.m[10]);
            ++n;
        }
        if (n == 0)
            continue;
        const bool lies = hotd2fxLies(lowest, highest, floorY);
        if (advance && c.start < 0) c.lying = lies ? c.lying + 1 : 0;
        if (advance && c.poolStart < 0 && s.pool && lies && (c.start >= 0 || c.lying >= kLyingFrames)) {
            c.poolStart = now;
            // h2body: with HOTD2's own pool the body goes down as its pool begins, as HOTD2's (one state starts both), not with
            // HOTD1's blinking up to a second later: it lay on the bubbles until most of them were gone
            if (foam && c.start < 0) c.start = now;
        }
        if (!c.poolSet) {   // the pool's place: under the body's parts (their mean), on that floor; moved with a body still settling
            c.poolAt[0] = sum[0] / float(n), c.poolAt[1] = floorY, c.poolAt[2] = sum[2] / float(n);
            c.poolTurn = 6.2831853f * hash01(c.id * 2654435761u);
            if (foam && !c.gone && mem.mapped(c.body + 0x6C))   // (HOTD2's: turned as the body faces, Matrix::rotate_y's way round)
                c.poolTurn = -6.2831853f * float(mem.u32(c.body + 0x68) & 0xFFFF) / 65536.0f;
            c.poolSet = c.poolStart >= 0;
            if (c.poolSet) layPool(rt, c, cam, s.poolRadius);
            // testing: HOTD_POOL_FLOOR=1: each pool against the world's ground (how far off it lies)
            if (floorTrace && c.poolSet) {
                const PoolGround g = poolGround(rt.ragdollWorld ? rt.ragdollWorld() : nullptr, c.poolAt[0], c.poolAt[1], c.poolAt[2], s.poolRadius * 10.0f / kPoolOwnRadius, s.poolRadius);
                std::printf("poolfloor %llu id %u body %X type %d at %.2f %.2f %.2f world %d found %d flat %d ground %.2f lo %.2f hi %.2f share %.2f tris %zu\n", (unsigned long long)now, c.id,
                            c.body, c.type, c.poolAt[0], c.poolAt[1], c.poolAt[2], int(g.world), int(g.found), int(g.flat), g.y, g.lo, g.hi, g.share, g.tris.size() / 9);
                for (const int i : g.props) {
                    const RagdollWalls::Prop& p = rt.ragdollWorld()->props[size_t(i)];
                    float low = 0;
                    for (size_t t = 0; t + 11 < p.o.floors.size(); t += 12) low += 0.5f * std::fabs((p.o.floors[t + 3] - p.o.floors[t]) * (p.o.floors[t + 8] - p.o.floors[t + 2]) - (p.o.floors[t + 5] - p.o.floors[t + 2]) * (p.o.floors[t + 6] - p.o.floors[t]));
                    std::printf("poolprop %llu id %u model %X task %X routine %X size %.1f %.1f %.1f lying %.0f low %.2f%s\n", (unsigned long long)now, c.id, p.model, p.task, rt.mem.mapped(p.task) ? rt.mem.u32(p.task) : 0u,
                                p.o.hi[0] - p.o.lo[0], p.o.hi[1] - p.o.lo[1], p.o.hi[2] - p.o.lo[2], low, p.o.lo[1] - c.poolAt[1], i == g.prop ? " under the body" : "");
                }
            }
        }
        if (c.start < 0 && c.poolStart < 0)
            continue;
        CorpseLook look = hotd2fxCorpseLook(s, c.start < 0 ? 0 : now - c.start);   // (before its corpse time: whole, not sunk)
        const int64_t sinceBody = c.start < 0 ? -1 : now - c.start - s.corpseFrames;
        const PoolLook seq = foam && c.poolStart >= 0 ? hotd2fxPoolLook(hotd2fxPoolFrame(now - c.poolStart, sinceBody)) : PoolLook{};
        const bool onPool = c.poolStart >= 0;
        look.pool = seq.drawn ? s.poolRadius * seq.size : foam || c.poolStart < 0 || !look.drawn ? 0.0f : hotd2fxCorpseLook(s, std::min<int64_t>(now - c.poolStart, s.corpseFrames - 1)).pool;
        if (c.poolSet && !c.besides.empty()) partPool(rt, c, cam);
        if (c.poolSet && c.propModel) moveWithProp(rt, c, cam, advance, drawn);   // P41
        const float clipY = s.sink && c.start >= 0 && lies ? (c.poolSet && c.floorKnown ? std::min(c.groundY, floorY) : floorY) : -1e9f;
        const uint8_t shadowGone = c.poolStart < 0 ? 0 : uint8_t(std::min<int64_t>(255, (now - c.poolStart + 1) * 255 / kShadowFade));
        static const float poolTest = [] { const char* e = std::getenv("HOTD_HOTD2FX_POOL"); return e ? float(std::atof(e)) : 0.0f; }();
        if (poolTest > 0 && look.pool > 0)   // (testing: the pools that big, to find them in a picture)
            look.pool *= poolTest / s.poolRadius;
        const uint8_t dis = look.drawn ? look.dissolve : 255;
        const bool reused = c.gone && mem.mapped(c.body + 8) && int32_t(mem.u32(c.body + 8)) != c.serial;
        if (drawn) {   // the game's own draws of it: sunk / dissolved
            for (size_t i : drawnBy[c.body]) {
                DrawModel& d = rt.drawList[i];
                if (!d.shadow) sinkModel(cam, look.sink, d.m), d.clipY = clipY, d.onPool = onPool;
                d.dissolve = std::max({d.dissolve, dis, d.shadow ? shadowGone : uint8_t(0)});
            }
            for (size_t i = 0; i < nSkin; ++i)
                if (rt.skinDraws[i].body == c.body) {
                    Runtime::SkinDraw& sd = rt.skinDraws[i];
                    sinkModel(cam, look.sink, sd.a);
                    sinkModel(cam, look.sink, sd.b);
                    sd.clipY = clipY;
                    sd.dissolve = std::max(sd.dissolve, dis);
                }
        } else if (look.drawn) {   // left out by the game (its blinking, or removed): the kept models
            for (DrawModel d : c.cache) {
                matToCamera(cam, d.m);
                if (!d.shadow) sinkModel(cam, look.sink, d.m), d.clipY = clipY, d.onPool = onPool;
                if (d.part != 0) d.bloodHue = c.hue;   // (its slot may be another creature's by now)
                d.dissolve = std::max({d.dissolve, dis, d.shadow ? shadowGone : uint8_t(0)});
                d.stays = c.gone;
                if (reused) d.task = 0xF3000000u | c.id, d.body = 0xF3000000u | c.id;
                rt.drawList.push_back(d);
            }
            for (Runtime::SkinDraw sd : c.skins) {
                matToCamera(cam, sd.a);
                matToCamera(cam, sd.b);
                sinkModel(cam, look.sink, sd.a);
                sinkModel(cam, look.sink, sd.b);
                sd.clipY = clipY;
                sd.dissolve = std::max(sd.dissolve, dis);
                if (reused) sd.body = 0xF3000000u | c.id;
                rt.skinDraws.push_back(sd);
            }
        }
        // #4 bleeding: bursts of the game's own blood spray (models 7..0x23, one a frame, as blood_burst 0x44EF0 draws
        // them: camera-facing, at a part's camera-space place pulled 1 unit nearer, scaled by depth), each at another
        // part of the body (sunk with it)
        if (look.drawn && s.bleed && c.start >= 0) {
            std::vector<const DrawModel*> parts;
            for (const DrawModel& d : c.cache)
                if (!d.shadow) parts.push_back(&d);
            for (int k = 0; k < kBleedBursts && !parts.empty(); ++k) {
                const int f = hotd2fxBurstFrame(s, now - (c.heldFrom >= 0 ? c.heldFrom : c.start), k);
                if (f < 0) continue;
                const DrawModel& at = *parts[size_t(hash01(c.id * 31u + uint32_t(k)) * float(parts.size())) % parts.size()];
                const float w[3] = {at.m[9], at.m[10] - look.sink, at.m[11]};
                DrawModel b = burstLook_ ? *burstLook_ : DrawModel{};   // (the game's own last burst draw: its light, fade ...)
                b.model = 7u + uint32_t(f);
                b.body = b.part = b.bossPart = 0;
                b.bloodType = int16_t(c.type);
                b.bloodPack = c.pack;
                camDir(cam, w, b.m + 9);
                for (int i = 0; i < 3; ++i) b.m[9 + i] += cam[9 + i];
                const float z = std::fabs(b.m[11]), sc = z > 20.0f ? 1.0f : z / 26.6666f + 0.25f;   // (the depth, whatever the axis' sign)
                if (z > 1.0f) b.m[11] -= b.m[11] > 0 ? 1.0f : -1.0f;
                b.m[0] = b.m[4] = b.m[8] = sc;
                b.dissolve = dis;
                b.task = 0xF3400000u | (c.id << 3) | uint32_t(k);
                rt.drawList.push_back(b);
            }
        }
        if ((look.drawn || seq.drawn) && look.pool > 0.01f && !c.poolNone) {   // the pool: flat on the floor, turned its own way, growing
            const float unit = s.poolRadius / kPoolOwnRadius;   // its bubbles: HOTD2's units at the pool's size
            const size_t from = rt.drawList.size();
            const DrawModel p = drawPool(rt, cam, c.poolAt, c.poolTurn, look.pool, unit, seq, seq.drawn ? uint8_t(0) : dis, c.hue, 0xF3800000u | c.id);
            for (size_t i = from; i < rt.drawList.size(); ++i) rt.drawList[i].bloodType = int16_t(c.type), rt.drawList[i].bloodPack = c.pack;
            if (c.ground) {   // P41: uneven ground: laid on it
                for (size_t i = from; i < rt.drawList.size(); ++i) rt.drawList[i].ground = int16_t(rt.groundPatches.size());
                rt.groundPatches.push_back(c.ground);
            }
            static const bool traceAll = trace && std::atoi(std::getenv("HOTD_HOTD2FX_TRACE")) >= 2;
            if (traceAll && advance)   // (testing: each pool drawn, in the camera's space, and the body over its floor)
                std::printf("pool %llu id %u at %.1f %.1f %.1f r %.2f start %lld corpse %lld body %.2f..%.2f\n", (unsigned long long)now, c.id, p.m[9],
                            p.m[10], p.m[11], look.pool, (long long)c.poolStart, (long long)c.start, lowest - floorY, highest - floorY);
            if (trace && advance && !c.poolSaid && rt.log) {
                c.poolSaid = true;
                char b[96];
                std::snprintf(b, sizeof b, "hotd2fx: pool %X#%d type %d frame %lld", c.body, c.serial, c.type, (long long)now);
                rt.log(b);
            }
        }
    }
    critterPools(rt, cam, advance, now, s, foam);
    // #9 fade-in: a living creature body's first 20 frames drawn (a dying one keeps whatever it had)
    if (s.fadeIn) {
        for (const auto& [body, idx] : drawnBy) {
            if (!mem.mapped(body + 0x100) || !corpseType(mem.at<int16_t>(body + 0xCC)))
                continue;
            const int32_t serial = int32_t(mem.u32(body + 8));
            auto it = born_.find(body);
            if (it == born_.end() || it->second.serial != serial) {
                if (!advance) continue;
                it = born_.insert_or_assign(body, Born{serial, now, now}).first;
            }
            if (advance) it->second.last = now;
            if (creatureDying(rt, body)) continue;
            const uint8_t dis = hotd2fxFadeIn(s, now - it->second.first);
            if (dis == 0) continue;
            for (size_t i : idx) rt.drawList[i].dissolve = std::max(rt.drawList[i].dissolve, dis);
            for (size_t i = 0; i < nSkin; ++i)
                if (rt.skinDraws[i].body == body) rt.skinDraws[i].dissolve = std::max(rt.skinDraws[i].dissolve, dis);
        }
        if (advance)
            for (auto it = born_.begin(); it != born_.end();)
                it = now - it->second.last > 600 ? born_.erase(it) : std::next(it);
    }
    // 3. the corpses whose time is over (and the ones never begun whose body is gone)
    if (advance)
        corpses_.erase(std::remove_if(corpses_.begin(), corpses_.end(),
                                      [&](const Corpse& c) {
                                          if (c.start < 0) return false;
                                          if (foam && c.poolStart >= 0 && hotd2fxPoolLook(hotd2fxPoolFrame(now - c.poolStart, now - c.start - s.corpseFrames)).drawn)
                                              return false;   // (h2body: HOTD2's pool outlives the body)
                                          return !hotd2fxCorpseLook(s, now - c.start).drawn &&
                                                 (c.gone || now - c.start > 600);
                                      }),
                       corpses_.end());
}

void hotd2fxFrame(Runtime& rt)
{
    if (!hotd2fxSettings().on) {
        if (rt.hotd2fx) rt.hotd2fx.reset(), rt.groundPatches.clear();
        rt.killedThisFrame.clear();
        return;
    }
    if (rt.drawList.empty() && !rt.hotd2fx) {
        rt.killedThisFrame.clear();
        return;
    }
    if (!rt.hotd2fx)
        rt.hotd2fx = std::make_shared<Hotd2Fx>();
    rt.hotd2fx->frame(rt);
    rt.killedThisFrame.clear();
}

} // namespace hotd::game
