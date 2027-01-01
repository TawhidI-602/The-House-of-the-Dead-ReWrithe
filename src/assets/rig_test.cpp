// Rig swaps: the procedural test mannequin (rigswap, 2026-12-19; tests and hotd --write-test-rig). A box a bone in
// three plain colors: no art of anyone's, made here. See rig.h.
#include "assets/rig.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>

namespace hotd::rig {

namespace {

struct KeyInfo { const char* key; const char* parent; int role; };
const KeyInfo kKeys[] = {
    {"hips", nullptr, kHips}, {"spine", "hips", kSpine}, {"chest", "spine", kChest}, {"neck", "chest", kNeck}, {"head", "neck", kHead},
    {"headtop", "head", kNoRole},
    {"shoulder_l", "chest", kShoulderL}, {"upperarm_l", "shoulder_l", kUpperArmL}, {"forearm_l", "upperarm_l", kForearmL},
    {"hand_l", "forearm_l", kHandL}, {"finger1_l", "hand_l", kNoRole}, {"finger2_l", "hand_l", kNoRole},
    {"shoulder_r", "chest", kShoulderR}, {"upperarm_r", "shoulder_r", kUpperArmR}, {"forearm_r", "upperarm_r", kForearmR},
    {"hand_r", "forearm_r", kHandR}, {"finger1_r", "hand_r", kNoRole}, {"finger2_r", "hand_r", kNoRole},
    {"thigh_l", "hips", kThighL}, {"shin_l", "thigh_l", kShinL}, {"foot_l", "shin_l", kFootL}, {"toe_l", "foot_l", kToeL},
    {"thigh_r", "hips", kThighR}, {"shin_r", "thigh_r", kShinR}, {"foot_r", "shin_r", kFootR}, {"toe_r", "foot_r", kToeR},
};
constexpr int kN = int(sizeof kKeys / sizeof kKeys[0]);

// the joint's parent key (o.rootBone: a "root" joint, index kN, holds the hips and the chest: the chest beside the
// hips, as in the game's own skeletons and many ripped rigs)
const char* parentKey(int i, const TestRigOptions& o)
{
    if (i == kN) return nullptr;
    if (o.rootBone && (std::strcmp(kKeys[i].key, "hips") == 0 || std::strcmp(kKeys[i].key, "chest") == 0)) return "root";
    return kKeys[i].parent;
}

int keyIndex(const std::string& k)
{
    for (int i = 0; i < kN; ++i)
        if (k == kKeys[i].key) return i;
    return -1;
}

std::string b64(const std::vector<uint8_t>& d)
{
    static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o;
    size_t i = 0;
    for (; i + 2 < d.size(); i += 3) {
        const uint32_t v = uint32_t(d[i]) << 16 | uint32_t(d[i + 1]) << 8 | d[i + 2];
        o += t[v >> 18], o += t[(v >> 12) & 63], o += t[(v >> 6) & 63], o += t[v & 63];
    }
    if (i + 1 == d.size()) {
        const uint32_t v = uint32_t(d[i]) << 16;
        o += t[v >> 18], o += t[(v >> 12) & 63], o += "==";
    } else if (i + 2 == d.size()) {
        const uint32_t v = uint32_t(d[i]) << 16 | uint32_t(d[i + 1]) << 8;
        o += t[v >> 18], o += t[(v >> 12) & 63], o += t[(v >> 6) & 63], o += '=';
    }
    return o;
}

} // namespace

const std::vector<std::pair<std::string, int>>& testRigKeys()
{
    static const std::vector<std::pair<std::string, int>> v = [] {
        std::vector<std::pair<std::string, int>> o;
        for (const KeyInfo& k : kKeys) o.push_back({k.key, k.role});
        return o;
    }();
    return v;
}

std::string testRigName(TestScheme s, const std::string& key)
{
    const bool right = key.size() > 2 && key.compare(key.size() - 2, 2, "_r") == 0;
    const bool sidedKey = right || (key.size() > 2 && key.compare(key.size() - 2, 2, "_l") == 0);
    const std::string base = sidedKey ? key.substr(0, key.size() - 2) : key;
    const std::string LR = right ? "Right" : "Left", L = right ? "R" : "L", l = right ? "r" : "l";
    auto pick = [&](std::initializer_list<std::pair<const char*, std::string>> m) {
        for (const auto& [k, v] : m)
            if (base == k) return v;
        return base;
    };
    switch (s) {
    case TestScheme::Standard:
        if (key == "headtop") return "head_end";
        if (base == "finger1") return "index_" + l;
        if (base == "finger2") return "middle_" + l;
        return key;
    case TestScheme::Mixamo:
        return "mixamorig:" + pick({{"hips", "Hips"}, {"spine", "Spine"}, {"chest", "Spine1"}, {"neck", "Neck"}, {"head", "Head"},
                                    {"headtop", "HeadTop_End"}, {"shoulder", LR + "Shoulder"}, {"upperarm", LR + "Arm"},
                                    {"forearm", LR + "ForeArm"}, {"hand", LR + "Hand"}, {"finger1", LR + "HandIndex1"},
                                    {"finger2", LR + "HandMiddle1"}, {"thigh", LR + "UpLeg"}, {"shin", LR + "Leg"},
                                    {"foot", LR + "Foot"}, {"toe", LR + "ToeBase"}});
    case TestScheme::Rigify:
        return pick({{"hips", "DEF-spine"}, {"spine", "DEF-spine.001"}, {"chest", "DEF-spine.003"}, {"neck", "DEF-spine.004"},
                     {"head", "DEF-spine.006"}, {"headtop", "DEF-spine.006_end"}, {"shoulder", "DEF-shoulder." + L},
                     {"upperarm", "DEF-upper_arm." + L}, {"forearm", "DEF-forearm." + L}, {"hand", "DEF-hand." + L},
                     {"finger1", "DEF-f_index.01." + L}, {"finger2", "DEF-f_middle.01." + L}, {"thigh", "DEF-thigh." + L},
                     {"shin", "DEF-shin." + L}, {"foot", "DEF-foot." + L}, {"toe", "DEF-toe." + L}});
    case TestScheme::Unity:
        return pick({{"hips", "Hips"}, {"spine", "Spine"}, {"chest", "Chest"}, {"neck", "Neck"}, {"head", "Head"}, {"headtop", "Head_end"},
                     {"shoulder", LR + "Shoulder"}, {"upperarm", LR + "UpperArm"}, {"forearm", LR + "LowerArm"}, {"hand", LR + "Hand"},
                     {"finger1", LR + "IndexProximal"}, {"finger2", LR + "MiddleProximal"}, {"thigh", LR + "UpperLeg"},
                     {"shin", LR + "LowerLeg"}, {"foot", LR + "Foot"}, {"toe", LR + "Toes"}});
    case TestScheme::Biped:
        return "Bip01 " + pick({{"hips", "Pelvis"}, {"spine", "Spine"}, {"chest", "Spine1"}, {"neck", "Neck"}, {"head", "Head"},
                                {"headtop", "HeadNub"}, {"shoulder", L + " Clavicle"}, {"upperarm", L + " UpperArm"},
                                {"forearm", L + " Forearm"}, {"hand", L + " Hand"}, {"finger1", L + " Finger0"}, {"finger2", L + " Finger1"},
                                {"thigh", L + " Thigh"}, {"shin", L + " Calf"}, {"foot", L + " Foot"}, {"toe", L + " Toe0"}});
    case TestScheme::Vrm:
        return pick({{"hips", "J_Bip_C_Hips"}, {"spine", "J_Bip_C_Spine"}, {"chest", "J_Bip_C_Chest"}, {"neck", "J_Bip_C_Neck"},
                     {"head", "J_Bip_C_Head"}, {"headtop", "J_Bip_C_HeadTop_End"}, {"shoulder", "J_Bip_" + L + "_Shoulder"},
                     {"upperarm", "J_Bip_" + L + "_UpperArm"}, {"forearm", "J_Bip_" + L + "_LowerArm"}, {"hand", "J_Bip_" + L + "_Hand"},
                     {"finger1", "J_Bip_" + L + "_Index1"}, {"finger2", "J_Bip_" + L + "_Middle1"}, {"thigh", "J_Bip_" + L + "_UpperLeg"},
                     {"shin", "J_Bip_" + L + "_LowerLeg"}, {"foot", "J_Bip_" + L + "_Foot"}, {"toe", "J_Bip_" + L + "_ToeBase"}});
    case TestScheme::Generic: {
        // a ripped game rig: numbered joints, in no body order
        if (key == "root") return "Bone_root";
        const int i = keyIndex(key);
        char b[24];
        std::snprintf(b, sizeof b, "Bone_%02d", (i * 7 + 3) % kN);
        return b;
    }
    }
    return key;
}

bool writeTestRig(const std::string& file, const TestRigOptions& o, std::string& err)
{
    const float s = o.height / 1.85f;
    std::map<std::string, std::array<float, 3>> P;
    P["root"] = {0, 0, 0};
    P["hips"] = {0, 1.0f, 0};
    P["spine"] = {0, 1.15f, 0};
    P["chest"] = {0, 1.35f, 0};
    P["neck"] = {0, 1.55f, 0};
    P["head"] = {0, 1.62f, 0};
    P["headtop"] = {0, 1.85f, 0};
    for (int side = 0; side < 2; ++side) {
        const float sx = side ? -1.0f : 1.0f;   // the character's left: +x (glTF: it faces +z)
        const std::string t = side ? "_r" : "_l";
        const float dx = o.aPose ? 0.7071f : 1.0f, dy = o.aPose ? -0.7071f : 0.0f;
        P["shoulder" + t] = {0.05f * sx, 1.5f, 0};
        const std::array<float, 3> ua{0.18f * sx, 1.5f, 0};
        P["upperarm" + t] = ua;
        P["forearm" + t] = {ua[0] + 0.27f * dx * sx, ua[1] + 0.27f * dy, 0};
        P["hand" + t] = {ua[0] + 0.52f * dx * sx, ua[1] + 0.52f * dy, 0};
        P["finger1" + t] = {ua[0] + 0.60f * dx * sx, ua[1] + 0.60f * dy, 0.02f};
        P["finger2" + t] = {ua[0] + 0.60f * dx * sx, ua[1] + 0.60f * dy, -0.02f};
        P["thigh" + t] = {0.1f * sx, 0.95f, 0};
        P["shin" + t] = {0.1f * sx, 0.5f, 0};
        P["foot" + t] = {0.1f * sx, 0.08f, 0};
        P["toe" + t] = {0.1f * sx, 0.02f, 0.12f};
    }
    for (auto& [k, p] : P) {
        for (float& c : p) c *= s;
        if (o.facingBack) p[0] = -p[0], p[2] = -p[2];
    }
    // the boxes: from a bone to its tip (its chain child, else a short way on), weight 1
    struct Box { int joint; std::array<float, 3> a, b; float w; int mat; };
    std::vector<Box> boxes;
    auto tip = [&](const std::string& k, const char* child, const std::array<float, 3>& extra) {
        if (child) return P[child];
        std::array<float, 3> t = P[k];
        for (int i = 0; i < 3; ++i) t[size_t(i)] += extra[size_t(i)] * s * (o.facingBack && i != 1 ? -1.0f : 1.0f);
        return t;
    };
    for (int i = 0; i < kN; ++i) {
        const std::string k = kKeys[i].key;
        const std::string base = k.size() > 2 && k[k.size() - 2] == '_' ? k.substr(0, k.size() - 2) : k;
        const std::string t = k.size() > 2 && k[k.size() - 2] == '_' ? k.substr(k.size() - 2) : "";
        const float sx = t == "_r" ? -1.0f : 1.0f;
        if (base == "headtop") continue;
        std::string child;
        if (base == "hips") child = "spine";
        else if (base == "spine") child = "chest";
        else if (base == "chest") child = "neck";
        else if (base == "neck") child = "head";
        else if (base == "head") child = "headtop";
        else if (base == "shoulder") child = "upperarm" + t;
        else if (base == "upperarm") child = "forearm" + t;
        else if (base == "forearm") child = "hand" + t;
        else if (base == "thigh") child = "shin" + t;
        else if (base == "shin") child = "foot" + t;
        else if (base == "foot") child = "toe" + t;
        const float dx = o.aPose ? 0.7071f : 1.0f, dy = o.aPose ? -0.7071f : 0.0f;
        const std::array<float, 3> ext = base == "toe" ? std::array<float, 3>{0, 0, 0.06f}
                                       : base == "hand" ? std::array<float, 3>{0.08f * dx * sx, 0.08f * dy, 0}
                                                        : std::array<float, 3>{0.04f * dx * sx, 0.04f * dy, 0};
        const int mat = base == "hips" || base == "thigh" || base == "shin" ? 1 : base == "foot" || base == "toe" ? 2
                        : base == "head" || base == "neck" || base == "hand" || base == "finger1" || base == "finger2" ? 3 : 0;
        const float w = base == "head" ? 0.1f : base == "chest" || base == "spine" || base == "hips" ? 0.13f : base.rfind("finger", 0) == 0 ? 0.012f : 0.045f;
        boxes.push_back({i, P[k], tip(k, child.empty() ? nullptr : child.c_str(), ext), w * s, mat});
        if (base == "head") {   // the face: more of the mesh on the head than on the neck (the shape's head choice)
            std::array<float, 3> f = P[k];
            f[1] += 0.12f * s;
            std::array<float, 3> g = f;
            g[2] += (o.facingBack ? -0.12f : 0.12f) * s;
            boxes.push_back({i, f, g, 0.04f * s, 3});
        }
    }
    // the triangles per material: 12 a box (two square ends, four sides), non-indexed
    std::vector<std::vector<float>> pos(4);
    std::vector<std::vector<uint16_t>> jnt(4);
    for (const Box& b : boxes) {
        float ax[3] = {b.b[0] - b.a[0], b.b[1] - b.a[1], b.b[2] - b.a[2]};
        const float l = std::sqrt(ax[0] * ax[0] + ax[1] * ax[1] + ax[2] * ax[2]);
        if (l < 1e-6f) continue;
        for (float& c : ax) c /= l;
        float up[3] = {0, 0, 1};
        if (std::abs(ax[2]) > 0.9f) up[0] = 1, up[2] = 0;
        float u[3] = {ax[1] * up[2] - ax[2] * up[1], ax[2] * up[0] - ax[0] * up[2], ax[0] * up[1] - ax[1] * up[0]};
        const float ul = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
        for (float& c : u) c /= ul;
        const float v[3] = {ax[1] * u[2] - ax[2] * u[1], ax[2] * u[0] - ax[0] * u[2], ax[0] * u[1] - ax[1] * u[0]};
        float c[8][3];
        for (int k = 0; k < 8; ++k) {
            const std::array<float, 3>& e = k & 4 ? b.b : b.a;
            const float su = k & 1 ? b.w : -b.w, sv = k & 2 ? b.w : -b.w;
            for (int q = 0; q < 3; ++q) c[k][q] = e[size_t(q)] + u[q] * su + v[q] * sv;
        }
        static const int f[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4},
                                     {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
        for (const auto& tri : f)
            for (int k : tri) {
                for (int q = 0; q < 3; ++q) pos[size_t(b.mat)].push_back(c[k][q]);
                jnt[size_t(b.mat)].push_back(uint16_t(b.joint));
            }
    }
    // the buffer: per material positions, joints, weights; then the inverse bind matrices
    std::vector<uint8_t> buf;
    auto put = [&](const void* d, size_t n) {
        const uint8_t* p = static_cast<const uint8_t*>(d);
        buf.insert(buf.end(), p, p + n);
        while (buf.size() % 4) buf.push_back(0);
    };
    std::string views, accessors, prims;
    int nv = 0, na = 0;
    auto view = [&](size_t off, size_t len) {
        views += std::string(nv ? "," : "") + "{\"buffer\":0,\"byteOffset\":" + std::to_string(off) + ",\"byteLength\":" + std::to_string(len) + "}";
        return nv++;
    };
    auto accessor = [&](int v, int ct, size_t count, const char* type, const std::string& extra = "") {
        accessors += std::string(na ? "," : "") + "{\"bufferView\":" + std::to_string(v) + ",\"componentType\":" + std::to_string(ct) +
                     ",\"count\":" + std::to_string(count) + ",\"type\":\"" + type + "\"" + extra + "}";
        return na++;
    };
    for (int m = 0; m < 4; ++m) {
        const size_t n = pos[size_t(m)].size() / 3;
        if (!n) continue;
        float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
        for (size_t i = 0; i < n; ++i)
            for (int q = 0; q < 3; ++q) lo[q] = std::min(lo[q], pos[size_t(m)][i * 3 + size_t(q)]), hi[q] = std::max(hi[q], pos[size_t(m)][i * 3 + size_t(q)]);
        size_t off = buf.size();
        put(pos[size_t(m)].data(), n * 12);
        char mm[200];
        std::snprintf(mm, sizeof mm, ",\"min\":[%g,%g,%g],\"max\":[%g,%g,%g]", lo[0], lo[1], lo[2], hi[0], hi[1], hi[2]);
        const int ap = accessor(view(off, n * 12), 5126, n, "VEC3", mm);
        std::vector<uint16_t> j4(n * 4, 0);
        std::vector<float> w4(n * 4, 0);
        for (size_t i = 0; i < n; ++i) j4[i * 4] = jnt[size_t(m)][i], w4[i * 4] = 1;
        off = buf.size();
        put(j4.data(), n * 8);
        const int aj = accessor(view(off, n * 8), 5123, n, "VEC4");
        off = buf.size();
        put(w4.data(), n * 16);
        const int aw = accessor(view(off, n * 16), 5126, n, "VEC4");
        prims += std::string(prims.empty() ? "" : ",") + "{\"attributes\":{\"POSITION\":" + std::to_string(ap) + ",\"JOINTS_0\":" +
                 std::to_string(aj) + ",\"WEIGHTS_0\":" + std::to_string(aw) + "},\"material\":" + std::to_string(m) + "}";
    }
    const int nj = kN + (o.rootBone ? 1 : 0);
    auto keyOf = [&](int i) { return i == kN ? "root" : kKeys[i].key; };
    std::vector<float> ibm(size_t(nj) * 16, 0);
    for (int i = 0; i < nj; ++i) {
        float* q = &ibm[size_t(i) * 16];
        q[0] = q[5] = q[10] = q[15] = 1;
        for (int c = 0; c < 3; ++c) q[12 + c] = -P[keyOf(i)][size_t(c)];
    }
    size_t off = buf.size();
    put(ibm.data(), ibm.size() * 4);
    const int ai = accessor(view(off, ibm.size() * 4), 5126, size_t(nj), "MAT4");
    std::string anims;
    if (o.clip) {
        const float times[2] = {0, 1};
        const float s45 = 0.70710678f;
        const float quats[8] = {0, 0, 0, 1, 0, 0, s45, s45};
        off = buf.size();
        put(times, 8);
        const int at = accessor(view(off, 8), 5126, 2, "SCALAR", ",\"min\":[0],\"max\":[1]");
        off = buf.size();
        put(quats, 32);
        const int aq = accessor(view(off, 32), 5126, 2, "VEC4");
        anims = ",\"animations\":[{\"name\":\"raise_left_arm\",\"samplers\":[{\"input\":" + std::to_string(at) + ",\"output\":" +
                std::to_string(aq) + "}],\"channels\":[{\"sampler\":0,\"target\":{\"node\":" + std::to_string(keyIndex("upperarm_l")) +
                ",\"path\":\"rotation\"}}]}]";
    }
    // rigfix (wounds): the variant meshes, boxes in their joint's space (unskinned: they follow it)
    std::string moreMeshes;
    if (o.variants)
        for (int v = 0; v < 2; ++v) {
            const float hw = 0.06f * s, h0 = v ? -0.03f * s : 0.02f * s, h1 = v ? 0.0f : 0.2f * s;
            std::vector<float> bp;
            const float c[8][3] = {{-hw, h0, -hw}, {hw, h0, -hw}, {-hw, h1, -hw}, {hw, h1, -hw}, {-hw, h0, hw}, {hw, h0, hw}, {-hw, h1, hw}, {hw, h1, hw}};
            static const int f[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4},
                                         {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
            for (const auto& tri : f)
                for (int k : tri) bp.insert(bp.end(), c[k], c[k] + 3);
            off = buf.size();
            put(bp.data(), bp.size() * 4);
            char mm[200];
            std::snprintf(mm, sizeof mm, ",\"min\":[%g,%g,%g],\"max\":[%g,%g,%g]", -hw, h0, -hw, hw, h1, hw);
            const int a = accessor(view(off, bp.size() * 4), 5126, bp.size() / 3, "VEC3", mm);
            moreMeshes += ",{\"primitives\":[{\"attributes\":{\"POSITION\":" + std::to_string(a) + "},\"material\":" + std::to_string(v ? 0 : 3) + "}]}";
        }
    // h2car (held gun): a box in the right hand's space, unskinned (it follows the hand), mesh node "gun"
    const int gunNode = nj + 1 + (o.variants ? 2 : 0), gunMesh = 1 + (o.variants ? 2 : 0);
    if (o.gun) {
        const float lo[3] = {-0.02f * s, -0.12f * s, -0.02f * s}, hi[3] = {0.02f * s, 0.0f, 0.15f * s};
        std::vector<float> bp;
        static const int f[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4},
                                     {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
        for (const auto& tri : f)
            for (int k : tri)
                for (int c = 0; c < 3; ++c) bp.push_back((k >> c) & 1 ? hi[c] : lo[c]);
        off = buf.size();
        put(bp.data(), bp.size() * 4);
        char mm[200];
        std::snprintf(mm, sizeof mm, ",\"min\":[%g,%g,%g],\"max\":[%g,%g,%g]", lo[0], lo[1], lo[2], hi[0], hi[1], hi[2]);
        const int a = accessor(view(off, bp.size() * 4), 5126, bp.size() / 3, "VEC3", mm);
        moreMeshes += ",{\"primitives\":[{\"attributes\":{\"POSITION\":" + std::to_string(a) + "},\"material\":2}]}";
    }
    // the nodes: the joints (translations from their parents), then the mesh
    std::string nodes;
    for (int i = 0; i < nj; ++i) {
        const auto& p = P[keyOf(i)];
        std::array<float, 3> par{0, 0, 0};
        if (const char* pk = parentKey(i, o)) par = P[pk];
        std::string kids;
        for (int k = 0; k < nj; ++k)
            if (const char* pk = parentKey(k, o); pk && std::strcmp(pk, keyOf(i)) == 0) kids += std::string(kids.empty() ? "" : ",") + std::to_string(k);
        if (o.variants && std::strcmp(keyOf(i), "head") == 0) kids += std::string(kids.empty() ? "" : ",") + std::to_string(nj + 1);
        if (o.variants && std::strcmp(keyOf(i), "forearm_l") == 0) kids += std::string(kids.empty() ? "" : ",") + std::to_string(nj + 2);
        if (o.gun && std::strcmp(keyOf(i), "hand_r") == 0) kids += std::string(kids.empty() ? "" : ",") + std::to_string(gunNode);
        char t[160];
        std::snprintf(t, sizeof t, "[%g,%g,%g]", p[0] - par[0], p[1] - par[1], p[2] - par[2]);
        nodes += std::string(i ? "," : "") + "{\"name\":\"" + testRigName(o.scheme, keyOf(i)) + "\",\"translation\":" + t +
                 (kids.empty() ? "" : ",\"children\":[" + kids + "]") + "}";
    }
    std::string joints;
    for (int i = 0; i < nj; ++i) joints += std::string(i ? "," : "") + std::to_string(i);
    nodes += ",{\"name\":\"mannequin\",\"mesh\":0,\"skin\":0}";
    if (o.variants) nodes += ",{\"name\":\"damage_head\",\"mesh\":1},{\"name\":\"stump_forearm_l\",\"mesh\":2}";
    if (o.gun) nodes += ",{\"name\":\"gun\",\"mesh\":" + std::to_string(gunMesh) + "}";
    const char* colors[4] = {"[0.7,0.15,0.12,1]", "[0.15,0.2,0.55,1]", "[0.12,0.1,0.08,1]", "[0.85,0.65,0.5,1]"};
    std::string mats;
    for (int m = 0; m < 4; ++m)
        mats += std::string(m ? "," : "") + "{\"name\":\"mannequin" + std::to_string(m) + "\",\"pbrMetallicRoughness\":{\"baseColorFactor\":" + colors[m] + "}}";
    const std::string json = "{\"asset\":{\"version\":\"2.0\",\"generator\":\"HOTD ReWrithe test mannequin\"},\"scene\":0,\"scenes\":[{\"nodes\":[" + std::to_string(o.rootBone ? kN : 0) + "," +
                             std::to_string(nj) + "]}],\"nodes\":[" + nodes + "],\"meshes\":[{\"primitives\":[" + prims + "]}" + moreMeshes + "],\"skins\":[{\"joints\":[" +
                             joints + "],\"inverseBindMatrices\":" + std::to_string(ai) + "}]" + anims + ",\"materials\":[" + mats + "],\"accessors\":[" +
                             accessors + "],\"bufferViews\":[" + views + "],\"buffers\":[{\"byteLength\":" + std::to_string(buf.size()) +
                             ",\"uri\":\"data:application/octet-stream;base64," + b64(buf) + "\"}]}";
    std::ofstream f(file, std::ios::binary);
    if (!f) { err = file + ": cannot write"; return false; }
    f << json;
    return bool(f);
}

} // namespace hotd::rig
