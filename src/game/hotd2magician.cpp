// HOTD2's Magician over HOTD1's: white afterimages and the red aura of his last move (game/hotd2magician.h). Draw only.
#include "game/hotd2magician.h"

#include "assets/assets.h"
#include "assets/mods.h"
#include "game/runtime.h"
#include "render/afterimage.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace hotd::game {

namespace {

constexpr uint32_t kImage = 0x1C20, kChest = 0x1C66;   // boss4_kage, boss4_mune
constexpr uint32_t kPattern = 0xC69C0;                 // {state, hit-point share} per step, -1 ends
constexpr float kImageApart = 3.0f;
constexpr float kAuraUp = 2.0f;                        // its middle over his chest's joint (his own middle is 2.5 under it)

// what the On packs give: his afterimages in HOTD2's look, the aura
void given(bool& images, bool& aura, bool& book)
{
    static uint64_t gen = ~0ull;
    static bool im = false, au = false, bk = false;
    const hotd::TexturePacks& tp = hotd::texturePacks();
    if (tp.generation() != gen) {
        gen = tp.generation();
        im = au = bk = false;
        bool seen = false;
        for (const ModPack& p : tp.active())
            for (const ModPack::ModelRepl& m : p.modelRepls) {
                if (m.id == kImage && !seen) seen = true, im = m.afterimageHotd2;   // (the highest mod's)
                au = au || m.id == kMagicianAuraModel;
                bk = bk || m.id == kBossPageModel;
            }
    }
    images = im, aura = au && im, book = bk && im;
}

int bookFrame_ = -1;   // (the last frame's)

void drawBook(std::vector<DrawModel>& out, int frame)
{
    // HOTD2 has the book at (-0.23, -0.07, -1), 0.03 its size, and the page ends at (-0.52, 0), 0.06; HOTD1's card is on the
    // right, its picture 208 x 280 of 496 x 384 about (376, 188): the same book mirrored about the screen's middle line to
    // there, at the card's height; four times as far and as large (past the near plane, before his worms)
    constexpr float kFar = 4.0f, kSize = 0.049f / 0.06f, kPageX = 0.063f, kBookX = kPageX + 0.29f * kSize, kBookY = -0.07f * kSize, kPageY = 0.008f;
    for (int i = 0; i < kBossLeaves; ++i) {
        const BossLeaf l = hotd2BossLeaf(i, frame);
        if (l.scale <= 0.0f) continue;
        const float a = float(l.angle) * 3.14159265f / 32768.0f, c = std::cos(a), s = std::sin(a), size = 0.03f * kSize * l.scale * kFar;
        const float deep = 1.0f + (l.over ? float(kBossLeaves - i) : float(i)) * 0.01f;
        DrawModel d{};
        d.model = i == 0 ? kBossCoverModel : i == kBossPage ? kBossPageModel : kBossLeafModel + uint32_t(hotd2BossLeafPose(l.angle));
        d.m[0] = c * size, d.m[2] = s * size, d.m[4] = size, d.m[6] = -s * size, d.m[8] = c * size;
        d.m[9] = (kBookX + (kPageX - kBookX) * l.coming) * kFar, d.m[10] = (kBookY + (kPageY - kBookY) * l.coming) * kFar, d.m[11] = deep * kFar;
        d.task = 0xF4000010u + uint32_t(i);
        out.push_back(d);
    }
}

} // namespace

BossLeaf hotd2BossLeaf(int leaf, int frame)
{
    BossLeaf l;
    if (leaf < kBossPage) {   // one begins every five frames, the cover the quickest
        const int turning = std::min(frame, kBossTurned - 1) - (leaf * 5 + 15) + 1;
        l.angle = std::max(turning > 0 ? -turning * (leaf == 0 ? 0x300 : 0x200) : 0, -0x8000);
        l.over = l.angle <= -0x4200;
    }
    const int after = frame - kBossTurned + 1;
    if (after <= 0) return l;
    if (leaf == kBossPage)
        l.coming = std::min(float(after) / 30.0f, 1.0f), l.scale = 1.0f + l.coming;
    else
        l.scale = std::max(1.0f - float(after) * 0.005f / 0.03f, 0.0f);
    return l;
}

int hotd2BossLeafPose(int angle)
{
    return std::clamp(int(std::lround(std::fabs(std::sin(float(angle) * 3.14159265f / 32768.0f)) * float(kBossLeafPoses))), 0, kBossLeafPoses);
}

float hotd2BossText(int frame) { return std::clamp(float(frame - kBossTurned) / 60.0f, 0.0f, 1.0f); }

int hotd2BossBookFrame(const Runtime&) { return bookFrame_; }

std::vector<int> hotd2ImagesBetween(int newer, int older, int most)
{
    std::vector<int> v;
    if (older - newer <= most)
        for (int a = newer + 1; a < older; ++a) v.push_back(a);
    return v;
}

void hotd2MagicianAddModels(StageData& stage)
{
    if (stage.models.count(kMagicianAuraModel)) return;
    auto src = stage.models.find(6);   // (the blood spray, as the blood pool's: any model of the stage would do)
    if (src == stage.models.end() || src->second.meshes.empty() || src->second.meshes[0].vertices.size() < 3) return;
    std::vector<uint32_t> ids{kMagicianAuraModel, kBossCoverModel, kBossPageModel};
    for (int k = 0; k <= kBossLeafPoses; ++k) ids.push_back(kBossLeafModel + uint32_t(k));
    Mesh mesh;
    mesh.textureSet = src->second.meshes[0].textureSet, mesh.variant = src->second.meshes[0].variant;
    mesh.vertices.assign(src->second.meshes[0].vertices.begin(), src->second.meshes[0].vertices.begin() + 3);
    for (Vertex& v : mesh.vertices) v.pos[0] = v.pos[1] = v.pos[2] = 0;   // (nothing to see)
    for (const uint32_t id : ids) {
        Model m;
        m.key = id;
        m.name = id == kMagicianAuraModel ? "hotd2_magician_aura" : "hotd2_boss_book";
        m.meshes.push_back(mesh);
        m.computeBounds();
        stage.models[id] = std::move(m);
    }
}

