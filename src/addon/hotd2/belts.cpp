// HOTD2 add-on: the belts (belts.h).
#include "addon/hotd2/belts.h"

#include <cstdio>
#include <cstring>
#include <set>
#include <string>

namespace hotd::hotd2 {

namespace {

uint32_t le32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }

struct Reader {
    const MemView& v;
    bool ok = true;
    uint32_t u32(uint64_t a)
    {
        const uint8_t* p = v.at(a, 4);
        if (!p) return ok = false, 0;
        return le32(p);
    }
    int s16(uint64_t a)
    {
        const uint8_t* p = v.at(a, 2);
        if (!p) return ok = false, 0;
        return int16_t(uint16_t(p[0] | p[1] << 8));
    }
};

} // namespace

void beltPlace(const BeltPoint& v, const std::array<double, 3>* world, bool ownVertex, double (&place)[3], double (&normal)[3])
{
    const int joint = ownVertex ? v.ownJoint : v.joint;
    for (int a = 0; a < 3; ++a) {
        place[a] = double(ownVertex ? v.own[a] : v.place[a]) + world[joint][size_t(a)];
        normal[a] = ownVertex ? v.ownNormal[a] : v.normal[a];
    }
}

bool beltRowsAstray(const std::string& body) { return body == "b6boss2"; }

int beltJointCase(int type) { return type == 15 ? 1 : type == 37 || type == 74 || type == 82 ? 2 : type == 80 ? 3 : 0; }

std::vector<Belt> beltsOf(const Tables& tables, int type, const std::map<int, FilePart>& models)
{
    const ProgramTables& T = tables.program();
    const FlatView block = tables.block();
    BeltTables t{&block, T.beltTypes, T.bodyTypeCount, {}};
    t.joints = [&](int ty, uint32_t k, int (&joints)[5]) {
        for (int j = 0; j < 5; ++j) {
            const uint8_t* p = tables.programBytes(uint64_t(T.beltJoints[beltJointCase(ty)]) + 20 * k + 4 * size_t(j), 4);
            if (!p) return false;
            joints[j] = int(int32_t(le32(p)));
        }
        return true;
    };
    return beltsOf(t, type, models);
}

std::vector<Belt> beltsOf(const BeltTables& tables, int type, const std::map<int, FilePart>& models)
{
    std::vector<Belt> out;
    if (!tables.memory || type < 0 || type >= tables.types) return out;
    Reader r{*tables.memory};
    const uint32_t list = r.u32(tables.lists + 4ull * type);
    if (!r.v.valid(list)) return out;
    const uint32_t n = r.u32(list), rows = r.u32(list + 4);
    if (n == 0 || n > 32 || !r.v.valid(rows)) return out;
    for (uint32_t k = 0; k < n; ++k) {
        const uint32_t rec = r.u32(rows + 4 * k);
        if (!r.v.valid(rec)) continue;
        const uint32_t mid = r.u32(rec), refs = r.u32(rec + 4);
        if (!models.count(int(mid)) || !r.v.valid(refs)) continue;
        int joints[5];
        bool have = tables.joints(type, k, joints);
        for (int j = 0; have && j < 5; ++j) have = joints[j] >= 0 && joints[j] < 128;
        if (!have) continue;
        const uint32_t off2 = r.u32(refs + 12), size2 = r.u32(refs + 16);
        const int a = r.s16(refs + 20), b = r.s16(refs + 22);
        const int stride = 2 * a + 4 * b;
        if (a < 0 || b <= 0 || size2 > 0x10000) continue;
        struct Source {
            uint32_t count, places, map;
        } src[4];
        for (int q = 0; q < 4; ++q) src[q] = {r.u32(rec + 8 + 12 * q), r.u32(rec + 12 + 12 * q), r.u32(rec + 16 + 12 * q)};
        Belt belt;
        belt.model = int(mid), belt.number = int(k), belt.ownJoint = joints[4];
        for (uint32_t i = 0; i < size2 / uint32_t(stride); ++i) {
            uint64_t at = uint64_t(refs) + off2 + i * uint32_t(stride) + 2 * uint32_t(a);
            BeltCorner c;
            c.joint = joints[4];
            for (int q = 0; q < 4; ++q) {   // (a later source wins)
                if (!src[q].count || !r.v.valid(src[q].map)) continue;
                const uint8_t* m = r.v.at(uint64_t(src[q].map) + i, 1);
                if (!m || int8_t(*m) < 0) continue;
                const uint8_t* v = r.v.at(uint64_t(src[q].places) + 24ull * uint32_t(int8_t(*m)), 24);
                if (!v) continue;
                c.joint = joints[q], c.moved = true;
                std::memcpy(c.place.data(), v, 12);
                std::memcpy(c.normal.data(), v + 12, 12);
            }
            for (int guard = 0; guard < 64; ++guard, at += 4) {
                const uint32_t copy = r.u32(at);
                if (!r.ok || copy == 0xFFFFFFFFu) break;
                belt.corners[copy] = c;
            }
        }
        if (r.ok) out.push_back(std::move(belt));
        r.ok = true;
    }
    return out;
}

