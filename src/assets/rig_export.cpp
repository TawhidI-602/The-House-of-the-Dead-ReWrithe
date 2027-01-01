// Rig swaps, step 2 (rigswap, 2026-12-19): the game's skeleton of a family as a glTF with its motions as clips, for
// --export-all (docs/rigged_characters.md "The game-ready template" and "Custom animations"). Made from the player's own
// files at run time (the motions are the game's): never shipped.
#include "assets/rig.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace hotd::rig {

namespace {

// creature space -> glTF (right-handed, y up, +z the front): the standing body's axes laid on the rig's game space
// (creatureToRig), then x mirrored (the handedness). M is orthogonal: vectors M v, rotations M R M^T
V3 toGltf(const V3& v, const M3& M)
{
    return {M[0] * v[0] + M[1] * v[1] + M[2] * v[2], M[3] * v[0] + M[4] * v[1] + M[5] * v[2], M[6] * v[0] + M[7] * v[1] + M[8] * v[2]};
}
M3 toGltf(const float r[9], const M3& M)
{
    M3 t{}, o{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k) t[size_t(i * 3 + j)] += M[size_t(i * 3 + k)] * r[k * 3 + j];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k) o[size_t(i * 3 + j)] += t[size_t(i * 3 + k)] * M[size_t(j * 3 + k)];
    return o;
}
std::array<float, 4> quat(const M3& m)
{
    std::array<float, 4> q;
    const float tr = m[0] + m[4] + m[8];
    if (tr > 0) {
        const float s = std::sqrt(tr + 1.0f) * 2;
        q = {(m[7] - m[5]) / s, (m[2] - m[6]) / s, (m[3] - m[1]) / s, 0.25f * s};
    } else if (m[0] > m[4] && m[0] > m[8]) {
        const float s = std::sqrt(1.0f + m[0] - m[4] - m[8]) * 2;
        q = {0.25f * s, (m[1] + m[3]) / s, (m[2] + m[6]) / s, (m[7] - m[5]) / s};
    } else if (m[4] > m[8]) {
        const float s = std::sqrt(1.0f + m[4] - m[0] - m[8]) * 2;
        q = {(m[1] + m[3]) / s, 0.25f * s, (m[5] + m[7]) / s, (m[2] - m[6]) / s};
    } else {
        const float s = std::sqrt(1.0f + m[8] - m[0] - m[4]) * 2;
        q = {(m[2] + m[6]) / s, (m[5] + m[7]) / s, 0.25f * s, (m[3] - m[1]) / s};
    }
    const float n = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    for (float& v : q) v /= n > 0 ? n : 1;
    return q;
}

} // namespace

std::string gameNodeName(const GameRig& g, int node)
{
    if (node == 0) return "root";
    const int r = node >= 0 && size_t(node) < g.roleOfNode.size() ? g.roleOfNode[size_t(node)] : kNoRole;
    return r != kNoRole ? roleName(r) : "node" + std::to_string(node);
}