void hotd2MagicianFrame(Runtime& rt)
{
    bool images = false, aura = false, book = false;
    bookFrame_ = -1;
    given(images, aura, book);
    if (!images) return;
    auto& mem = rt.mem;
    // the veins HOTD1 draws over his four weak parts (body_part_draw_hook): HOTD2's body has its own, which crawl
    std::erase_if(rt.drawList, [](const DrawModel& d) { return hotd1MagicianVein(d.model); });
    // the Magician (his chest's draw), his afterimages
    size_t chest = ~size_t(0);
    std::vector<size_t> im;
    for (size_t i = 0; i < rt.drawList.size(); ++i) {
        const DrawModel& d = rt.drawList[i];
        if (d.shadow || d.task == 0) continue;
        if (d.model == kChest && mem.mapped(d.task + 0x330) && mem.u32(d.task) == A::F::magician_frame) chest = i;
        else if (d.model == kImage && mem.mapped(d.task + 0x2E0)) im.push_back(i);
    }
    bool last = false;
    if (chest != ~size_t(0)) {
        const uint32_t obj = rt.drawList[chest].task;
        const int state = mem.at<int16_t>(obj + 0x5C);
        if (book && state == 2 && mem.at<int16_t>(obj + 0x60) == 2)   // (his card: magician_descend)
            bookFrame_ = std::clamp(0xB4 - mem.at<int32_t>(obj + 0x2EC) - 1, 0, 0xB4);
        const uint32_t next = kPattern + 8 * (mem.u32(obj + 0x330) + 1);
        last = hotd2MagicianLast(state, mem.mapped(next) ? mem.at<int32_t>(next) : -1);
    } else if (im.empty()) {
        return;
    }
    const auto age = [&](size_t i) { return hotd1AfterimageAge(mem.at<int16_t>(rt.drawList[i].task + 0x2E0)); };
    std::sort(im.begin(), im.end(), [&](size_t a, size_t b) { return age(a) < age(b); });
    std::vector<DrawModel> add;
    if (bookFrame_ >= 0) drawBook(add, bookFrame_);
    for (size_t k = 0; k < im.size(); ++k) {
        DrawModel& d = rt.drawList[im[k]];
        d.imageAge = int8_t(std::clamp(age(im[k]), 0, 120));
        if (last) d.imagePhase = 2;
        if (k == 0) continue;
        const DrawModel& n = rt.drawList[im[k - 1]];   // the newer one
        const int a0 = n.imageAge, a1 = d.imageAge;
        // HOTD2's stand about 3 units apart (footage 26:01: 22 pixels, he is 200 high): no closer across the view (a flight
        // along it put one on the other, a plain white column)
        const float side = std::hypot(d.m[9] - n.m[9], d.m[10] - n.m[10]);
        const int most = int(hotd2ImagesBetween(a0, a1).size()), count = std::min(most, int(side / kImageApart + 0.5f) - 1);
        for (int q = 1; q <= count; ++q) {
            DrawModel c = d;   // (the older one's task: its fade goes on as long as this one's place is between the two)
            const float t = float(q) / float(count + 1);
            const int a = a0 + int(std::lround(t * float(a1 - a0)));
            for (int j = 0; j < 12; ++j) c.m[j] = n.m[j] + (d.m[j] - n.m[j]) * t;
            c.imageAge = int8_t(a);
            add.push_back(c);
        }
    }
    static const bool trace = std::getenv("HOTD_H2MAG_TRACE") != nullptr;
    if (trace && (!im.empty() || last))
        std::printf("h2mag %llu last %d images %zu between %zu aura %d\n", (unsigned long long)rt.frameCount, int(last), im.size(), add.size(),
                    int(aura && last && chest != ~size_t(0)));
    if (aura && last && chest != ~size_t(0)) {
        // upright, facing the camera (he always does): the camera-space up is the camera's image of the world's
        const float* cam = rt.camera;
        const DrawModel& ch = rt.drawList[chest];
        const float up[3] = {cam[3], cam[4], cam[5]};
        float r[3] = {up[1], -up[0], 0};
        const float rl = std::sqrt(r[0] * r[0] + r[1] * r[1]);
        if (rl > 1e-3f) {
            for (float& v : r) v /= rl;
            const float n[3] = {r[1] * up[2] - r[2] * up[1], r[2] * up[0] - r[0] * up[2], r[0] * up[1] - r[1] * up[0]};
            DrawModel a{};
            a.model = kMagicianAuraModel;
            for (int i = 0; i < 3; ++i) {
                a.m[i] = r[i], a.m[3 + i] = up[i], a.m[6 + i] = n[i];
                a.m[9 + i] = ch.m[9 + i] + kAuraUp * up[i];
            }
            a.task = 0xF4000001u;
            add.push_back(a);
        }
    }
    rt.drawList.insert(rt.drawList.end(), add.begin(), add.end());
}

} // namespace hotd::game
