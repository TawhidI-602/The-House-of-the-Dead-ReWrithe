// Rig swaps (rigswap, 2026-12-19; docs/rigged_characters.md). HIGHLY EXPERIMENTAL. A mod's ONE rigged glTF / GLB (a
// skin: joints + weights) replaces a whole human-bodied character, driven by the game's own animation:
//  - the rig's bones are matched to the game's part roles (hips, chest, head, arms, legs ...) by name (ReWrithe's own
//    standard names, Mixamo, Rigify, Unity humanoid, Biped / GTA, VRM ...), then by the skeleton's shape (the legs branch
//    down from the hips, the arms sideways from the chest), then by the mod.ini's joint.<bone> = <role> lines;
//  - each frame (renderer only, after the game frame) every mapped bone takes its game part's rotation, measured from
//    the part's rest pose and aligned to the bone's own rest direction (T pose, A pose: both fine); the hips take the
//    game hips' place; the rest follow their parents; the mesh is skinned on the CPU (4 weights a vertex; a vertex on
//    several bones by dual quaternions, rigeng2).
// Nothing here reads or writes game state: the hit areas, damage and scores stay the game's.
// Row-major 3 x 3 rotations applied as r * v (as Xform / the view's M34); the game's space (x right, y up, z forward,
// left-handed).
#pragma once