bool writeSkeletonGltf(const std::string& file, const CreatureAnimations& anim, int type, const GameRig& game,
                       const std::vector<ExportClip>& motions, std::string& err)
{
    if (type < 0 || type >= anim.typeCount() || anim.skeleton(type).nodes.empty()) { err = "no skeleton for type " + std::to_string(type); return false; }
    const Skeleton& sk = anim.skeleton(type);
    const size_t n = sk.nodes.size();
    M3 M = creatureToRig(game);
    M[0] = -M[0], M[1] = -M[1], M[2] = -M[2];   // (x mirrored: left-handed -> glTF)
    // the standing pose as each node's rest (its local turn and place from its parent)
    std::vector<Xform> standX(n);
    for (size_t i = 0; i < n; ++i) {
        std::copy(game.standRot[i].begin(), game.standRot[i].end(), standX[i].rot);
        std::copy(game.standPos[i].begin(), game.standPos[i].end(), standX[i].pos);
    }
    std::vector<uint8_t> buf;
    auto put = [&](const void* d, size_t len) {
        const size_t off = buf.size();
        const uint8_t* p = static_cast<const uint8_t*>(d);
        buf.insert(buf.end(), p, p + len);
        while (buf.size() % 4) buf.push_back(0);
        return off;
    };
    std::string views, accessors;
    int nv = 0, na = 0;
    auto accessor = [&](size_t off, size_t len, int ct, size_t count, const char* type2, const std::string& extra = "") {
        views += std::string(nv ? "," : "") + "{\"buffer\":0,\"byteOffset\":" + std::to_string(off) + ",\"byteLength\":" + std::to_string(len) + "}";
        accessors += std::string(na ? "," : "") + "{\"bufferView\":" + std::to_string(nv) + ",\"componentType\":" + std::to_string(ct) +
                     ",\"count\":" + std::to_string(count) + ",\"type\":\"" + type2 + "\"" + extra + "}";
        ++nv;
        return na++;
    };
    // the rest pose (every angle 0): the node offsets in glTF space
    std::vector<V3> restG(n);
    for (size_t i = 0; i < n; ++i) restG[i] = toGltf(game.standPos[i], M);
    // a small triangle a node (so the importer makes an armature; skin your model to the bones, not to this)
    std::vector<float> pos;
    std::vector<uint16_t> jnt;
    std::vector<float> wgt;
    for (size_t i = 0; i < n; ++i) {
        const V3& p = restG[i];
        const float tri[3][3] = {{p[0], p[1], p[2]}, {p[0] + 0.2f, p[1], p[2]}, {p[0], p[1] + 0.2f, p[2]}};
        for (const auto& c : tri) {
            pos.insert(pos.end(), c, c + 3);
            jnt.insert(jnt.end(), {uint16_t(i), 0, 0, 0});
            wgt.insert(wgt.end(), {1, 0, 0, 0});
        }
    }
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    for (size_t i = 0; i < pos.size(); i += 3)
        for (int q = 0; q < 3; ++q) lo[q] = std::min(lo[q], pos[i + size_t(q)]), hi[q] = std::max(hi[q], pos[i + size_t(q)]);
    char mm[200];
    std::snprintf(mm, sizeof mm, ",\"min\":[%g,%g,%g],\"max\":[%g,%g,%g]", lo[0], lo[1], lo[2], hi[0], hi[1], hi[2]);
    const size_t nverts = pos.size() / 3;
    const int aPos = accessor(put(pos.data(), pos.size() * 4), pos.size() * 4, 5126, nverts, "VEC3", mm);
    const int aJnt = accessor(put(jnt.data(), jnt.size() * 2), jnt.size() * 2, 5123, nverts, "VEC4");
    const int aWgt = accessor(put(wgt.data(), wgt.size() * 4), wgt.size() * 4, 5126, nverts, "VEC4");
    std::vector<float> ibm(n * 16, 0);
    for (size_t i = 0; i < n; ++i) {
        float* q = &ibm[i * 16];
        q[0] = q[5] = q[10] = q[15] = 1;
        for (int c = 0; c < 3; ++c) q[12 + c] = -restG[i][size_t(c)];
    }
    const int aIbm = accessor(put(ibm.data(), ibm.size() * 4), ibm.size() * 4, 5126, n, "MAT4");
    // the clips: per frame (60 a second, the game's rate) each node's local rotation, the root's place too
    std::string anims;
    int nAnims = 0;
    std::vector<Xform> pose;
    for (const ExportClip& c : motions) {
        const int frames = c.frames;
        if (c.motion < 0 || c.motion >= anim.motionCount() || frames <= 0 || anim.motionJoints(c.motion) != sk.joints) continue;
        std::vector<float> times = std::vector<float>(size_t(frames));
        for (int f = 0; f < frames; ++f) times[size_t(f)] = float(f) / 60.0f;
        char tm[96];
        std::snprintf(tm, sizeof tm, ",\"min\":[0],\"max\":[%g]", double(times.back()));
        const int aTime = accessor(put(times.data(), times.size() * 4), times.size() * 4, 5126, times.size(), "SCALAR", tm);
        std::vector<std::vector<float>> rot(n), tr;
        tr.resize(1);
        for (int f = 1; f <= frames; ++f) {
            anim.pose(type, c.motion, f, pose);
            if (pose.size() != n) break;
            for (size_t i = 0; i < n; ++i) {
                const int p = sk.nodes[i].parent;
                const Xform local = p >= 0 ? inverse(pose[size_t(p)]) * pose[i] : pose[i];
                const std::array<float, 4> q = quat(toGltf(local.rot, M));
                rot[i].insert(rot[i].end(), q.begin(), q.end());
                if (i == 0) {
                    const V3 t = toGltf(V3{local.pos[0], local.pos[1], local.pos[2]}, M);
                    tr[0].insert(tr[0].end(), t.begin(), t.end());
                }
            }
        }
        std::string samplers, channels;
        int ns = 0;
        for (size_t i = 0; i < n; ++i) {
            if (rot[i].size() != size_t(frames) * 4) continue;
            const int a = accessor(put(rot[i].data(), rot[i].size() * 4), rot[i].size() * 4, 5126, size_t(frames), "VEC4");
            samplers += std::string(ns ? "," : "") + "{\"input\":" + std::to_string(aTime) + ",\"output\":" + std::to_string(a) + "}";
            channels += std::string(ns ? "," : "") + "{\"sampler\":" + std::to_string(ns) + ",\"target\":{\"node\":" + std::to_string(i) + ",\"path\":\"rotation\"}}";
            ++ns;
        }
        if (tr[0].size() == size_t(frames) * 3) {
            const int a = accessor(put(tr[0].data(), tr[0].size() * 4), tr[0].size() * 4, 5126, size_t(frames), "VEC3");
            samplers += std::string(ns ? "," : "") + "{\"input\":" + std::to_string(aTime) + ",\"output\":" + std::to_string(a) + "}";
            channels += std::string(ns ? "," : "") + "{\"sampler\":" + std::to_string(ns) + ",\"target\":{\"node\":0,\"path\":\"translation\"}}";
            ++ns;
        }
        if (!ns) continue;
        anims += std::string(nAnims++ ? "," : "") + "{\"name\":\"" + c.name + "\",\"samplers\":[" + samplers + "],\"channels\":[" + channels + "]}";
    }
    // the nodes: the skeleton (standard names), then the marker mesh
    std::string nodes;
    for (size_t i = 0; i < n; ++i) {
        const int p = sk.nodes[i].parent;
        const Xform local = p >= 0 ? inverse(standX[size_t(p)]) * standX[i] : standX[i];
        const V3 t = toGltf(V3{local.pos[0], local.pos[1], local.pos[2]}, M);
        const std::array<float, 4> q = quat(toGltf(local.rot, M));
        std::string kids;
        for (size_t k = 0; k < n; ++k)
            if (sk.nodes[k].parent == int(i)) kids += std::string(kids.empty() ? "" : ",") + std::to_string(k);
        char tt[256];
        std::snprintf(tt, sizeof tt, "[%g,%g,%g],\"rotation\":[%g,%g,%g,%g]", double(t[0]), double(t[1]), double(t[2]), double(q[0]),
                      double(q[1]), double(q[2]), double(q[3]));
        nodes += std::string(i ? "," : "") + "{\"name\":\"" + gameNodeName(game, int(i)) + "\",\"translation\":" + tt +
                 (kids.empty() ? "" : ",\"children\":[" + kids + "]") + "}";
    }
    nodes += ",{\"name\":\"bone_markers\",\"mesh\":0,\"skin\":0}";
    std::string joints;
    for (size_t i = 0; i < n; ++i) joints += std::string(i ? "," : "") + std::to_string(i);
    namespace fs = std::filesystem;
    const std::string bin = fs::path(file).stem().string() + ".bin";
    const std::string json = "{\"asset\":{\"version\":\"2.0\",\"generator\":\"HOTD ReWrithe --export-all (the game's skeleton, type " +
                             std::to_string(type) + ")\"},\"scene\":0,\"scenes\":[{\"nodes\":[0," + std::to_string(n) + "]}],\"nodes\":[" + nodes +
                             "],\"meshes\":[{\"name\":\"bone_markers\",\"primitives\":[{\"attributes\":{\"POSITION\":" + std::to_string(aPos) +
                             ",\"JOINTS_0\":" + std::to_string(aJnt) + ",\"WEIGHTS_0\":" + std::to_string(aWgt) + "}}]}],\"skins\":[{\"joints\":[" +
                             joints + "],\"inverseBindMatrices\":" + std::to_string(aIbm) + ",\"skeleton\":0}]" +
                             (anims.empty() ? "" : ",\"animations\":[" + anims + "]") + ",\"accessors\":[" + accessors + "],\"bufferViews\":[" +
                             views + "],\"buffers\":[{\"byteLength\":" + std::to_string(buf.size()) + ",\"uri\":\"" + bin + "\"}]}";
    std::ofstream jf(file, std::ios::binary);
    std::ofstream bf(fs::path(file).parent_path() / bin, std::ios::binary);
    if (!jf || !bf) { err = file + ": cannot write"; return false; }
    jf << json;
    bf.write(reinterpret_cast<const char*>(buf.data()), std::streamsize(buf.size()));
    return bool(jf) && bool(bf);
}

