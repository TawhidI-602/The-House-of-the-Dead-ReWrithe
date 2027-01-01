// rig (rigswap, 2026-12-19; docs/rigged_characters.md): the bone matching for each naming scheme and for numbered
// bones (a ripped rig), the retarget (T pose and A pose give the same posed body; a turned game part turns its bone),
// the facing fix, the refusals (no skin, too many joints, no hips), mod.ini's [rig] / rig\ files. The rigs are the
// procedural test mannequin (assets/rig_test.cpp: boxes, no art)
#include "check.h"

#include "assets/mods.h"
#include "assets/rig.h"
#include "game/rigswap.h"
#include "game/modchars.h"
#include "game/charmaker.h"
#include "port/game.h"
#include <set>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace hotd;
using namespace hotd::rig;

namespace {

// a game skeleton like the zombies' 18-node family, in game units (10 x the mannequin's metres), facing +z
struct GameSk {
    Skeleton sk;
    std::vector<int> cls;   // by joint
};
GameSk gameSkeleton()
{
    GameSk g;
    struct N { int parent, cls; float x, y, z; };
    const N n[] = {
        {-1, 0, 0, 0, 0},                                                         // 0 root
        {0, 8, 0, 13.5f, 0}, {1, 1, 0, 16.2f, 0},                                 // 1 chest, 2 head
        {1, 2, 1.8f, 15, 0}, {3, 4, 1.8f, 12.3f, 0}, {4, 6, 1.8f, 9.8f, 0},       // 3-5 an arm (x > 0: the right, facing +z)
        {1, 3, -1.8f, 15, 0}, {6, 5, -1.8f, 12.3f, 0}, {7, 7, -1.8f, 9.8f, 0},    // 6-8 the other arm
        {0, 9, 0, 10, 0},                                                         // 9 hips
        {9, 10, 1, 9.5f, 0}, {10, 12, 1, 5, 0}, {11, 14, 1, 0.8f, 0}, {12, 14, 1, 0.2f, 1.2f},      // 10-13 a leg
        {9, 11, -1, 9.5f, 0}, {14, 13, -1, 5, 0}, {15, 15, -1, 0.8f, 0}, {16, 15, -1, 0.2f, 1.2f},  // 14-17 the other
    };
    for (int i = 0; i < 18; ++i) {
        SkeletonNode s;
        s.model = i ? 0x100u + uint32_t(i) : 0;
        s.joint = i;
        s.parent = n[i].parent;
        const float px = n[i].parent >= 0 ? n[n[i].parent].x : 0, py = n[i].parent >= 0 ? n[n[i].parent].y : 0, pz = n[i].parent >= 0 ? n[n[i].parent].z : 0;
        s.offset[0] = n[i].x - px, s.offset[1] = n[i].y - py, s.offset[2] = -(n[i].z - pz);   // (the ROM's sign: z negated when applied)
        g.sk.nodes.push_back(s);
        g.cls.push_back(n[i].cls);
    }
    g.sk.joints = 18;
    return g;
}

GameRig gameRig(const GameSk& g)
{
    return buildGameRig(11, g.sk, [&](int j) { return j >= 0 && j < int(g.cls.size()) ? g.cls[size_t(j)] : -1; });
}

// the game's rest pose as drawn: every part unturned at its rest place
GamePose restPose(const GameRig& g)
{
    GamePose p;
    for (int r = 0; r < kRoles; ++r) {
        const int n = g.nodeOfRole[size_t(r)];
        if (n < 0) continue;
        p.have[size_t(r)] = true;
        p.rot[size_t(r)] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
        p.pos[size_t(r)] = g.restPos[size_t(n)];
    }
    return p;
}

V3 bonePlace(const RigModel& m, const std::vector<float>& mats, int role)
{
    const int b = m.boneOfRole[size_t(role)];
    if (b < 0) return {1e9f, 1e9f, 1e9f};
    const float* q = &mats[size_t(b) * 12];
    const V3& r = m.bones[size_t(b)].rest;
    return {q[0] * r[0] + q[1] * r[1] + q[2] * r[2] + q[9], q[3] * r[0] + q[4] * r[1] + q[5] * r[2] + q[10], q[6] * r[0] + q[7] * r[1] + q[8] * r[2] + q[11]};
}

std::string writeRig(const std::string& dir, const char* name, TestRigOptions o)
{
    const std::string f = (fs::path(dir) / name).string();
    std::string err;
    CHECK_MSG(writeTestRig(f, o, err), err);
    return f;
}

} // namespace

TEST(rig, bone_names)
{
    struct C { const char* name; int role; int side; };
    const C cases[] = {
        {"mixamorig:Hips", kHips, -1}, {"mixamorig:LeftArm", kUpperArmL, 0}, {"mixamorig:RightForeArm", kForearmL, 1},
        {"mixamorig:LeftUpLeg", kThighL, 0}, {"mixamorig:RightLeg", kShinL, 1}, {"mixamorig:LeftToeBase", kToeL, 0},
        {"mixamorig:LeftHandIndex1", kNoRole, 0}, {"mixamorig:HeadTop_End", kNoRole, -1},
        {"DEF-upper_arm.L", kUpperArmL, 0}, {"DEF-forearm.R", kForearmL, 1}, {"DEF-thigh.L.001", kThighL, 0}, {"DEF-pelvis.L", kNoRole, 0},
        {"DEF-shin.R", kShinL, 1}, {"DEF-breast.L", kNoRole, 0}, {"ORG-hand.L", kNoRole, 0},
        {"LeftUpperArm", kUpperArmL, 0}, {"RightLowerLeg", kShinL, 1}, {"UpperChest", kChest, -1}, {"LeftToes", kToeL, 0},
        {"Bip01 L Clavicle", kShoulderL, 0}, {"Bip01 R Calf", kShinL, 1}, {"Bip01 Pelvis", kHips, -1}, {"Bip01", kNoRole, -1},
        {"L Thigh", kThighL, 0}, {"Belly", kSpine, -1}, {"Jaw", kNoRole, -1}, {"L Finger01", kNoRole, 0},
        {"J_Bip_L_UpperArm", kUpperArmL, 0}, {"J_Bip_C_Hips", kHips, -1}, {"J_Bip_R_LowerArm", kForearmL, 1},
        {"lShldrBend", kUpperArmL, 0}, {"rForearmTwist", kNoRole, 1}, {"lThighBend", kThighL, 0},
        {"upperarm_l", kUpperArmL, 0}, {"hand_r", kHandL, 1}, {"coat_l", kCoatL, 0}, {"Bone_07", kNoRole, -1}, {"joint12", kNoRole, -1},
    };
    for (const C& c : cases) {
        int side = -9;
        const int r = nameRole(c.name, side);
        CHECK_MSG(r == c.role && (r == kNoRole || side == c.side), std::string(c.name) + " -> " + roleName(r) + " side " + std::to_string(side));
    }
    CHECK_EQ(roleFromText("upperarm_r"), int(kUpperArmR));
    CHECK_EQ(roleFromText("LeftUpLeg"), int(kThighL));
    CHECK_EQ(roleFromText("none"), -2);
    CHECK_EQ(roleFromText("arm"), -1);   // (no side)
    CHECK_EQ(roleFromText("banana"), -1);
}

TEST(rig, naming_schemes_map)
{
    const std::string dir = test::tempDir("rig_schemes");
    const TestScheme schemes[] = {TestScheme::Standard, TestScheme::Mixamo, TestScheme::Rigify, TestScheme::Unity,
                                  TestScheme::Biped, TestScheme::Vrm, TestScheme::Generic};
    const char* names[] = {"standard", "mixamo", "rigify", "unity", "biped", "vrm", "generic"};
    for (size_t s = 0; s < std::size(schemes); ++s)
        for (float fz : {1.0f, -1.0f})
            for (bool apose : {false, true}) {
                TestRigOptions o;
                o.scheme = schemes[s];
                o.aPose = apose;
                const std::string f = writeRig(dir, (std::string(names[s]) + (apose ? "_a" : "_t") + (fz > 0 ? "_p" : "_n") + ".gltf").c_str(), o);
                RigModel m;
                std::string err;
                if (!CHECK_MSG(loadRig(f, RigOptions{}, fz, m, err), std::string(names[s]) + ": " + err)) continue;
                CHECK(!m.facingTurned);
                for (const auto& [key, want] : testRigKeys()) {
                    const std::string bn = testRigName(schemes[s], key);
                    int got = -99;
                    for (const RigBone& b : m.bones)
                        if (b.name == bn) got = b.role;
                    CHECK_MSG(got == want, std::string(names[s]) + (apose ? " A" : " T") + " fz " + std::to_string(int(fz)) + ": " + bn +
                                               " -> " + roleName(got) + ", want " + roleName(want));
                }
                CHECK(!m.log.empty());
            }
}

