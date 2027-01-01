#include "game/held_weapon.h"

#include "assets/assets.h"

#include <array>
#include <set>

namespace hotd::game {

namespace {

struct Held {
    uint32_t first, last;   // the hand with the weapon: every frame of it
    uint32_t hand;          // the creature's other hand: what shares its pictures is hand
};
constexpr Held kHeld[] = {
    {0x1770, 0x17A0, 0x1765},   // the Burner: burn_kaen, its 16 flames, 16 on a hit, 16 going out; burn_atel
};

using Picture = std::array<uint16_t, 5>;
Picture pictureOf(const Vertex& v) { return {v.layer, v.rect[0], v.rect[1], v.rect[2], v.rect[3]}; }

// `m` without the triangles of these pictures; how many went
size_t without(Model& m, const std::set<Picture>& pictures)
{
    size_t gone = 0;
    for (Mesh& mesh : m.meshes) {
        std::vector<Vertex> left;
        std::vector<uint32_t> now(mesh.vertices.size() / 3, UINT32_MAX);
        for (size_t t = 0; t < now.size(); ++t) {
            const Vertex* v = &mesh.vertices[t * 3];
            if ((v->flags & kTextured) && pictures.count(pictureOf(*v))) { ++gone; continue; }
            now[t] = uint32_t(left.size() / 3);
            left.insert(left.end(), v, v + 3);
        }
        std::vector<Mesh::SortKey> keys;
        for (Mesh::SortKey k : mesh.sortKeys)
            if (k.tri < now.size() && now[k.tri] != UINT32_MAX) k.tri = now[k.tri], keys.push_back(k);
        mesh.vertices = std::move(left);
        mesh.sortKeys = std::move(keys);
        mesh.positions.clear();
    }
    return gone;
}

} // namespace

void heldWeaponAddModels(StageData& stage)
{
    for (const Held& h : kHeld) {
        std::set<Picture> pictures;
        if (const auto hand = stage.models.find(h.hand); hand != stage.models.end())
            for (const Mesh& mesh : hand->second.meshes)
                for (const Vertex& v : mesh.vertices)
                    if (v.flags & kTextured) pictures.insert(pictureOf(v));
        for (uint32_t id = h.first; id <= h.last; ++id) {
            const auto src = stage.models.find(id);
            if (src == stage.models.end() || stage.models.count(kHeldWeapon + id)) continue;
            Model m = src->second;
            m.key = kHeldWeapon + id;
            size_t all = 0;
            for (const Mesh& mesh : m.meshes) all += mesh.vertices.size() / 3;
            if (without(m, pictures) * 2 > all) {   // (the weapon shares the hand's picture page: better a hand too many)
                m = src->second;
                m.key = kHeldWeapon + id;
            }
            stage.models.emplace(m.key, std::move(m));
        }
    }
}

uint32_t heldWeaponOf(uint32_t id)
{
    for (const Held& h : kHeld)
        if (id >= h.first && id <= h.last) return kHeldWeapon + id;
    return id;
}

} // namespace hotd::game
