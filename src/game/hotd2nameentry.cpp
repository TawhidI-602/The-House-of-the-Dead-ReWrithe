#include "game/hotd2nameentry.h"

#include "assets/assets.h"
#include "assets/mods.h"

#include <algorithm>
#include <cstdint>

namespace hotd::game {

namespace {

constexpr NamePlace at(float x, float y) { return {x * kPageUnitX, y * kPageUnitY}; }   // (HOTD2's units)

} // namespace

NamePlace namePageKey(int i)
{
    // Hod2.exe 0x481A1F: column i & 7, x = 0.5 a column from -1.9 (left page) or 0.4 (right page); y = 1.05 - 0.45 a row
    if (i == 31)   // forward: under -, beside player 1's place
        return at(-0.4f, -0.75f);
    const int slot = i == 32 ? 31 : i;
    const int col = slot & 7;
    const float x = col < 4 ? float(col) * 0.5f - 1.9f : float(col - 4) * 0.5f + 0.4f;
    return at(x, 1.05f - 0.45f * float(slot / 8));
}

NamePlace namePageSlot(int p, int s)
{
    return at((p == 0 ? -1.3f : 1.3f) + 0.3f * float(s), -1.2f);   // 0x481C60 / 0x481DB0
}

NamePlace namePageLine(int p, int s)
{
    // HOTD2's line: a unit quad 0.25 large at y -1.25, the line along its foot (0x481D6C)
    return {namePageSlot(p, s).x, -1.375f * kPageUnitY + 20.0f};
}

// HOTD2 counts from 60 with two digits at x -0.2 / 0.2 (0x481B11) and the last ten seconds at 0.0, on the book's dark fold. HOTD1's
// countdown is one black digit: it stands over H, on the empty top of the page, where it can be read
NamePlace namePageTimer() { return at(1.9f, 1.41f); }

namespace {
constexpr NamePlace atDepth(float x, float y, float z) { return {x * kPageUnitX * 5.0f / z, y * kPageUnitY * 5.0f / z}; }
} // namespace

NamePlace namePagePhoto(int p) { return p == 0 ? atDepth(-1.7f, -1.0f, 4.8f) : atDepth(0.8f, -1.0f, 4.81f); }
NamePlace namePageRank(int p) { return atDepth(p == 0 ? -0.95f : 1.6f, -0.8f, 4.85f); }

namespace {

bool packGives(uint32_t id)
{
    for (const ModPack& p : texturePacks().active())
        for (const ModPack::ModelRepl& m : p.modelRepls)
            if (m.id == id)
                return true;
    return false;
}

} // namespace

void hotd2nameentryAddModels(StageData& stage)
{
    const auto src = stage.models.find(0xADB);
    if (src == stage.models.end())
        return;
    auto add = [&](uint32_t id) {   // (a stand-in the pack's picture replaces; drawn only with one)
        if (stage.models.count(id))
            return;
        Model m = src->second;
        m.key = id;
        stage.models.emplace(id, std::move(m));
    };
    add(kNamePageModel);
    add(kNamePhotoModel), add(kNamePhotoModel + 1);
    for (int r = 0; r < kNamePlaces; ++r) add(kNamePlaceModel + uint32_t(r));
}

bool packNameModel(uint32_t id) { return packNameEntry() && packGives(id); }

bool packNameEntry()
{
    static uint64_t gen = ~0ull;
    static bool on = false;
    const TexturePacks& tp = texturePacks();
    if (tp.generation() != gen) {
        gen = tp.generation();
        on = false;
        for (const ModPack& p : tp.active()) {   // (the highest mod's letter A is the one drawn)
            const auto it = std::find_if(p.modelRepls.begin(), p.modelRepls.end(), [](const ModPack::ModelRepl& m) { return m.id == 0xADB; });
            if (it != p.modelRepls.end()) {
                on = it->nameEntryHotd2;
                break;
            }
        }
    }
    return on;
}

} // namespace hotd::game