TEST(rig, retarget_t_and_a_pose_agree)
{
    const GameSk gs = gameSkeleton();
    const GameRig g = gameRig(gs);
    CHECK(g.ok);
    CHECK_EQ(g.forwardZ, 1.0f);
    CHECK_NEAR(g.legLength, 8.7f, 1e-3f);
    // facing +z, the character's left is -x: class 3 (x -1.8) is the left upper arm
    CHECK_EQ(g.nodeOfRole[kUpperArmL], 6);
    CHECK_EQ(g.nodeOfRole[kToeR], 13);
    const std::string dir = test::tempDir("rig_retarget");
    for (bool apose : {false, true})
        for (bool back : {false, true}) {
            TestRigOptions o;
            o.aPose = apose;
            o.facingBack = back;
            const std::string f = writeRig(dir, apose ? (back ? "ab.gltf" : "a.gltf") : (back ? "tb.gltf" : "t.gltf"), o);
            RigModel m;
            std::string err;
            if (!CHECK_MSG(loadRig(f, RigOptions{}, g.forwardZ, m, err), err)) continue;
            CHECK_EQ(m.facingTurned, back);
            const Fit fit = fitRig(m, g);
            CHECK_NEAR(fit.k, 10.0f, 1e-3f);
            std::vector<float> mats;
            CHECK(poseRig(m, fit, g, restPose(g), mats));
            // at the game's rest the rig takes the game's shape: the hands hang where the game's hands are
            for (int r : {kHips, kChest, kUpperArmL, kForearmL, kHandL, kHandR, kShinL, kFootR}) {
                const V3 p = bonePlace(m, mats, r), want = g.restPos[size_t(g.nodeOfRole[size_t(r)])];
                for (int c = 0; c < 3; ++c)
                    CHECK_MSG(std::abs(p[size_t(c)] - want[size_t(c)]) < 0.05f, std::string(apose ? "A" : "T") + (back ? " back " : " ") + roleName(r) +
                                                                                   " axis " + std::to_string(c) + ": " + std::to_string(p[size_t(c)]) + " vs " +
                                                                                   std::to_string(want[size_t(c)]));
            }
            // the left upper arm turned 90 degrees about z (forearm and hand with it): the rig's hand swings out to +x
            GamePose p = restPose(g);
            const M3 rz{0, -1, 0, 1, 0, 0, 0, 0, 1};
            for (int r : {kUpperArmL, kForearmL, kHandL}) p.rot[size_t(r)] = rz;
            CHECK(poseRig(m, fit, g, p, mats));
            const V3 h = bonePlace(m, mats, kHandL);
            CHECK_NEAR(h[0], -1.8f + 5.2f, 0.06f);
            CHECK_NEAR(h[1], 15.0f, 0.06f);
            // the skin: every corner placed, finite
            std::vector<float> out;
            skinRig(m, mats, out);
            CHECK_EQ(out.size(), m.bind.size() * 3);
            bool finite = true;
            for (float v : out) finite &= std::isfinite(v);
            CHECK(finite);
        }
}

TEST(rig, own_clip)
{
    const GameSk gs = gameSkeleton();
    const GameRig g = gameRig(gs);
    TestRigOptions o;
    o.clip = true;
    const std::string f = writeRig(test::tempDir("rig_clip"), "clip.gltf", o);
    RigModel m;
    std::string err;
    if (!CHECK_MSG(loadRig(f, RigOptions{}, g.forwardZ, m, err), err)) return;
    if (!CHECK_EQ(m.skin->clips.size(), size_t(1))) return;
    const ImportSkin::Clip& c = m.skin->clips[0];
    CHECK(c.name == "raise_left_arm");
    CHECK_NEAR(c.length, 1.0f, 1e-6f);
    const Fit fit = fitRig(m, g);
    const M3 I{1, 0, 0, 0, 1, 0, 0, 0, 1};
    const V3 hips = g.restPos[size_t(g.nodeOfRole[kHips])];
    std::vector<float> mats;
    // the start: the rig's own T pose (the left arm out to the character's left, -x here); the end: straight up
    poseClip(m, c, 0.0f, I, hips, fit.k, mats);
    V3 h = bonePlace(m, mats, kHandL);
    CHECK_NEAR(h[0], -1.8f - 5.2f, 0.05f);
    CHECK_NEAR(h[1], 15.0f, 0.05f);
    poseClip(m, c, 1.0f, I, hips, fit.k, mats);
    h = bonePlace(m, mats, kHandL);
    CHECK_NEAR(h[0], -1.8f, 0.05f);
    CHECK_NEAR(h[1], 15.0f + 5.2f, 0.05f);
    // half way: 45 degrees; past the end: held
    poseClip(m, c, 0.5f, I, hips, fit.k, mats);
    h = bonePlace(m, mats, kHandL);
    CHECK_NEAR(h[0], -1.8f - 5.2f * 0.70710678f, 0.05f);
    poseClip(m, c, 7.0f, I, hips, fit.k, mats);
    CHECK_NEAR(bonePlace(m, mats, kHandL)[1], 20.2f, 0.05f);
    // the hips go where the game's are, turned with the body: half a turn about y puts the left hand at +x
    const M3 yaw{-1, 0, 0, 0, 1, 0, 0, 0, -1};
    poseClip(m, c, 0.0f, yaw, hips, fit.k, mats);
    CHECK_NEAR(bonePlace(m, mats, kHandL)[0], 1.8f + 5.2f, 0.05f);
    CHECK_NEAR(bonePlace(m, mats, kHips)[1], 10.0f, 1e-3f);
}

TEST(rig, refusals)
{
    std::string err;
    RigModel m;
    ImportModel plain;
    plain.tris.resize(1);
    CHECK(!buildRig(plain, RigOptions{}, 1, m, err));
    CHECK_MSG(err.find("no skin") != std::string::npos, err);
    // too many joints
    ImportModel many;
    many.tris.resize(1);
    many.skin = std::make_shared<ImportSkin>();
    for (int i = 0; i < 300; ++i) {
        ImportSkin::Joint j;
        j.name = "b" + std::to_string(i);
        j.parent = i - 1;
        std::fill(std::begin(j.rest), std::end(j.rest), 0.0f);
        j.rest[0] = j.rest[5] = j.rest[10] = j.rest[15] = 1;
        many.skin->joints.push_back(j);
    }
    many.skin->corners.resize(3, ImportSkin::Corner{{0, 0, 0, 0}, {1, 0, 0, 0}});
    err.clear();
    CHECK(!buildRig(many, RigOptions{}, 1, m, err));
    CHECK_MSG(err.find("256") != std::string::npos, err);
    // a single straight chain: no legs, no hips
    ImportModel stick = many;
    stick.skin = std::make_shared<ImportSkin>(*many.skin);
    stick.skin->joints.resize(5);
    for (int i = 0; i < 5; ++i) stick.skin->joints[size_t(i)].rest[13] = float(i);
    err.clear();
    CHECK(!buildRig(stick, RigOptions{}, 1, m, err));
    CHECK_MSG(err.find("hips") != std::string::npos, err);
    // a file that is not there / not glTF
    err.clear();
    CHECK(!loadRig((fs::path(test::tempDir("rig_refuse")) / "none.glb").string(), RigOptions{}, 1, m, err));
    CHECK(!err.empty());
}

TEST(rig, overrides_win)
{
    const std::string dir = test::tempDir("rig_override");
    TestRigOptions o;
    o.scheme = TestScheme::Generic;
    const std::string f = writeRig(dir, "g.gltf", o);
    RigOptions opt;
    const std::string neck = testRigName(TestScheme::Generic, "neck"), head = testRigName(TestScheme::Generic, "head");
    const std::string toe = testRigName(TestScheme::Generic, "toe_l");
    std::map<std::string, std::string> j;
    auto lowerOf = [](std::string s) { for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c))); return s; };
    j[lowerOf(neck)] = "head";
    j[lowerOf(toe)] = "none";
    opt.joints = j;
    RigModel m;
    std::string err;
    CHECK_MSG(loadRig(f, opt, 1, m, err), err);
    for (const RigBone& b : m.bones) {
        if (b.name == neck) CHECK_EQ(b.role, int(kHead));
        if (b.name == head) CHECK(b.role != kHead);
        if (b.name == toe) CHECK_EQ(b.role, int(kNoRole));
    }
    // the log is mod.ini-ready: joint.<bone> = <role>
    bool found = false;
    for (const std::string& l : m.log) found |= l.rfind("joint." + neck + " = head", 0) == 0;
    CHECK(found);
}