#include "assets/arcade_anim.h"
#include "assets/model_import.h"

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace hotd::rig {

inline constexpr char kLogProblem = '!';   // first character of a ImportSkin::log line that is a real problem, not information

// the part roles. The standard ("game ready") bone names are roleName(); L = the character's own left
enum Role : int {
    kHips, kSpine, kChest, kNeck, kHead,
    kShoulderL, kUpperArmL, kForearmL, kHandL,
    kShoulderR, kUpperArmR, kForearmR, kHandR,
    kThighL, kShinL, kFootL, kToeL,
    kThighR, kShinR, kFootR, kToeR,
    kCoatL, kCoatR,   // the players' family: the coat tails / skirt (the two class-0 nodes under the hips)
    kRoles
};
constexpr int kNoRole = -1;
const char* roleName(int role);                 // "hips", "upperarm_l" ... ("" out of range)
// a standard name, a role alias (upper_arm.L, LeftUpLeg ...) or "none" -> role; -2 "none"; -1 not understood
int roleFromText(const std::string& text);
// the role a bone name says by itself (name heuristics; kNoRole: none / ignored / unknown). side: -1 none, 0 L, 1 R
// (the role returned is the L one when the name has a side, the caller swaps to R)
int nameRole(const std::string& boneName, int& side);

// the way the game's human-bodied skeletons face in their own space (+1: +z): GameRig::forwardZ of every one of them
// (rigswap's module check); --rig-template, which has no game files, goes by it
constexpr float kGameForwardZ = 1.0f;

using M3 = std::array<float, 9>;
using V3 = std::array<float, 3>;

// ---- the game's side: one creature type's skeleton by role (from its skeleton and part classes) ----
struct GameRig {
    int type = -1;
    std::vector<int> roleOfNode;                // per skeleton node, kNoRole if none
    std::array<int, kRoles> nodeOfRole;         // -1 none
    std::vector<V3> restPos;                    // per node, body space (every joint angle 0: NOT a body shape, every
                                                // part's own x along its limb; rigswap measured it, docs/rigged_characters.md)
    // the reference pose: a standing frame of one of the family's own motions (creature space), each part's rotation and
    // place; the rig's rest pose is laid onto it
    std::vector<M3> standRot;
    std::vector<V3> standPos;
    int standMotion = -1;
    V3 up{0, 1, 0}, fwd{0, 0, 1}, right{1, 0, 0};   // the standing body's axes (creature space; right = up x fwd)
    std::array<V3, kRoles> dir;                 // standing direction to its next role (0: none)
    float legLength = 0;                        // thigh -> shin -> foot
    float forwardZ = 1;                         // (kept 1: the rig's own space faces +z)
    bool ok = false;                            // hips, chest and head found
};
// classOf(joint): the part class (the role table's byte 3; CreatureAnimations::partClass). stand: the reference pose
// (per node, creature space; null: the rest pose is a standing one, as the tests' skeletons)
GameRig buildGameRig(int type, const Skeleton& sk, const std::function<int(int)>& classOf, const std::vector<Xform>* stand = nullptr);
// the same from the game's tables: the reference pose found among the type's motions (frame 1 of the first where the
// legs hang straight from the hips and the head is above: a standing frame)
GameRig buildGameRig(const CreatureAnimations& anim, int type);
// rigeng2: that standing frame's search alone (prefix: only the motions whose name starts with it, ownMotionPrefix); false:
// no standing frame
bool standingFrame(const CreatureAnimations& anim, int type, const char* prefix, int& motion, int& frame);
// rigeng2: how far (degrees) one frame holds the head on the chest from the mean over the type's own motions
// (ownMotionPrefix; else the family's): ~0 for a frame of its own, ~97 for Dr. Curien held in another type's frame. -1: no
// head / chest
float headOffOwnMeanDeg(const CreatureAnimations& anim, int type, int motion, int frame);
// creature space -> the rig's game space (up +y, front +z): the standing body's axes laid on those
M3 creatureToRig(const GameRig& g);
// the human-bodied families rigswap covers: the players' 20-node tree and the zombies' 18-node tree
bool humanBodied(const Skeleton& sk, const std::function<int(int)>& classOf);

// ---- the mod's side ----
struct RigOptions {
    float scale = 1;                            // x the automatic size (leg length to the game's)
    float rotation[3] = {0, 0, 0};              // degrees, applied after the glTF -> game conversion
    std::map<std::string, std::string> joints;  // bone name (lower case) -> role text (mod.ini joint.<bone> = <role>)
    // rigfix (wounds): "damage.<role>" / "stump.<role>" -> the mesh node holding that variant (mod.ini damage.<role> =
    // <node>); nodes named damage_<role> / stump_<role> are found without a line
    std::map<std::string, std::string> variants;
    // rigfix (bone roll): roll.<bone> = <degrees> (bone lower case): the bone turned that far about its own rest way
    // before it is laid on its part; fold: a limb bent in the rest (both the rig's and the game's by 15 degrees or more)
    // rolled so it bends in the game limb's plane (mod.ini fold = on)
    std::map<std::string, float> roll;
    bool fold = false;
    // portraitfix: false (mod.ini joint_blend = off): the file's own weights at the neck and the waist (no smoothJoints):
    // for a rig whose head the game places away from its chest's top (the recap Rogan / G), where a blended neck tore off
    bool blend = true;
    std::vector<ModAttach> attach;   // rigfix: attach.<bone> = <file> (readRigFile)
};
struct RigBone {
    std::string name;
    int parent = -1;
    int role = kNoRole;
    V3 rest{};                                  // rest position, game space (before the auto scale)
    float depth = 0;                            // bones from the root (ties)
};
struct RigModel {
    std::string file;
    std::vector<RigBone> bones;
    std::vector<int> order;                     // the bones parents first
    std::array<int, kRoles> boneOfRole;
    M3 conv{};                                  // glTF -> game space (handedness, facing, mod.ini rotation; no scale)
    float userScale = 1;
    bool ownSize = false;                       // its file is in the game's units (HOTD2's are): never stretched to longer legs (ownHeight)
    std::vector<float> roll;                    // rigfix: per bone, degrees about its rest way (mod.ini roll.<bone>)
    bool fold = false;                          // rigfix: mod.ini fold = on
    std::vector<V3> bind;                       // per corner, game space (conv applied, unscaled)
    // smooth: per corner its normal at rest (game space, unit; the bind's order): the file's NORMAL turned by conv, else
    // made from the rest mesh (the faces around the same point within 60 degrees of the corner's own). skinRig turns them
    std::vector<V3> bindN;
    size_t madeNormals = 0;                     // corners whose normal was made (their triangle had no NORMAL)
    std::vector<ImportSkin::Corner> corners;
    // the mapping as chosen (one line each, mod.ini-ready). Lines are information; a line that starts with kLogProblem is a real problem
    // (a bad override, an attachment left out) and is shown as PROBLEM: in mods.log, the others as INFO:
    std::vector<std::string> log;
    std::vector<std::string> unmapped;          // bones that follow their parent
    std::shared_ptr<const ImportSkin> skin;     // (step 2: the file's clips)
    bool facingTurned = false;                  // its toes pointed backward: turned 180 degrees
    // rigfix (wounds): per bone its region (the role of the nearest driven bone at or above it; kNoRole above the
    // hips); per triangle its region (most of its corners') and its variant (-1: the body; else 2 x role + 0 damage /
    // 1 stump: shown in place of that role's region when the game swaps that part)
    std::vector<int> boneRegion, triRegion, triVariant;
    std::vector<uint32_t> triLoop;              // fxanim: per triangle 0, or count << 16 | frame (ImportSkin::triLoop); empty: none
    std::vector<uint32_t> bandTris;             // rigeng2: the triangles with a corner on 2+ bones (the blend bands)
    std::array<bool, kRoles> hasDamage{}, hasStump{};
    // further damage stages (mesh nodes damage2_<role>, damage3_<role>, damageshort_<role>): per triangle of a damage
    // variant its stage (1: damage_<role>, 2, 3, kStageShort: the part torn short); per role the stages there are
    // (bit s = stage s)
    std::vector<uint8_t> triStage;
    std::array<bool, 2> armLoose{};             // rig_loose.h: the left / right upper arm hangs in the air beside the chest's third stage
    std::vector<uint8_t> triLoose;              // rig_loose.h: per triangle of a stump the looks of its parent it would hang in the air over; empty: none
    std::array<uint8_t, kRoles> stages{};
    bool anyVariant = false;
    // h2car (held gun): per triangle 1 when it is the held gun (a mesh node named `gun`): hidden while the game draws the
    // part it hangs on (heldRole: its region) with its empty hand (GamePose::emptyHand: HOTD1's drivers, its empty-hand
    // moments); empty: none
    std::vector<char> triHeld;
    int heldRole = kNoRole;
    // a held gun that comes with a hand round it (an attach. file named `grip`): per triangle 1 for the part's own hand, which is
    // shown only while that is not; empty: none
    std::vector<char> triBare;
    // rigfix: the corners blended toward the chest at the neck (rigidly skinned rigs: see rig.cpp smoothJoints)
    size_t smoothed = 0;
    size_t neckStub = 0;                        // of those, the head's neck band (rigqa: all of them; the waist is never blended)
    size_t bandsRefused = 0;                    // rigqa: 1: the head left rigid (its mesh's lowest part no neck set in the collar)
    std::vector<int> fileBone;                  // rigqa: per corner its own bone in the file (-1: spread over several), before the blend
};
// a role's region parent (the role whose region holds it: forearm -> upperarm -> chest -> hips ...); kNoRole: none
int regionParent(const RigModel& rig, int role);
// a bone list's roles: names, then the shape, then the overrides. forwardZ: the game's facing (sides by place).
// weighted: per bone, how many corners it holds most (the head is the bulk at the top of the neck chain). Returns the
// roles per bone and writes the decisions to log
std::vector<int> mapBones(const std::vector<RigBone>& bones, const std::vector<int>& weighted, float forwardZ,
                          const std::map<std::string, std::string>& overrides, std::vector<std::string>& log);
// (kStageEmpty: not a damage step, the game's other model of the part: a weapon hand after the throw; node empty_<role>)
constexpr int kStageShort = 4, kStageEmpty = 5;
// the damage mesh a rig shows for a part (have: RigModel::stages bits; step: GamePose::woundStep): the stage of the
// step or the highest full one below it; a short part its short mesh, without one the highest full; step 0 (none of the
// game's damage models) the empty mesh if there is one; 0: none (the part's own mesh stays)
int damageStage(unsigned have, int step, bool isShort);
// load a rigged file for the game's facing: the skin, the mapping, the conversion. False with err: refused (no skin,
// too many joints, no hips, no triangles ...)
bool loadRig(const std::string& file, const RigOptions& opt, float forwardZ, RigModel& out, std::string& err);
// rigfix: a rig file and its attach.<bone> = <file> models (unskinned, each hung on that bone rigidly: its points in the
// bone's own space, weight 1 on it): the rig's triangles then the attachments', as the mods' build makes the mesh too
// menulag: read once per process (the files' sizes and times key it; any thread); forgetRigFiles drops what was read
bool readRigFile(const std::string& file, const std::vector<ModAttach>& attach, ImportModel& im,
                 std::string& err, std::vector<std::string>* notes = nullptr);
void forgetRigFiles();
// menulag: the rig files the On mods name (main, when the mods are applied): warmRigFiles reads them into that cache (a
// view's prepare, on its worker), so the view's GL part on the main thread finds them read. Entries no longer listed go
struct RigFileJob { std::string file; std::vector<ModAttach> attach; };
void setRigWarmList(std::vector<RigFileJob> jobs);
void warmRigFiles();
// a model already read (tests): the same as loadRig after the file
bool buildRig(const ImportModel& im, const RigOptions& opt, float forwardZ, RigModel& out, std::string& err);

// ---- per body, per frame ----
// the game's drawn parts of one body this frame: per role, the part's world rotation (its axes, scale removed) and place
struct GamePose {
    std::array<bool, kRoles> have{};
    std::array<M3, kRoles> rot{};
    std::array<V3, kRoles> pos{};
    float scale = 1;                            // the body's own scale (the parts' axis length)
    // rigfix (wounds): the game's damage swaps this frame. wounded: the part drawn with another model than its own (a
    // _dam model); gone: the part not drawn (shot off); piece: a gone part drawn by the game's falling piece (a severed
    // head): rot / pos then hold the piece's and the rig's part is drawn there, cut from the body
    std::array<bool, kRoles> wounded{}, gone{}, piece{};
    // the wound's stage: the game's damage step of a wounded (or thrown) part (1 first; 0 not known: drawn as 1) and
    // whether the game's model of that step is the part torn short
    std::array<uint8_t, kRoles> woundStep{};
    std::array<bool, kRoles> woundShort{};
    // h2car (held gun): the part the rig's gun hangs on (RigModel::heldRole) drawn with the game's empty hand: the gun hidden
    bool emptyHand = false;
    // rigfix (Big Head): each part's drawn scale (its axes' mean length; 0: not known). A part more than 2 % larger or
    // smaller than the hips (the Big Head mod's head) scales its bone and the ones below it
    std::array<float, kRoles> partScale{};
    // rigfix (node mode): per game skeleton node its drawn turn (scale removed) and place (have: drawn this frame)
    std::vector<M3> rotN;
    std::vector<V3> posN;
    std::vector<char> haveN;
    std::vector<float> scaleN;                  // rigfix: per node its drawn scale (Big Head: the head larger)
};
// fxanim: the loop attachments' triangles of other frames than counter mod count hidden (shown sized to the rig's
// triangles, 1 where unset). Nothing without loops
void hideLoopFrames(const RigModel& rig, uint64_t counter, std::vector<char>& shown);
// a corner's skinning for this frame's damage: per triangle, shown (true) or hidden (a degenerate triangle)
// (the body's triangles of a gone part's region hidden unless a piece holds it; a wounded part's region hidden when the
// rig has its damage variant, the variant shown; a gone part's stump shown; h2car: the held gun hidden while its part is
// drawn with the game's empty hand)
std::vector<char> shownTriangles(const RigModel& rig, const GamePose& pose);
// the retarget fitted to one (rig, game type) pair: per role the rest-alignment rotation and the size
struct Fit {
    std::array<M3, kRoles> align{};             // the rig bone's rest direction turned onto the game part's (standing)
    M3 B{};                                     // the rig's game space -> creature space (creatureToRig transposed)
    float k = 1;                                // rig -> game size (leg lengths) x the mod's scale
    bool fromRest = false;                      // rigfix: the rig's rest is the angles-0 pose: laid on the game's rest (every part unturned)
    bool nodeMode = false;                      // rigfix: matched node by node (fitNodes): nodeOfBone
    std::vector<int> nodeOfBone;                // per rig bone, its game skeleton node (-1 none)
    std::vector<float> spineShare;              // per bone between the hips and the chest: its share of the way (-1: none)
    std::vector<float> neckShare;               // the same between the chest and the head
    std::vector<char> aboveHips;                // per bone: an ancestor of the hips (or another root): placed from the hips
};
Fit fitRig(const RigModel& rig, const GameRig& game);
// a body whose right hand model is built a quarter turn off its arm, along -y: Rogan, G, Sophie (alive and zombie), Dr. Curien,
// the researchers; every other body's hands lie along the arm
bool personRightHand(int type);
// the height that undoes the fit's stretch (growPose, about the feet): a body with shorter legs than the game's (HOTD2's Amy, Bob,
// Samson, the little ones, Zeal) was drawn larger all over until its legs were as long (user 2027-01-01: "i dont want that
// stretching", "any non traditional characters" either). 1: none
float ownHeight(const RigModel& rig, const Fit& fit);
// rigqa: the size factor that gives the rig the game body's hips -> head height instead of its leg length (the fit's k
// times it): for a body whose legs are hidden and whose head must sit where the game's does (the opening car's seats).
// Measured on the game's standing frame and the rig's rest; 1 when either lacks the hips, the head or a leg
float torsoScale(const RigModel& rig, const GameRig& game);
// rigfix (item 6, families that are not human-bodied: the bosses, the creatures): node by node. Each rig bone is matched
// to one game skeleton node (its name's leading number, "07_node", else the bone's order when the counts agree;
// mod.ini node.<bone> = <node> wins), its rest laid on the game's angles-0 rest; each frame a matched bone takes its
// node's drawn turn and place. nodeMode false: nothing matched
Fit fitNodes(const RigModel& rig, const GameRig& game, const std::map<std::string, int>& overrides = {});
bool poseNodes(const RigModel& rig, const Fit& fit, const GamePose& pose, std::vector<float>& mats);
// the bones' skinning matrices (12 floats each: row-major 3 x 3 with the size, then the place) for this pose. False:
// the pose has no hips (nothing to place the rig by)
bool poseRig(const RigModel& rig, const Fit& fit, const GameRig& game, const GamePose& pose, std::vector<float>& mats);
// step 2: the rig posed by one of its own clips at `time` (seconds; held at the ends) instead of by the game's parts:
// the clip's bones in the rig's own space, turned by bodyRot (the game body's rotation), sized by k, its hips put at
// hipsPos (the game's drawn hips). The same matrices poseRig gives (skinRig takes them)
void poseClip(const RigModel& rig, const ImportSkin::Clip& clip, float time, const M3& bodyRot, const V3& hipsPos, float k,
              std::vector<float>& mats);
// galanim: the rig's hips bone's place in the rig's game space (conv applied, unscaled, unturned) when `clip` (null: the
// rest pose) is at `time`; (0, 0, 0) when it has no hips. The Gallery keeps a clip in place with it (the ground
// travel taken out, the hips' rise and fall kept)
V3 clipHips(const RigModel& rig, const ImportSkin::Clip* clip, float time);
// galanim: the way the rig's hips face in `clip` at `time`, in the rig's game space (+z: as at rest). The Gallery turns a
// clip by its first frame's facing so it starts facing the front (the HOTD2 clips start turned round)
V3 clipFacing(const RigModel& rig, const ImportSkin::Clip* clip, float time);
// h2front (user 2026-12-22: "with hotd2 animations they slant forward"): the turn poseClip's bodyRot needs for the rig's
// own clip standing by itself (the Gallery): only the fit's heading (the way it turns the rig's front, round the
// vertical), then the clip's first frame turned to face it. The fit's lean is left out: a clip is upright in its own
// file, B lays the rig's rest on the HOTD1 body's angles-0 rest, whose hips lean (22 degrees on Rogan's)
M3 clipBody(const RigModel& rig, const Fit& fit, const ImportSkin::Clip& clip);
// galanim: the corners' weights for the rig's own clips: corners held by the hips alone below the thighs' tops (a skirt's
// or a coat's panels, rigid on the hips in the HOTD2 models) blended toward the thighs, more the lower they hang, each
// side to its own thigh (the middle half each), so a bent leg takes the panel with it instead of passing through it.
// Everything else as rig.corners
std::vector<ImportSkin::Corner> legFollowCorners(const RigModel& rig);
// every corner's place (3 floats a corner, game world space). shown (rigfix): per triangle; a hidden one is drawn
// degenerate (its corners on one point), and a shown body triangle drops its weights on the bones of a cut-off region
// (the severed piece's), so nothing stretches between the body and the piece. normals (smooth): each corner's normal
// too (3 floats, unit): bindN turned by the same weighted bones (each bone's inverse transpose, its size taken out);
// cleared when the rig has no bindN
void skinRig(const RigModel& rig, const std::vector<float>& mats, std::vector<float>& out, const std::vector<char>* shown = nullptr,
             const GamePose* pose = nullptr, std::vector<float>* normals = nullptr, bool skipHidden = false);
// (skipHidden: a hidden triangle is not skinned at all, its corners and normals zero: for a caller that does not upload it)
// smooth: corner normals made from a mesh's corners (3 a triangle): each the area-weighted mean of the faces that share
// its point (and its group: groups[triangle], e.g. the wound variant; empty = one group) and lie within creaseDeg of
// its own face, so hard edges stay hard. A degenerate triangle's corners get (0, 0, 0)
std::vector<V3> smoothNormals(const std::vector<V3>& corners, const std::vector<int>& groups = {}, float creaseDeg = 60.0f);

// ---- the audit (rigfix, 2026-12-20; hotd --rig-audit): the rig posed by every frame of every motion of the type's
// family. Per role the worst angle between the rig bone's way to its next role and the game part's (a limb or the
// chest -> head pointing elsewhere than the game's: twisted / bent wrong); per bone the worst triangle stretch (the
// longest-changing edge against the bind x the size: warped / torn skin). Draws nothing
GamePose gamePoseOf(const GameRig& g, const std::vector<Xform>& pose);   // a motion frame's nodes (creature space) by role
struct Audit {
    struct Worst { float value = 0; int motion = -1, frame = 0; };
    std::array<Worst, kRoles> roleWorst{};       // degrees
    std::vector<Worst> boneWorst;                // per rig bone (the triangles it holds most): stretch (1 = none)
    Worst triWorst;
    int triWorstBone = -1;
    // the reference (standing) frame against the family's mean: the head's turn from the chest and the chest's from the
    // hips, degrees (a reference far from the mean leaves the rig's head / chest turned that much in most frames)
    float headStandDeg = 0, chestStandDeg = 0;
    float headStandRestDeg = 0, chestStandRestDeg = 0, headMeanRestDeg = 0, chestMeanRestDeg = 0;   // from the rest (angles 0)
    int motions = 0, frames = 0;
    size_t triTests = 0, stretchedTris = 0;      // triangle-frames, those stretched over 1.5 x (or squashed under 1 / 1.5)
    // rigqa (2026-12-21, QA #1 / #2): per motion (and the run-time look-at: motion kLookYaw.. below, the standing frame
    // with the head turned) the worst triangle stretch, the jaw drift and HOTD1's own body's stretch:
    //  - jaw: the face's corners (the file's head-region corners rigidly on one bone, in front of the head joint by more
    //    than kFaceFront of the head's height) away from where the rigid head carries them, in head heights (0: the face
    //    moves with the head; the old blend dragged the jaw to the collar)
    //  - hotd1: HOTD1's own body in that frame: its parts are rigid models, so its triangles stretch only by a part's
    //    drawn scale against the hips' (the same reference as the rig's k): the floor the rig is held to
    //  - the stretch split: own = the triangles the FILE does not hold rigidly on one bone (a corner spread over
    //    several bones, or corners on different bones: its own blend band, e.g. the HOTD2 bodies' waist between the
    //    chest and the hips), rigid = the others (every corner on the same bone in the file: they stretch only where
    //    the engine blends them, smoothJoints); waistDeg = HOTD1's chest turned
    //    against its hips at the own band's worst frame, from the standing frame's turn (degrees)
    struct MotionRow {
        int motion = -1, frames = 0;
        float stretch = 1, jaw = 0, hotd1 = 1, stretchOwn = 1, stretchRigid = 1, waistDeg = 0;
        int stretchFrame = 0, jawFrame = 0;
        size_t over = 0, tests = 0;
    };
    std::vector<MotionRow> perMotion;
    Worst jawWorst, hotd1Worst, ownWorst, rigidWorst;
    float ownWorstWaistDeg = 0;
    // rigqa (QA #6, Dr. Curien's head bent back): the rig's head turned on its chest from its rest, the mean over the
    // type's own motions (ownMotionPrefix; else the family's), degrees: ~0 when the rig's head sits where HOTD1's usually
    // does on that type. -1: not measured (a rest of angles 0 laid on the game's, or node by node: the head takes HOTD1's
    // own angles, no reference turn)
    float headOwnMeanDeg = 0;
    float headHeight = 0;                        // the head's corners along the chest -> head way (bind, unscaled)
    size_t faceCorners = 0;
};
constexpr float kFaceFront = 0.3f;
constexpr int kLookYawL = -2, kLookYawR = -3, kLookPitchU = -4, kLookPitchD = -5;   // the look-at rows (Audit::MotionRow::motion)
Audit auditRig(const RigModel& rig, const Fit& fit, const GameRig& game, const CreatureAnimations& anim, int type);

// rigqa: the developers' name prefix of the motions a type's part models are built for when the family's others hold
// its parts otherwise (Dr. Curien, types 60 / 78: "MO_kyu"); nullptr: the whole family's. The reference turns (the
// head on the chest ...) are the mean over those
const char* ownMotionPrefix(int type);

// math helpers (tests)
M3 arcRotation(const V3& from, const V3& to);   // the shortest turn taking direction `from` onto `to`
M3 orthonormal(const float r[9], float* scale = nullptr);   // the nearest rotation (columns' mean length in scale)

// testing (unit tests, hotd --write-test-rig): a procedural mannequin (a box a bone, three plain colors: no art) as a
// rigged .gltf, its bones named by one scheme. Bones (by their standard key): hips spine chest neck head headtop,
// shoulder / upperarm / forearm / hand / finger1 / finger2 _l / _r, thigh / shin / foot / toe _l / _r
enum class TestScheme { Standard, Mixamo, Rigify, Unity, Biped, Vrm, Generic };
struct TestRigOptions {
    TestScheme scheme = TestScheme::Standard;
    bool aPose = false;          // the arms 45 degrees down (else a T pose)
    bool facingBack = false;     // made facing -z (a file the wrong way round)
    float height = 1.85f;        // metres, the top of the head
    bool clip = false;           // with a clip "raise_left_arm": upperarm_l turned 0 -> 90 degrees about +z over one second
    bool rootBone = false;       // a "root" joint at the feet holds the hips AND the chest (the chest a sibling of the hips,
                                 // as in the game's own skeletons and ripped rigs); the spine then hangs from the hips alone
    bool variants = false;       // rigfix (wounds): two more mesh nodes, rigid under their joints: "damage_head" (a box on
                                 // the head) and "stump_forearm_l" (a short box at the elbow)
    bool gun = false;            // h2car (held gun): a mesh node "gun", rigid under hand_r (a box in the hand)
};
// the bone keys in the file's joint order and, per key, the role it should get (kNoRole: none)
const std::vector<std::pair<std::string, int>>& testRigKeys();
std::string testRigName(TestScheme s, const std::string& key);
bool writeTestRig(const std::string& file, const TestRigOptions& o, std::string& err);

// step 2 (custom animations): the game's skeleton of a family as a glTF (the game's rest pose, the standard names),
// with its motions as named clips when `motions` is not empty. Written in glTF's space (y up, +z the front)
struct ExportClip { std::string name; int motion = -1; int frames = 0; };
bool writeSkeletonGltf(const std::string& file, const CreatureAnimations& anim, int type, const GameRig& game,
                       const std::vector<ExportClip>& motions, std::string& err);
// a game skeleton node's name in those files: its role's standard name, "root", else node<N>
std::string gameNodeName(const GameRig& g, int node);
// --export-all: <folder>\people_skeleton.gltf / zombies_skeleton.gltf (the templates) and *_motions.gltf (every motion of
// the family as a clip named by the developers' name without MO_); clipRows: family, clip, motion, frames, seconds.
// Returns the families written
int exportRigTemplates(const std::string& folder, const CreatureAnimations& anim, std::vector<std::string>& clipRows, std::string& err);

} // namespace hotd::rig
