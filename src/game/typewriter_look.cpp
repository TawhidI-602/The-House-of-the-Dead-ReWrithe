// The typewriter's baked look: see typewriter_look.h
#include "game/typewriter_look.h"

#include "assets/mods.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <string>

namespace hotd::game {

namespace {
float hash3(int x, int y, int z)
{
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(z) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return float(h & 0xFFFFFF) / float(0x1000000);
}

// smooth value noise 0..1
float noise3(float x, float y, float z)
{
    const int xi = int(std::floor(x)), yi = int(std::floor(y)), zi = int(std::floor(z));
    const float fx = x - float(xi), fy = y - float(yi), fz = z - float(zi);
    auto s = [](float t) { return t * t * (3.0f - 2.0f * t); };
    const float u = s(fx), v = s(fy), w = s(fz);
    float r = 0.0f;
    for (int dz = 0; dz < 2; ++dz)
        for (int dy = 0; dy < 2; ++dy)
            for (int dx = 0; dx < 2; ++dx)
                r += hash3(xi + dx, yi + dy, zi + dz) * (dx ? u : 1 - u) * (dy ? v : 1 - v) * (dz ? w : 1 - w);
    return r;
}
} // namespace

std::vector<int> typewriterMottle(const std::vector<TwTri>& tris)
{
    const size_t n = tris.size();
    std::vector<int> tone(n, 0);
    if (!n)
        return tone;
    std::vector<std::array<float, 3>> c(n);
    float mid[3] = {0, 0, 0};
    for (size_t i = 0; i < n; ++i) {
        for (int d = 0; d < 3; ++d) {
            c[i][size_t(d)] = (tris[i].p[0][d] + tris[i].p[1][d] + tris[i].p[2][d]) / 3.0f;
            mid[d] += c[i][size_t(d)] / float(n);
        }
    }
    // cavity: faces standing in front of this one within R (the nook between keys, under the case's rim, behind the type bars)
    constexpr float R = 0.45f;
    std::vector<float> score(n);
    for (size_t i = 0; i < n; ++i) {
        float nn[3] = {tris[i].n[0], tris[i].n[1], tris[i].n[2]};
        // (the OBJ's winding is not reliable: face outward from the model's middle)
        if (nn[0] * (c[i][0] - mid[0]) + nn[1] * (c[i][1] - mid[1]) + nn[2] * (c[i][2] - mid[2]) < 0)
            for (float& f : nn) f = -f;
        float occ = 0.0f;
        for (size_t j = 0; j < n; ++j) {
            if (j == i)
                continue;
            const float d[3] = {c[j][0] - c[i][0], c[j][1] - c[i][1], c[j][2] - c[i][2]};
            const float dist = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            if (dist < 1e-4f || dist > R)
                continue;
            const float h = (d[0] * nn[0] + d[1] * nn[1] + d[2] * nn[2]) / dist;   // 1: straight in front, 0: beside
            if (h > 0.2f)
                occ += (1.0f - dist / R) * h;
        }
        const float cavity = std::min(occ / 2.5f, 1.0f);
        // low-frequency patches (two octaves) and a little per-face grain
        const float lf = 0.65f * noise3(c[i][0] * 1.6f, c[i][1] * 1.6f, c[i][2] * 1.6f) + 0.35f * noise3(c[i][0] * 4.1f + 7.0f, c[i][1] * 4.1f, c[i][2] * 4.1f);
        const float grain = hash3(int(i), 17, 91);
        score[i] = 0.45f * cavity + 0.40f * lf + 0.15f * grain;
    }
    // rank into the steps: the darkest 8 % -> 3, the next 17 % -> 2, the next 30 % -> 1
    std::vector<size_t> order(n);
    std::iota(order.begin(), order.end(), size_t(0));
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return score[a] > score[b]; });
    for (size_t r = 0; r < n; ++r) {
        const float q = float(r) / float(n);
        tone[order[r]] = q < 0.08f ? 3 : q < 0.25f ? 2 : q < 0.55f ? 1 : 0;
    }
    return tone;
}

} // namespace hotd::game

namespace hotd::game {

int typewriterGreyEntry(const hotd::StageData& stage, int set, int level, int spread, bool warm)
{
    if (set < 0 || set >= int(stage.textureSets.size()))
        return 0;
    const std::vector<uint16_t>& pal = stage.textureSets[size_t(set)].basePalette;
    int best = -1, bestScore = 1 << 20;
    for (int i = 24; i < 200 && i < int(pal.size()); ++i) {   // (the low entries 0-23 are animated by the game, the high ones are the world's)
        const int r = pal[size_t(i)] & 31, g = (pal[size_t(i)] >> 5) & 31, b = (pal[size_t(i)] >> 10) & 31;
        const int hi = std::max({r, g, b}), lo = std::min({r, g, b});
        if (hi - lo > spread || (warm && !(r >= g && g >= b && r >= b + 2)))
            continue;
        const int score = std::abs((r + g + b) * 10 / 3 - level * 10) * 4 + (hi - lo);
        if (score < bestScore)
            bestScore = score, best = i;
    }
    return best < 0 ? 0 : best;
}

} // namespace hotd::game

namespace hotd::game {

std::vector<int> typewriterSheen(const std::vector<TwTri>& tris)
{
    std::vector<int> band(tris.size(), 0);
    float mid[3] = {0, 0, 0};
    for (const TwTri& t : tris)
        for (int k = 0; k < 3; ++k)
            for (int d = 0; d < 3; ++d)
                mid[d] += t.p[k][d] / float(3 * tris.size());
    const float ll = std::sqrt(0.2f * 0.2f + 0.8f * 0.8f + 0.55f * 0.55f);
    const float key[3] = {-0.2f / ll, 0.8f / ll, -0.55f / ll};   // above and in front (the keys face -z)
    for (size_t i = 0; i < tris.size(); ++i) {
        const TwTri& t = tris[i];
        float n[3] = {t.n[0], t.n[1], t.n[2]};
        float c[3];
        for (int d = 0; d < 3; ++d)
            c[d] = (t.p[0][d] + t.p[1][d] + t.p[2][d]) / 3.0f - mid[d];
        if (n[0] * c[0] + n[1] * c[1] + n[2] * c[2] < 0)   // (the OBJ's winding is not reliable: outward from the middle)
            for (float& f : n) f = -f;
        const float s = n[0] * key[0] + n[1] * key[1] + n[2] * key[2];
        band[i] = s > 0.95f ? 2 : s > 0.85f ? 1 : 0;
    }
    return band;
}

} // namespace hotd::game

namespace hotd::game {

uint8_t typewriterIronLuma(const hotd::StageData& stage)
{
    // the game's dark worn-iron texture (a 64 x 64 sheet rectangle, named by a hash of its texels by `hotd --export-textures`)
    for (const hotd::TexEntry& e : hotd::listStageTextures(stage, false))
        if (e.id == "24db66e72d842f31")
            return e.lumaBase;
    return 0;
}

} // namespace hotd::game