TEST(rig, mod_ini_and_rig_folder)
{
    const fs::path root = test::tempDir("rig_mods");
    const fs::path mod = root / "cjmod";
    fs::create_directories(mod / "rig");
    std::string err;
    CHECK(writeTestRig((mod / "rig" / "sophie.gltf").string(), TestRigOptions{}, err));
    CHECK(writeTestRig((mod / "cj.gltf").string(), TestRigOptions{}, err));
    std::ofstream(mod / "mod.ini") << "[mod]\nname = CJ\n\n[rig]\nfile = cj.gltf\nreplaces = rogan, kageo\nscale = 1.1\nrotation = 0, 180, 0\n"
                                      "joint.Bone_03 = head\nanim.walk = Walk_Cycle\n\n[rig]\nfile = ../outside.glb\n";
    const std::vector<ModPack> packs = findModPacks({root.string()});
    if (!CHECK_EQ(packs.size(), size_t(1))) return;
    const ModPack& p = packs[0];
    if (!CHECK_EQ(p.rigs.size(), size_t(2))) return;   // (the [rig] outside the folder left out)
    const ModPack::RigRepl& a = p.rigs[0];
    CHECK_EQ(a.replaces.size(), size_t(2));
    CHECK(a.replaces[0] == "rogan" && a.replaces[1] == "kageo");
    CHECK_NEAR(a.scale, 1.1f, 1e-6f);
    CHECK_NEAR(a.rotation[1], 180.0f, 1e-6f);
    CHECK(a.joints.count("bone_03") && a.joints.at("bone_03") == "head");
    CHECK(a.anims.count("walk") && a.anims.at("walk") == "Walk_Cycle");
    const ModPack::RigRepl& b = p.rigs[1];   // rig\sophie.gltf: replaces its file name
    CHECK(b.replaces.size() == 1 && b.replaces[0] == "sophie");
    // the names replaces = takes
    CHECK(!game::rigTypesOf("rogan").empty());
    CHECK(!game::rigTypesOf("zombies").empty());
    CHECK(game::rigTypesOf("type35").empty());   // (a boss)
    CHECK_EQ(game::rigTypesOf("type11").size(), size_t(1));
    CHECK(game::rigTypesOf("cj").empty());
}

TEST(rig, rig_keys)
{
    CHECK(isRigKey(rigKey(0, 0)) && isRigKey(rigKey(kMaxRigs - 1, kRigSlots - 1)));
    CHECK(!isRigKey(0xF0000000u) && !isRigKey(kBackPropModelId));
    CHECK_EQ(rigBaseKey(rigKey(3, 7)), rigKey(3, 0));
}

// rigfix (2026-12-20): a rig whose chest hangs from the root beside the hips (the game's own skeletons, ripped rigs):
// every role bone is driven wherever it sits. Before the fix the chest, the arms and the head rode the hips rigidly
TEST(rig, root_sibling_chest_is_driven)
{
    const GameSk gs = gameSkeleton();
    const GameRig g = gameRig(gs);
    const std::string dir = test::tempDir("rig_rootchest");
    for (TestScheme sc : {TestScheme::Standard, TestScheme::Generic}) {
        TestRigOptions o;
        o.scheme = sc;
        o.rootBone = true;
        const std::string f = writeRig(dir, sc == TestScheme::Generic ? "rg.gltf" : "rs.gltf", o);
        RigModel m;
        std::string err;
        if (!CHECK_MSG(loadRig(f, RigOptions{}, g.forwardZ, m, err), err)) continue;
        const std::string tag = sc == TestScheme::Generic ? "generic: " : "standard: ";
        for (int r : {kHips, kChest, kHead, kUpperArmL, kHandR, kThighL, kFootR})
            CHECK_MSG(m.boneOfRole[size_t(r)] >= 0, tag + roleName(r) + " not matched");
        if (m.boneOfRole[kChest] < 0 || m.boneOfRole[kHead] < 0) continue;
        CHECK_MSG(m.bones[size_t(m.boneOfRole[kChest])].parent != m.boneOfRole[kHips], tag + "the chest should hang beside the hips");
        const Fit fit = fitRig(m, g);
        std::vector<float> mats;
        CHECK(poseRig(m, fit, g, restPose(g), mats));
        for (int r : {kChest, kHead, kHandL, kHandR, kFootL}) {
            const V3 p = bonePlace(m, mats, r), want = g.restPos[size_t(g.nodeOfRole[size_t(r)])];
            for (int c = 0; c < 3; ++c)
                CHECK_MSG(std::abs(p[size_t(c)] - want[size_t(c)]) < 0.05f, tag + "rest " + roleName(r) + " axis " + std::to_string(c) + ": " +
                                                                               std::to_string(p[size_t(c)]) + " vs " + std::to_string(want[size_t(c)]));
        }
        // the upper body bent 90 degrees forward about the chest (x): the head goes forward, the hips stay
        GamePose p = restPose(g);
        const M3 rx{1, 0, 0, 0, 0, -1, 0, 1, 0};
        for (int r : {kChest, kHead, kUpperArmL, kForearmL, kHandL, kUpperArmR, kForearmR, kHandR}) p.rot[size_t(r)] = rx;
        CHECK(poseRig(m, fit, g, p, mats));
        const V3 hd = bonePlace(m, mats, kHead);
        CHECK_MSG(std::abs(hd[1] - 13.5f) < 0.06f && std::abs(hd[2] - 2.7f) < 0.06f,
                  tag + "bent head at " + std::to_string(hd[0]) + ", " + std::to_string(hd[1]) + ", " + std::to_string(hd[2]));
        CHECK_NEAR(bonePlace(m, mats, kHips)[1], 10.0f, 1e-3f);
        // the hips turned alone (half a turn about y): the chest keeps the game's way (it hangs from the root)
        p = restPose(g);
        p.rot[kHips] = {-1, 0, 0, 0, 1, 0, 0, 0, -1};
        CHECK(poseRig(m, fit, g, p, mats));
        CHECK_NEAR(bonePlace(m, mats, kHandL)[0], -1.8f, 0.06f);
    }
}