int exportRigTemplates(const std::string& folder, const CreatureAnimations& anim, std::vector<std::string>& clipRows, std::string& err)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories(folder, ec);
    // the families: the people (Rogan's tree, 20 nodes) and the human-bodied creatures (Sam's tree, 18 nodes)
    const struct { const char* name; int type; } fams[] = {{"people", 2}, {"zombies", 11}};
    int written = 0;
    for (const auto& fm : fams) {
        if (fm.type >= anim.typeCount()) continue;
        const GameRig g = buildGameRig(anim, fm.type);
        if (!g.ok) continue;
        const int joints = anim.skeleton(fm.type).joints;
        std::vector<ExportClip> clips;
        for (int m = 0; m < anim.motionCount(); ++m) {
            if (anim.motionJoints(m) != joints || anim.motionFrames(m) <= 0) continue;
            std::string nm = anim.motionName(m);
            if (nm.rfind("MO_", 0) == 0) nm = nm.substr(3);
            if (nm.empty()) nm = "motion_" + std::to_string(m);
            clips.push_back({nm, m, anim.motionFrames(m)});
            clipRows.push_back(std::string(fm.name) + "\t" + nm + "\t" + std::to_string(m) + "\t" + std::to_string(anim.motionFrames(m)) + "\t" +
                               std::to_string(double(anim.motionFrames(m)) / 60.0).substr(0, 5));
        }
        // the template (no clips) and the animated one
        std::string e;
        if (writeSkeletonGltf((fs::path(folder) / (std::string(fm.name) + "_skeleton.gltf")).string(), anim, fm.type, g, {}, e) &&
            writeSkeletonGltf((fs::path(folder) / (std::string(fm.name) + "_motions.gltf")).string(), anim, fm.type, g, clips, e))
            ++written;
        else
            err = e;
    }
    return written;
}

} // namespace hotd::rig