std::vector<BeltPiece> beltPieces(const std::function<const CartFiles::Pol*(const std::string& file)>& polOf,
                                  const std::vector<Belt>& belts, const std::map<int, FilePart>& models)
{
    std::vector<BeltPiece> out;
    std::set<std::set<std::string>> seen;
    for (const Belt& b : belts) {
        // (the Emperor has a second set of the leg belts on the same corners: his other look's; one is enough)
        std::set<std::string> ring;
        for (const auto& [at, c] : b.corners)
            if (c.moved) {
                char s[96];
                std::snprintf(s, sizeof s, "%d %.3f %.3f %.3f", c.joint, double(c.place[0]), double(c.place[1]), double(c.place[2]));
                ring.insert(s);
            }
        if (!seen.insert(std::move(ring)).second) continue;
        const FilePart& part = models.at(b.model);
        const CartFiles::Pol* pol = polOf(part.file);
        if (!pol || part.index < 0 || size_t(part.index) >= pol->entries.size()) continue;
        const PolEntry& e = pol->entries[size_t(part.index)];
        const std::optional<Model> m = parseModel(pol->data, e.root, e.end);
        if (!m) continue;
        const uint32_t base = e.root - e.start;
        for (const Chunk& c : m->chunks) {
            BeltPiece piece;
            piece.model = b.model, piece.file = part.file, piece.chunk = c;
            for (Strip& s : piece.chunk.strips) s.verts.clear(), s.at.clear();
            for (const Strip& s : c.strips) {
                Strip moved = s;
                std::vector<int> joint(moved.verts.size(), b.ownJoint);
                for (size_t i = 0; i < moved.verts.size(); ++i) {
                    const auto hit = b.corners.find(moved.at[i] + base);
                    if (hit == b.corners.end()) continue;
                    joint[i] = hit->second.joint;
                    if (hit->second.moved)
                        for (int k = 0; k < 3; ++k)
                            moved.verts[i].v[k] = hit->second.place[size_t(k)], moved.verts[i].v[3 + k] = hit->second.normal[size_t(k)];
                }
                for (const auto& tri : stripTriangles(moved)) {
                    std::array<BeltPoint, 3> t;
                    for (int k = 0; k < 3; ++k) {
                        const size_t i = size_t(tri[size_t(k)] - moved.verts.data());
                        BeltPoint& p = t[size_t(k)];
                        p.joint = joint[i];
                        p.ownJoint = b.ownJoint;
                        std::memcpy(p.own, s.verts[i].v, 12);
                        std::memcpy(p.ownNormal, s.verts[i].v + 3, 12);
                        std::memcpy(p.place, tri[size_t(k)]->v, 12);
                        std::memcpy(p.normal, tri[size_t(k)]->v + 3, 12);
                        std::memcpy(p.uv, tri[size_t(k)]->v + 6, 8);
                    }
                    piece.triangles.push_back(t);
                }
            }
            out.push_back(std::move(piece));
        }
    }
    return out;
}

} // namespace hotd::hotd2