// rigfix (2026-12-20): the rig's own wounds and stumps. Its damage_<role> / stump_<role> mesh nodes (or the mod.ini's
// damage.<role> = <node>) are hidden until the game swaps that part: a wounded part shows its damage variant instead of
// its own region; a shot-off part hides its region (and the ones below it) and shows its stump; a thrown piece (the
// severed head) is drawn where the game's piece is, and the body's corners next to the cut do not stretch to it
TEST(rig, wounds_and_stumps)
{
    const GameSk gs = gameSkeleton();
    const GameRig g = gameRig(gs);
    TestRigOptions o;
    o.variants = true;
    const std::string f = writeRig(test::tempDir("rig_wounds"), "w.gltf", o);
    RigModel m;
    std::string err;
    if (!CHECK_MSG(loadRig(f, RigOptions{}, g.forwardZ, m, err), err)) return;
    CHECK(m.anyVariant);
    CHECK(m.hasDamage[kHead] && m.hasStump[kForearmL]);
    CHECK(!m.hasDamage[kChest] && !m.hasStump[kHead]);
    CHECK_EQ(regionParent(m, kHandL), int(kForearmL));
    CHECK_EQ(regionParent(m, kForearmL), int(kUpperArmL));
    const size_t nt = m.triRegion.size();
    if (!CHECK_EQ(nt, m.bind.size() / 3)) return;
    auto count = [&](const std::vector<char>& s, int variant, int region) {
        size_t c = 0;
        for (size_t t = 0; t < nt; ++t)
            if (s[t] && m.triVariant[t] == variant && (region < 0 || m.triRegion[t] == region)) ++c;
        return c;
    };
    size_t dmgTris = 0, stumpTris = 0, headTris = 0;
    for (size_t t = 0; t < nt; ++t) {
        dmgTris += m.triVariant[t] == 2 * kHead;
        stumpTris += m.triVariant[t] == 2 * kForearmL + 1;
        headTris += m.triVariant[t] < 0 && m.triRegion[t] == kHead;
    }
    CHECK_EQ(dmgTris, size_t(12));
    CHECK_EQ(stumpTris, size_t(12));
    CHECK(headTris > 0);
    // whole: no variant shown, every body triangle shown
    GamePose p = restPose(g);
    std::vector<char> s = shownTriangles(m, p);
    CHECK_EQ(count(s, 2 * kHead, -1) + count(s, 2 * kForearmL + 1, -1), size_t(0));
    CHECK_EQ(count(s, -1, int(kHead)), headTris);
    // the head wounded: its damage variant instead of its own
    p.wounded[kHead] = true;
    s = shownTriangles(m, p);
    CHECK_EQ(count(s, 2 * kHead, -1), size_t(12));
    CHECK_EQ(count(s, -1, int(kHead)), size_t(0));
    // the left forearm shot off: it and the hand hidden, the stump shown, the upper arm kept
    p = restPose(g);
    p.gone[kForearmL] = true;
    p.have[kForearmL] = p.have[kHandL] = false;
    s = shownTriangles(m, p);
    CHECK_EQ(count(s, -1, int(kForearmL)) + count(s, -1, int(kHandL)), size_t(0));
    CHECK(count(s, -1, int(kUpperArmL)) > 0);
    CHECK_EQ(count(s, 2 * kForearmL + 1, -1), size_t(12));
    // a hidden triangle is drawn degenerate
    const Fit fit = fitRig(m, g);
    std::vector<float> mats, out;
    CHECK(poseRig(m, fit, g, p, mats));
    skinRig(m, mats, out, &s, &p);
    bool degenerate = true, finite = true;
    for (size_t t = 0; t < nt; ++t) {
        for (size_t i = t * 9; i < t * 9 + 9; ++i) finite &= std::isfinite(out[i]);
        if (!s[t])
            for (int i = 0; i < 3; ++i) degenerate &= out[t * 9 + 3 + size_t(i)] == out[t * 9 + size_t(i)] && out[t * 9 + 6 + size_t(i)] == out[t * 9 + size_t(i)];
    }
    CHECK(degenerate && finite);
    // the head thrown (a falling piece 20 units to the side): its triangles go there, the chest's stay put
    p = restPose(g);
    std::vector<float> outWhole;
    CHECK(poseRig(m, fit, g, p, mats));
    skinRig(m, mats, outWhole);
    p.gone[kHead] = p.piece[kHead] = true;
    p.pos[kHead] = {20, 16.2f, 0};
    CHECK(poseRig(m, fit, g, p, mats));
    s = shownTriangles(m, p);
    CHECK_EQ(count(s, -1, int(kHead)), headTris);
    skinRig(m, mats, out, &s, &p);
    float headX = -1e9f, chestMove = 0;
    for (size_t t = 0; t < nt; ++t) {
        if (m.triVariant[t] >= 0) continue;
        if (m.triRegion[t] == kHead) headX = std::max(headX, out[t * 9]);
        if (m.triRegion[t] == kChest)
            for (size_t i = t * 9; i < t * 9 + 9; ++i) chestMove = std::max(chestMove, std::abs(out[i] - outWhole[i]));
    }
    CHECK_MSG(headX > 18.0f, "the head's triangles at x " + std::to_string(headX));
    CHECK_MSG(chestMove < 1e-3f, "the chest moved " + std::to_string(chestMove));
    // mod.ini: damage.<role> / stump.<role> = <node>
    ModPack mp;
    mp.dir = test::tempDir("rig_wounds_ini");
    ModPack::RigRepl rr;
    CHECK(parseRigLine(mp, rr, "damage.head", "Head_Wounded"));
    CHECK(parseRigLine(mp, rr, "stump.forearm_l", "ArmStump"));
    CHECK(rr.variants.count("damage.head") && rr.variants.at("damage.head") == "Head_Wounded");
    CHECK(rr.variants.count("stump.forearm_l"));
}

// h2body (2026-12-22): a mesh node `belt` (the cloth between two parts: HOTD2's waists, hems, skirts) belongs to no part: it
// stays drawn when the game swaps or shoots off the part its corners hang on
TEST(rig, belt_node)
{
    const GameSk gs = gameSkeleton();
    const GameRig g = gameRig(gs);
    TestRigOptions o;
    o.gun = true;   // (a box under hand_r in a node of its own: renamed below)
    const std::string f = writeRig(test::tempDir("rig_belt"), "b.gltf", o);
    std::string text;
    {
        std::ifstream in(f, std::ios::binary);
        text.assign(std::istreambuf_iterator<char>(in), {});
    }
    const size_t at = text.find("\"name\":\"gun\"");
    if (!CHECK(at != std::string::npos)) return;
    RigModel gun, m;
    std::string err;
    if (!CHECK_MSG(loadRig(f, RigOptions{}, g.forwardZ, gun, err), err)) return;
    text.replace(at, 12, "\"name\":\"belt\"");
    std::ofstream(f, std::ios::binary) << text;
    if (!CHECK_MSG(loadRig(f, RigOptions{}, g.forwardZ, m, err), err)) return;
    CHECK(m.triHeld.empty());
    const size_t nt = m.triRegion.size();
    CHECK_EQ(nt, gun.triRegion.size());
    size_t belt = 0;
    for (size_t t = 0; t < nt; ++t) {
        belt += m.triRegion[t] == kNoRole && gun.triRegion[t] == kHandR;
        CHECK(gun.triHeld[t] == (m.triRegion[t] == kNoRole));
    }
    CHECK_EQ(belt, size_t(12));
    GamePose p = restPose(g);
    p.gone[kHandR] = true;   // (shot off: the hand goes, the belt stays)
    const std::vector<char> s = shownTriangles(m, p);
    size_t kept = 0, hand = 0;
    for (size_t t = 0; t < nt; ++t) (m.triRegion[t] == kNoRole ? kept : hand) += s[t] && (m.triRegion[t] == kNoRole || m.triRegion[t] == kHandR);
    CHECK_EQ(kept, size_t(12));
    CHECK_EQ(hand, size_t(0));
}

// h2car (2026-12-22): the held gun. A mesh node named "gun" is the gun the rig holds: hidden while the game draws its empty
// hand on the part it hangs on (HOTD1's drivers in the opening car, its empty-hand moments), drawn with any other hand
// (HOTD1's gun hands: its own, the slide-back one); the hand itself and the rest of the body stay drawn
TEST(rig, held_gun)
{
    const GameSk gs = gameSkeleton();
    const GameRig g = gameRig(gs);
    TestRigOptions o;
    o.gun = true;
    const std::string f = writeRig(test::tempDir("rig_gun"), "g.gltf", o);
    RigModel m;
    std::string err;
    if (!CHECK_MSG(loadRig(f, RigOptions{}, g.forwardZ, m, err), err)) return;
    const size_t nt = m.triRegion.size();
    if (!CHECK_EQ(m.triHeld.size(), nt)) return;
    CHECK_EQ(m.heldRole, int(kHandR));
    CHECK(!m.anyVariant);
    size_t gun = 0, hand = 0;
    for (size_t t = 0; t < nt; ++t) {
        gun += m.triHeld[t] != 0;
        hand += !m.triHeld[t] && m.triRegion[t] == kHandR;
    }
    CHECK_EQ(gun, size_t(12));
    CHECK(hand > 0);
    auto shown = [&](const std::vector<char>& s, bool held) {
        size_t c = 0;
        for (size_t t = 0; t < nt; ++t) c += s[t] && (m.triHeld[t] != 0) == held;
        return c;
    };
    // the hand drawn with its own model: the gun and everything else drawn
    GamePose p = restPose(g);
    std::vector<char> s = shownTriangles(m, p);
    CHECK_EQ(shown(s, true), size_t(12));
    CHECK_EQ(shown(s, false), nt - 12);
    // the empty hand drawn there (the drivers'): the gun hidden, the hand and the body kept
    p.emptyHand = true;
    s = shownTriangles(m, p);
    CHECK_EQ(shown(s, true), size_t(0));
    CHECK_EQ(shown(s, false), nt - 12);
    // another gun hand (wounded: not the part's own model, not the empty one): the gun stays
    p = restPose(g);
    p.wounded[kHandR] = true;
    s = shownTriangles(m, p);
    CHECK_EQ(shown(s, true), size_t(12));
    // another part wounded (the head): the gun stays
    p = restPose(g);
    p.wounded[kHead] = true;
    s = shownTriangles(m, p);
    CHECK_EQ(shown(s, true), size_t(12));
    // a rig without a gun node: nothing held
    RigModel plain;
    if (!CHECK_MSG(loadRig(writeRig(test::tempDir("rig_gun_none"), "n.gltf", TestRigOptions{}), RigOptions{}, g.forwardZ, plain, err), err)) return;
    CHECK(plain.triHeld.empty() && plain.heldRole == kNoRole);
}

// rigfix (2026-12-20): bone roll. roll.<bone> = <degrees> turns a bone about its own rest way before it is laid on its
// part (the elbow stays where it is, the bone's sides turn); fold = on leaves straight limbs as they are
TEST(rig, bone_roll_and_fold)
{
    const GameSk gs = gameSkeleton();
    const GameRig g = gameRig(gs);
    const std::string f = writeRig(test::tempDir("rig_roll"), "r.gltf", TestRigOptions{});
    RigModel plain, rolled, folded;
    std::string err;
    RigOptions ro;
    ro.roll["upperarm_l"] = 90;
    RigOptions fo;
    fo.fold = true;
    if (!CHECK_MSG(loadRig(f, RigOptions{}, g.forwardZ, plain, err) && loadRig(f, ro, g.forwardZ, rolled, err) && loadRig(f, fo, g.forwardZ, folded, err), err)) return;
    const Fit fp = fitRig(plain, g), fr = fitRig(rolled, g), ff = fitRig(folded, g);
    std::vector<float> mp, mr, mf;
    CHECK(poseRig(plain, fp, g, restPose(g), mp) && poseRig(rolled, fr, g, restPose(g), mr) && poseRig(folded, ff, g, restPose(g), mf));
    const V3 a = bonePlace(plain, mp, kForearmL), b = bonePlace(rolled, mr, kForearmL);
    for (int c = 0; c < 3; ++c) CHECK_NEAR(a[size_t(c)], b[size_t(c)], 1e-3f);   // (the elbow kept)
    // the upper arm's matrix turned: the angle between the two is 90 degrees
    const int ub = plain.boneOfRole[kUpperArmL];
    float tr = 0;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) tr += mp[size_t(ub) * 12 + size_t(i * 3 + j)] * mr[size_t(ub) * 12 + size_t(i * 3 + j)];
    tr /= fp.k * fp.k;
    CHECK_NEAR(std::acos(std::clamp((tr - 1) / 2, -1.0f, 1.0f)) * 57.29578f, 90.0f, 0.5f);
    for (size_t i = 0; i < mp.size(); ++i) CHECK_NEAR(mp[i], mf[i], 1e-5f);   // (straight limbs: fold changes nothing)
    ModPack mpk;
    mpk.dir = test::tempDir("rig_roll_ini");
    ModPack::RigRepl rr;
    CHECK(parseRigLine(mpk, rr, "roll.bone_07", "-35.5") && parseRigLine(mpk, rr, "fold", "on"));
    CHECK(rr.fold && rr.roll.count("bone_07") && std::abs(rr.roll.at("bone_07") + 35.5f) < 1e-4f);
}

// rigchars (2026-12-20): mod.ini [character]: a rig mod's playable character (name, rig, group, base, hurt / death
// cries from the mod's sounds\ folder, typewriter place, the rig's own [rig] keys); a character's rig file replaces
// no one by its name in rig\; the cries' codes and files
TEST(rig, mod_characters)
{
    const fs::path root = test::tempDir("rig_chars");
    const fs::path mod = root / "jamesmod";
    fs::create_directories(mod / "rig");
    fs::create_directories(mod / "sounds");
    std::string err;
    CHECK(writeTestRig((mod / "rig" / "james.gltf").string(), TestRigOptions{}, err));
    std::ofstream(mod / "sounds" / "ow1.wav") << "x";
    std::ofstream(mod / "sounds" / "ow2.ogg") << "x";
    std::ofstream(mod / "sounds" / "down.wav") << "x";
    std::ofstream(mod / "mod.ini") << "[mod]\nname = James\n\n[character]\nname = James Taylor, AMS agent with a very long name\nrig = rig/james.gltf\n"
                                      "group = human\nbase = g\nhurt_sound = ow1.wav, ow2.ogg, missing.wav\ndeath_sound = down.wav\n"
                                      "typewriter = 1.2, 1.7, 1.4, 0, 20\nscale = 1.05\nroll.upperarm_l = 10\nreplaces = rogan\n\n"
                                      "[character]\nname = Nobody\n\n[character]\nrig = rig/james.gltf\n";
    const std::vector<ModPack> packs = findModPacks({root.string()});
    if (!CHECK_EQ(packs.size(), size_t(1))) return;
    const ModPack& p = packs[0];
    CHECK(p.rigs.empty());   // (the character's rig file replaces no one)
    if (!CHECK_EQ(p.chars.size(), size_t(1))) return;   // (no rig / no name: left out)
    const ModPack::CharDef& c = p.chars[0];
    CHECK(c.name == "James Taylor, AMS ag");   // (20 characters at most)
    CHECK(fs::path(c.rig).filename() == "james.gltf");
    CHECK(c.group == "human");
    CHECK_EQ(c.base, 2);
    if (CHECK_EQ(c.hurt.size(), size_t(2))) CHECK(fs::path(c.hurt[1]).filename() == "ow2.ogg");
    CHECK(fs::path(c.death).filename() == "down.wav");
    CHECK_NEAR(c.tw[0], 1.2f, 1e-6f);
    CHECK_NEAR(c.tw[4], 20.0f, 1e-6f);
    CHECK_NEAR(c.opt.scale, 1.05f, 1e-6f);
    CHECK(c.opt.roll.count("upperarm_l"));
    ModPack::CharDef bad;
    CHECK(!parseCharLine(p, bad, "group", "robot"));
    CHECK(!parseCharLine(p, bad, "base", "9"));
    CHECK(!parseCharLine(p, bad, "typewriter", "1, 2"));
    CHECK(parseCharLine(p, bad, "base", "sophie") && bad.base == 5);
    CHECK(parseCharLine(p, bad, "rig", "../outside.glb") && bad.rig.empty());
    // the cries: two hurt files in turn, the death cry the big one
    std::string f[3];
    game::modchars::cryFiles(c, f);
    CHECK(fs::path(f[0]).filename() == "ow1.wav" && fs::path(f[1]).filename() == "ow2.ogg" && fs::path(f[2]).filename() == "down.wav");
    CHECK(game::modchars::isCode(game::modchars::hurtCode(0) + 2) && !game::modchars::isCode(0xA01455u));
    CHECK_EQ(game::modchars::hurtCode(1), game::modchars::kCodeFirst + 4u);
}

// rigfix (2026-12-20): the limits hold a big pack: 32 replacing rigs and 58 characters (the HOTD2 pack), here 120
// character mods: every one in the list (after the player's own), each with its own cry codes, the rig keys apart
TEST(rig, many_characters)
{
    CHECK(kMaxRigs >= 128);
    CHECK(game::charmaker::kMaxCharacters >= 256);
    CHECK_EQ(port::Game<port::A>::kPmCustomCount, game::charmaker::kMaxCharacters);
    CHECK(game::modchars::kMaxChars >= 120);
    CHECK(rigKey(kMaxRigs - 1, kRigSlots - 1) < 0xF3400000u);   // (below hotd2fx's 0xF34xxxxx tasks)
    const fs::path root = test::tempDir("rig_many");
    std::string err;
    for (int i = 0; i < 120; ++i) {
        const fs::path mod = root / ("c" + std::to_string(i));
        fs::create_directories(mod / "rig");
        if (i == 0) CHECK(writeTestRig((mod / "rig" / "m.gltf").string(), TestRigOptions{}, err));
        else fs::copy_file(root / "c0" / "rig" / "m.gltf", mod / "rig" / "m.gltf");
        std::ofstream(mod / "mod.ini") << "[mod]\nname = C" << i << "\n\n[character]\nname = Char " << i << "\nrig = rig/m.gltf\n";
    }
    const std::vector<ModPack> packs = findModPacks({root.string()});
    CHECK_EQ(packs.size(), size_t(120));
    game::charmaker::library().list.clear();
    game::modchars::load(packs);
    CHECK_EQ(game::modchars::list().size(), size_t(120));
    size_t rigEntries = 0;
    for (const auto& e : game::charmaker::library().list) rigEntries += e.rigChar >= 0;
    CHECK_EQ(rigEntries, size_t(120));
    std::set<uint32_t> codes;
    for (int i = 0; i < 120; ++i)
        for (uint32_t k = 0; k < 3; ++k) {
            const uint32_t c = game::modchars::hurtCode(i) + k;
            CHECK(game::modchars::isCode(c));
            codes.insert(c);
        }
    CHECK_EQ(codes.size(), size_t(360));
    CHECK(!game::modchars::isCode(0xA01455u) && !game::modchars::isCode(0xA0FFFFu));
    game::modchars::load({});
    game::charmaker::library().list.clear();
}

// rigfix (2026-12-20): a rest that is not a body shape (the HOTD2 bosses: every joint angle 0, every limb along +x, both
// arms on one side): the names decide the sides, and the fit lays it on the game's own angles-0 rest (fromRest)
TEST(rig, angles0_rest_sides_by_name)
{
    struct B { const char* name; int parent; float x, y, z; };
    const B bs[] = {
        {"00_root", -1, 0, 16, 0}, {"01_chest", 0, 0, 16, 0}, {"02_head", 1, 4.5f, 16, 0},
        {"03_R_upperarm", 1, 2.4f, 15.9f, 2.4f}, {"04_R_forearm", 3, 5.9f, 15.9f, 2.4f}, {"05_R_hand", 4, 9.4f, 15.9f, 2.4f},
        {"06_L_upperarm", 1, 2.7f, 15.9f, -2.7f}, {"07_L_forearm", 6, 6.4f, 15.9f, -2.7f}, {"08_L_hand", 7, 10.4f, 15.9f, -2.7f},
        {"09_hips", 0, 0, 15.1f, 0}, {"10_R_thigh", 9, 1.9f, 15.1f, 1}, {"11_R_shin", 10, 7.3f, 15.1f, 1}, {"12_R_foot", 11, 14, 15.1f, 1},
        {"13_L_thigh", 9, 1.9f, 15.1f, -1}, {"14_L_shin", 13, 7.3f, 15.1f, -1}, {"15_L_foot", 14, 14, 15.1f, -1},
    };
    std::vector<RigBone> bones;
    for (const B& b : bs) {
        RigBone r;
        r.name = b.name, r.parent = b.parent, r.rest = {b.x, b.y, b.z};
        int d = 0;
        for (int p = b.parent; p >= 0; p = bs[p].parent) ++d;
        r.depth = float(d);
        bones.push_back(r);
    }
    std::vector<std::string> log;
    const std::vector<int> roles = mapBones(bones, std::vector<int>(bones.size(), 1), 1.0f, {}, log);
    const int want[] = {kNoRole, kChest, kHead, kUpperArmR, kForearmR, kHandR, kUpperArmL, kForearmL, kHandL,
                        kHips, kThighR, kShinR, kFootR, kThighL, kShinL, kFootL};
    for (size_t i = 0; i < bones.size(); ++i)
        CHECK_MSG(roles[i] == want[i], bones[i].name + " -> " + roleName(roles[i]) + ", want " + roleName(want[i]));
}

// rigfix (item 6): node by node (the bosses' and the creatures' trees): numbered bones on the game's nodes, the rest
// laid on the game's angles-0 rest, each matched bone at its node's drawn place and turn; unmatched ones follow
TEST(rig, node_by_node)
{
    // a game tree of 5 nodes (a root, a body, a bent limb of two, a tail), at rest
    GameSk gs;
    const float off[5][3] = {{0, 0, 0}, {0, 2, 0}, {1, 0, 0}, {2, 0, 0}, {0, 0, 1.5f}};
    const int par[5] = {-1, 0, 1, 2, 1};
    for (int i = 0; i < 5; ++i) {
        SkeletonNode s;
        s.model = i ? 0x200u + uint32_t(i) : 0;
        s.joint = i, s.parent = par[i];
        s.offset[0] = off[i][0], s.offset[1] = off[i][1], s.offset[2] = off[i][2];
        gs.sk.nodes.push_back(s);
        gs.cls.push_back(-1);
    }
    gs.sk.joints = 5;
    const GameRig g = buildGameRig(64, gs.sk, [](int) { return -1; });
    // the rig: the same tree twice the size (game space, as loadRig makes it), numbered names, and an extra end bone
    RigModel m;
    const char* names[6] = {"00_root", "01_body", "02_arm", "03_hand", "04_tail", "hand_end"};
    const int rpar[6] = {-1, 0, 1, 2, 1, 3};
    for (int i = 0; i < 6; ++i) {
        RigBone b;
        b.name = names[i], b.parent = rpar[i];
        b.rest = i < 5 ? V3{g.restPos[size_t(i)][0] * 2, g.restPos[size_t(i)][1] * 2, g.restPos[size_t(i)][2] * 2} : V3{8, 4, 0};
        m.bones.push_back(b);
        m.order.push_back(i);
    }
    m.boneOfRole.fill(-1);
    const Fit f = fitNodes(m, g);
    CHECK(f.nodeMode);
    CHECK_NEAR(f.k, 0.5f, 1e-4f);
    for (int i = 0; i < 5; ++i) CHECK_EQ(f.nodeOfBone[size_t(i)], i);
    CHECK_EQ(f.nodeOfBone[5], -1);
    // the game's rest drawn: every bone where its node is
    GamePose p;
    p.rotN.assign(5, M3{1, 0, 0, 0, 1, 0, 0, 0, 1});
    p.posN = g.restPos;
    p.haveN.assign(5, 1);
    std::vector<float> mats;
    CHECK(poseNodes(m, f, p, mats));
    auto place = [&](int b) {
        const float* q = &mats[size_t(b) * 12];
        const V3& r = m.bones[size_t(b)].rest;
        return V3{q[0] * r[0] + q[1] * r[1] + q[2] * r[2] + q[9], q[3] * r[0] + q[4] * r[1] + q[5] * r[2] + q[10], q[6] * r[0] + q[7] * r[1] + q[8] * r[2] + q[11]};
    };
    for (int b = 0; b < 5; ++b)
        for (int c = 0; c < 3; ++c) CHECK_NEAR(place(b)[size_t(c)], g.restPos[size_t(b)][size_t(c)], 1e-3f);
    CHECK_NEAR(place(5)[0], 4.0f, 1e-3f);   // (the end bone: half its rig place, from its parent)
    // the hand node turned 90 degrees about z and moved: its bone follows, the end bone with it
    p.rotN[3] = {0, -1, 0, 1, 0, 0, 0, 0, 1};
    p.posN[3] = {3, 5, 0};
    CHECK(poseNodes(m, f, p, mats));
    CHECK_NEAR(place(3)[0], 3.0f, 1e-3f);
    CHECK_NEAR(place(5)[0], 3.0f, 1e-3f);
    CHECK_NEAR(place(5)[1], 6.0f, 1e-3f);
    // nothing in common: no fit
    RigModel lone = m;
    for (RigBone& b : lone.bones) b.name = "bone";
    lone.bones.resize(3), lone.order.resize(3);
    CHECK(!fitNodes(lone, g).nodeMode);
}

// rigfix: attach.<bone> = <file>: an unskinned model hung on a bone (its points in the bone's space, weight 1 on it),
// after the rig's own triangles; an unknown bone is left out with a note
TEST(rig, attachments)
{
    const fs::path dir = test::tempDir("rig_attach");
    std::string err;
    CHECK(writeTestRig((dir / "m.gltf").string(), TestRigOptions{}, err));
    std::string bin(48, '\0');
    const float pos[9] = {0, 0, 0, 0.1f, 0, 0, 0, 0.1f, 0};
    const uint16_t idx[3] = {0, 1, 2};
    std::memcpy(&bin[0], pos, 36), std::memcpy(&bin[36], idx, 6);
    std::ofstream(dir / "t.bin", std::ios::binary).write(bin.data(), std::streamsize(bin.size()));
    std::ofstream(dir / "t.gltf") << "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],"
                                     "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1}]}],"
                                     "\"buffers\":[{\"byteLength\":48,\"uri\":\"t.bin\"}],"
                                     "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}],"
                                     "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
                                     "{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}]}";
    ImportModel plain, with;
    CHECK(readGltf((dir / "m.gltf").string(), plain, err, true));
    std::vector<std::string> notes;
    CHECK_MSG(readRigFile((dir / "m.gltf").string(), {{"head", (dir / "t.gltf").string()}, {"nobone", (dir / "t.gltf").string()}}, with, err, &notes), err);
    if (!CHECK_EQ(with.tris.size(), plain.tris.size() + 1)) return;
    const ImportModel::Tri& t = with.tris.back();
    CHECK_NEAR(t.p[0][1], 1.62f, 1e-4f);   // (the head bone's rest height)
    CHECK_NEAR(t.p[1][0] - t.p[0][0], 0.1f, 1e-4f);
    int head = -1;
    for (size_t j = 0; j < with.skin->joints.size(); ++j)
        if (with.skin->joints[j].name == "head") head = int(j);
    const ImportSkin::Corner& c = with.skin->corners.back();
    CHECK(head >= 0 && c.j[0] == head && c.w[0] == 1.0f);
    CHECK_EQ(with.skin->triNode.size(), with.tris.size());
    bool said = false;
    for (const std::string& n : notes) said |= n.find("nobone") != std::string::npos;
    CHECK(said);
    ModPack mp;
    mp.dir = dir.string();
    ModPack::RigRepl rr;
    CHECK(parseRigLine(mp, rr, "attach.07", "t.gltf") && rr.attach.size() == 1 && rr.attach[0].first == "07");
}

// rigfix: Big Head on a node-by-node body: the part drawn larger than the body's middle scale scales its bone
TEST(rig, node_big_head)
{
    GameSk gs;
    const float off[3][3] = {{0, 0, 0}, {0, 2, 0}, {1, 0, 0}};   // (two ways that are not parallel: fitNodes needs them)
    for (int i = 0; i < 3; ++i) {
        SkeletonNode s;
        s.model = 0x300u + uint32_t(i), s.joint = i, s.parent = i - 1;
        std::copy(off[i], off[i] + 3, s.offset);
        gs.sk.nodes.push_back(s);
        gs.cls.push_back(-1);
    }
    gs.sk.joints = 3;
    const GameRig g = buildGameRig(64, gs.sk, [](int) { return -1; });
    RigModel m;
    for (int i = 0; i < 3; ++i) {
        RigBone b;
        b.name = "0" + std::to_string(i) + "_n", b.parent = i - 1, b.rest = g.restPos[size_t(i)];
        m.bones.push_back(b);
        m.order.push_back(i);
    }
    m.boneOfRole.fill(-1);
    Fit f = fitNodes(m, g);
    if (!CHECK(f.nodeMode)) return;
    GamePose p;
    p.rotN.assign(3, M3{1, 0, 0, 0, 1, 0, 0, 0, 1});
    p.posN = g.restPos;
    p.haveN.assign(3, 1);
    p.scaleN = {1.0f, 1.0f, 2.0f};
    std::vector<float> mats;
    CHECK(poseNodes(m, f, p, mats));
    CHECK_NEAR(mats[1 * 12 + 4], f.k, 1e-4f);
    CHECK_NEAR(mats[2 * 12 + 4], 2 * f.k, 1e-4f);
}

// smooth: the rig's corner normals. A fold of 30 degrees is smoothed (both faces' mean), a 90-degree box edge stays
// hard; the test mannequin (boxes, no NORMAL in the file) gets made ones equal to its faces; skinning turns them with
// the bones (a turn times a size: the turn alone)
TEST(rig, smooth_normals)
{
    const float a = 30.0f * 3.14159265f / 180.0f;
    // two triangles on the shared edge (0,0,0)-(1,0,0): one flat (+y up), one tilted 30 degrees about x
    const std::vector<V3> fold = {{0, 0, 0}, {0, 0, 1}, {1, 0, 0}, {0, 0, 0}, {1, 0, 0}, {0, std::sin(a), -std::cos(a)}};
    std::vector<V3> n = smoothNormals(fold);
    // the flat face's normal is +y; the tilted one's (0, cos, sin) rotated: their mean on the shared corners
    CHECK_NEAR(n[0][0], 0.0f, 1e-4f);
    CHECK(n[0][1] > 0.95f && n[0][1] < 0.975f);   // (cos 15 degrees = 0.966)
    CHECK_NEAR(n[1][1], 1.0f, 1e-4f);              // (a corner only the flat face has: its own)
    for (int i = 0; i < 3; ++i) CHECK_NEAR(n[0][size_t(i)], n[3][size_t(i)], 1e-5f);
    // the same at 90 degrees, over the crease: each corner keeps its face's
    const std::vector<V3> box = {{0, 0, 0}, {0, 0, 1}, {1, 0, 0}, {0, 0, 0}, {1, 0, 0}, {0, -1, 0}};
    n = smoothNormals(box);
    CHECK_NEAR(n[0][1], 1.0f, 1e-4f);
    CHECK_NEAR(n[3][2], -1.0f, 1e-4f);
    // the same two in different groups (a wound variant): never smoothed together
    n = smoothNormals(fold, {0, 1});
    CHECK_NEAR(n[0][1], 1.0f, 1e-4f);

    const GameSk gs = gameSkeleton();
    const GameRig g = gameRig(gs);
    const std::string f = writeRig(test::tempDir("rig_smooth"), "s.gltf", TestRigOptions{});
    RigModel m;
    std::string err;
    if (!CHECK_MSG(loadRig(f, RigOptions{}, g.forwardZ, m, err), err)) return;
    if (!CHECK_EQ(m.bindN.size(), m.bind.size())) return;
    CHECK_EQ(m.madeNormals, m.bind.size());
    size_t outward = 0, tris = 0;
    for (size_t t = 0; t + 2 < m.bind.size(); t += 3) {
        const V3& p0 = m.bind[t];
        const V3 e1{m.bind[t + 1][0] - p0[0], m.bind[t + 1][1] - p0[1], m.bind[t + 1][2] - p0[2]};
        const V3 e2{m.bind[t + 2][0] - p0[0], m.bind[t + 2][1] - p0[1], m.bind[t + 2][2] - p0[2]};
        V3 fn{e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
        const float l = std::sqrt(fn[0] * fn[0] + fn[1] * fn[1] + fn[2] * fn[2]);
        if (l < 1e-9f) continue;
        ++tris;
        for (size_t k = 0; k < 3; ++k) {
            const V3& q = m.bindN[t + k];
            if ((q[0] * fn[0] + q[1] * fn[1] + q[2] * fn[2]) / l > 0.999f) ++outward;
        }
    }
    CHECK_EQ(outward, tris * 3);   // (boxes: every edge 90 degrees, each corner its face's normal)
    // every bone turned 90 degrees about z and sized 2: each normal turned the same, still unit
    std::vector<float> mats(m.bones.size() * 12, 0.0f);
    for (size_t b = 0; b < m.bones.size(); ++b) {
        float* q = &mats[b * 12];
        q[1] = -2, q[3] = 2, q[8] = 2, q[9] = 1, q[10] = 2, q[11] = 3;
    }
    std::vector<float> pos, nrm;
    skinRig(m, mats, pos, nullptr, nullptr, &nrm);
    if (!CHECK_EQ(nrm.size(), m.bind.size() * 3)) return;
    float worst = 0;
    for (size_t c = 0; c < m.bindN.size(); ++c) {
        const V3& b = m.bindN[c];
        const float want[3] = {-b[1], b[0], b[2]};
        for (int i = 0; i < 3; ++i) worst = std::max(worst, std::abs(nrm[c * 3 + size_t(i)] - want[i]));
    }
    CHECK(worst < 1e-4f);
    // without the normals asked for: none made
    std::vector<float> none{1, 2, 3};
    skinRig(m, mats, pos);
    RigModel bare = m;
    bare.bindN.clear();
    skinRig(bare, mats, pos, nullptr, nullptr, &none);
    CHECK(none.empty());
}

// rigqa (2026-12-21, QA #1: "lower jaws snap out of place on every HOTD2 rig body"): the neck blend (rig.cpp
// smoothJoints) takes only a true neck band, and the waist none. Three bones (hips, chest, head; glTF space, y up, +z
// the front) and boxes rigid on them. A: a HOTD2 head (its joint mid-head, the neck in the chest's mesh, the jaw below
// the joint in front): nothing of the head is blended (the old blend took every head corner below the joint: the
// jaw). B: a head whose mesh carries a neck tube under it, set in the chest's collar: the tube's lowest corners go to
// the chest, the jaw and the face stay on the head. Both: the chest's corners stay on the chest (no waist blend)
namespace {
void addBox(ImportModel& im, ImportSkin& sk, uint16_t bone, const float lo[3], const float hi[3])
{
    auto P = [&](int i) { return std::array<float, 3>{i & 1 ? hi[0] : lo[0], i & 2 ? hi[1] : lo[1], i & 4 ? hi[2] : lo[2]}; };
    static const int faces[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4},
                                     {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
    for (const auto& f : faces) {
        ImportModel::Tri t{};
        for (int k = 0; k < 3; ++k) {
            const auto p = P(f[k]);
            std::copy(p.begin(), p.end(), t.p[k]);
            sk.corners.push_back(ImportSkin::Corner{{bone, 0, 0, 0}, {1, 0, 0, 0}});
        }
        im.tris.push_back(t);
    }
}
ImportModel headRig(bool neckTube)
{
    ImportModel im;
    auto sk = std::make_shared<ImportSkin>();
    const char* names[3] = {"hips", "chest", "head"};
    const float y[3] = {10, 12, 16};
    for (int i = 0; i < 3; ++i) {
        ImportSkin::Joint j;
        j.name = names[i], j.node = i, j.parent = i - 1;
        for (int k = 0; k < 16; ++k) j.rest[k] = j.local[k] = k % 5 == 0 ? 1.0f : 0.0f;
        j.rest[13] = y[i];
        sk->joints.push_back(j);
    }
    const float hipsLo[3] = {-1.2f, 8.5f, -0.7f}, hipsHi[3] = {1.2f, 11, 0.7f};
    addBox(im, *sk, 0, hipsLo, hipsHi);
    // the chest: up to the neck's top when the head has no neck (HOTD2: the neck in the chest's mesh), else to the
    // shoulders with a collar round the neck's foot
    const float chestLo[3] = {-1.5f, 11, -0.7f}, chestHi[3] = {1.5f, neckTube ? 14.6f : 15.6f, 0.7f};
    addBox(im, *sk, 1, chestLo, chestHi);
    if (neckTube) {
        const float collarLo[3] = {-0.5f, 14.3f, -0.5f}, collarHi[3] = {0.5f, 15.0f, 0.5f};
        addBox(im, *sk, 1, collarLo, collarHi);
    }
    const float skullLo[3] = {-0.8f, 15.8f, -0.8f}, skullHi[3] = {0.8f, 17.6f, 1.0f};
    addBox(im, *sk, 2, skullLo, skullHi);
    const float jawLo[3] = {-0.5f, 15.0f, 0.5f}, jawHi[3] = {0.5f, 15.8f, 1.2f};   // the jaw, the chin: below the joint, in front
    addBox(im, *sk, 2, jawLo, jawHi);
    if (neckTube) {
        const float neckLo[3] = {-0.3f, 14.6f, -0.3f}, neckHi[3] = {0.3f, 15.8f, 0.3f};
        addBox(im, *sk, 2, neckLo, neckHi);
    }
    im.skin = sk;
    return im;
}
} // namespace

TEST(rig, neck_band_spares_the_jaw)
{
    for (const bool tube : {false, true}) {
        const ImportModel im = headRig(tube);
        RigModel m;
        std::string err;
        if (!CHECK_MSG(buildRig(im, RigOptions{}, kGameForwardZ, m, err), err)) return;
        const int head = m.boneOfRole[kHead], chest = m.boneOfRole[kChest];
        if (!CHECK(head >= 0 && chest >= 0)) return;
        // per corner: its weight on the chest (game space: y up as in the file)
        size_t faceMoved = 0, neckLow = 0, neckLowOnChest = 0, headCorners = 0, chestMoved = 0;
        for (size_t c = 0; c < m.corners.size(); ++c) {
            if (m.fileBone[c] == chest) chestMoved += m.corners[c].j[0] != chest || m.corners[c].w[0] < 0.99f;
            if (m.fileBone[c] != head) continue;
            ++headCorners;
            float onChest = 0;
            for (int k = 0; k < 4; ++k)
                if (m.corners[c].j[k] == chest) onChest += m.corners[c].w[k];
            const V3& p = m.bind[c];
            const bool neck = tube && std::abs(p[0]) <= 0.31f && std::abs(p[2]) <= 0.31f && p[1] < 15.7f;
            if (neck && p[1] < 14.7f) ++neckLow, neckLowOnChest += onChest > 0.99f;
            if (!neck && onChest > 0) ++faceMoved;   // (the skull, the jaw, the chin: on the head alone)
        }
        CHECK(headCorners > 0);
        CHECK_EQ(faceMoved, size_t(0));
        CHECK_EQ(chestMoved, size_t(0));
        if (tube) {
            CHECK(neckLow > 0);
            CHECK_EQ(neckLowOnChest, neckLow);   // (the tube's lowest corners: fully the chest's)
            CHECK(m.neckStub > 0);
        } else {
            CHECK_EQ(m.neckStub, size_t(0));
            CHECK(m.bandsRefused >= 1);
        }
    }
}

// further damage stages: the mesh shown for a step of the game's damage (the stage or the highest full one below it, the
// torn-short one for a short part, the empty one for the game's other model of the part)
TEST(rig, damage_stage_pick)
{
    constexpr unsigned one = 1u << 1, two = 1u << 2, three = 1u << 3, shortOne = 1u << kStageShort, empty = 1u << kStageEmpty;
    CHECK_EQ(damageStage(0, 2, false), 0);
    CHECK_EQ(damageStage(one, 0, false), 1);
    CHECK_EQ(damageStage(one, 3, false), 1);
    CHECK_EQ(damageStage(one | two | three, 1, false), 1);
    CHECK_EQ(damageStage(one | two | three, 2, false), 2);
    CHECK_EQ(damageStage(one | two | three, 5, false), 3);
    CHECK_EQ(damageStage(one | shortOne, 2, false), 1);   // (a full part never takes the short mesh)
    CHECK_EQ(damageStage(one | shortOne, 1, true), int(kStageShort));
    CHECK_EQ(damageStage(one | two, 1, true), 2);         // (no short mesh: the highest full one)
    CHECK_EQ(damageStage(shortOne, 1, false), 0);
    CHECK_EQ(damageStage(empty | shortOne, 0, false), int(kStageEmpty));
    CHECK_EQ(damageStage(empty | shortOne, 1, true), int(kStageShort));
}

// a chest's third stage (blown apart) only with the head off
TEST(rig, chest_third_stage_waits_for_the_head)
{
    RigModel m;
    m.triRegion = {kChest, kChest};
    m.triVariant = {2 * kChest, 2 * kChest};
    m.triStage = {2, 3};
    m.stages[kChest] = uint8_t((1u << 2) | (1u << 3));
    m.boneOfRole.fill(-1);
    GamePose p;
    p.wounded[kChest] = true;
    p.woundStep[kChest] = 3;
    CHECK(shownTriangles(m, p) == std::vector<char>({1, 0}));
    p.gone[kHead] = true;
    CHECK(shownTriangles(m, p) == std::vector<char>({0, 1}));
}

// skipHidden (the hidden triangles not skinned, for a caller that does not send them): the shown ones exactly as without it
TEST(rig, skin_skips_hidden_triangles)
{
    const GameSk gs = gameSkeleton();
    const GameRig g = gameRig(gs);
    TestRigOptions o;
    o.variants = true;
    const std::string f = writeRig(test::tempDir("rig_skip"), "w.gltf", o);
    RigModel m;
    std::string err;
    if (!CHECK_MSG(loadRig(f, RigOptions{}, g.forwardZ, m, err), err)) return;
    GamePose p = restPose(g);
    p.wounded[kHead] = true;
    const std::vector<char> shown = shownTriangles(m, p);
    std::vector<float> mats, full, fullN, skip, skipN;
    if (!CHECK(poseRig(m, fitRig(m, g), g, p, mats))) return;
    skinRig(m, mats, full, &shown, &p, &fullN);
    skinRig(m, mats, skip, &shown, &p, &skipN, true);
    if (!CHECK_EQ(skip.size(), full.size()) || !CHECK_EQ(skipN.size(), fullN.size())) return;
    size_t hidden = 0, differ = 0, left = 0;
    for (size_t t = 0; t < shown.size(); ++t)
        for (size_t i = t * 9; i < t * 9 + 9; ++i) {
            if (shown[t]) differ += skip[i] != full[i] || (!skipN.empty() && skipN[i] != fullN[i]);
            else left += skip[i] != 0 || (!skipN.empty() && skipN[i] != 0);
            hidden += !shown[t];
        }
    CHECK(hidden > 0);
    CHECK_EQ(differ, size_t(0));
    CHECK_EQ(left, size_t(0));
}

TEST(mods, gltf_see_through_color_keeps_its_alpha)
{
    // user 12-27 (Franklin's lilac patches): an untextured BLEND material's baseColorFactor alpha was lost
    namespace fs = std::filesystem;
    const fs::path dir = fs::path(hotd::test::tempDir("gltf_alpha"));
    fs::create_directories(dir);
    const float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    std::ofstream(dir / "a.bin", std::ios::binary).write(reinterpret_cast<const char*>(pos), sizeof pos);
    std::ofstream(dir / "m.gltf") << "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],"
                                     "\"materials\":[{\"name\":\"c\",\"alphaMode\":\"BLEND\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.7,0.7,0.9,0.4]}}],"
                                     "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"material\":0}]}],"
                                     "\"buffers\":[{\"byteLength\":36,\"uri\":\"a.bin\"}],\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36}],"
                                     "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"}]}";
    ImportModel m;
    std::string err;
    CHECK_MSG(readGltf((dir / "m.gltf").string(), m, err), err);
    if (!CHECK_EQ(m.mats.size(), size_t(1))) return;
    if (!CHECK(m.mats[0].image != nullptr)) return;
    CHECK_EQ(int(m.mats[0].image->rgba[3]), 102);   // (0.4)
    CHECK_EQ(int(m.mats[0].image->rgba[2]), 230);   // (its color in the picture,
    CHECK_EQ(m.mats[0].kd[2], 1.0f);                //  not a second time)
}

// a chest blown apart (its third stage, the head off with it) no longer reaches the neck or the arms: their stumps would
// hang in the air (the neck's: hair and chin)
TEST(rig, a_blown_chest_has_no_stump_of_the_head_in_the_air)
{
    RigModel m;
    m.bones.resize(2);
    m.bones[0].parent = -1, m.bones[1].parent = 0;
    m.boneRegion = {kChest, kHead};
    m.boneOfRole.fill(-1);
    m.boneOfRole[kChest] = 0, m.boneOfRole[kHead] = 1;
    m.triRegion = {kChest, kHead};
    m.triVariant = {-1, 2 * kHead + 1};
    m.stages[kChest] = 1u << 1 | 1u << 2 | 1u << 3;
    GamePose p;
    p.gone[kHead] = true;
    CHECK_EQ(int(shownTriangles(m, p)[1]), 1);   // (the head off a whole chest: its stump)
    p.wounded[kChest] = true, p.woundStep[kChest] = 2;
    CHECK_EQ(int(shownTriangles(m, p)[1]), 1);
    p.woundStep[kChest] = 3;
    CHECK_EQ(int(shownTriangles(m, p)[1]), 0);
}
