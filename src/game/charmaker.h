// Character Maker (the user's own idea, 2026-12-17; ours, in neither original; docs/charmaker.md): a player-made
// character built from the game's own bodies and part models (no new art). A preset holds choices only (creature types,
// scales, colors): never game data. Each one is a file in the library (Character Select offers them as extra cards); the
// cut-scenes draw the seat's body with the preset's parts (draws only, like the Extra Characters: the game logic and
// the desync hash are the base character's exactly).
//
// Groups (user 2026-12-17): Male, Female, Creature (the human-bodied zombies; not the Magician, a special character of
// Character Select). A body is picked in a group; heads (hair / hats), tops and bottoms only from that group, whose
// part trees match node for node (private\notes\charmaker\AUDIT.md: the families from `--charmaker-audit`).
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace hotd {
struct Skeleton;
class CreatureAnimations;
struct DrawItem;
}

namespace hotd::game::charmaker {

enum Group : int { kMale, kFemale, kCreature, kGroups };
const char* groupName(int g);   // "Male" / "Female" / "Creature"

// a body (or a part source) the maker offers: its creature type, group and name (the Gallery's names)
struct Body {
    int type;
    int group;
    const char* name;
};
const std::vector<Body>& bodies();               // every one, in the maker's order (by group)
std::vector<Body> bodiesOf(int group);
int groupOf(int type);                           // -1: not offered
const Body* bodyOf(int type);

// the part slots: which part classes (the role table's class byte, body_part_draw_hook's) take which source
enum Slot : int { kSlotBody, kSlotHead, kSlotTop, kSlotBottom, kSlots };
int slotOfClass(int cls);   // 1 (and what hangs from the head) -> Head; arms / hands / chest -> Top; hips / legs -> Bottom
// creator (user 12-22: "make sure the top and bottom actualyl work together"): which choice a part of class `cls` of a body of
// `group` comes from. The people's hips (class 9) are the lower half of their jacket / lab coat, and the two pieces under
// them (class 0) its tails: with the top, so a coat is whole over any trousers and the trousers start at the thighs. The
// creatures' hips are their trousers' waist: the bottom. Never kSlotBody: the body itself draws no part of its own
int slotOfPart(int group, int cls);
// the color a part takes on its other pixels: its slot's (otherTint, with the hips as slotOfPart has them)
int tintOfPart(int group, int cls);
struct Preset;
// creator2: the two colors a part of class `cls` of a preset takes (-1 none): people and creatures: the skin's and its slot's; the
// Magician: his head the face's and the horns' (Skin / Hair), the rest the flesh between the plates and the armor (Bottom / Top)
void partTints(const Preset& p, int cls, int& skin, int& other);
// creator: the lowest type (in the roster's order) whose slot has the very same part models (the six men's / four women's
// lab coats and trousers are one set each): the page offers each look once, by that one; a saved other one stays as it is
int sameLook(int slot, int type);
struct Preset;
// creator: a top and a bottom (creature types of one group) meet at the waist, standing and moving; the page offers only these,
// and sanitized() gives an older character the nearest bottom that does (measured: private notes, the pair check)
bool pairWorks(int top, int bottom);
int workingBottom(int top, int bottom);   // `bottom`, or the nearest one that works with `top`
// creator: a zombie's torso ends where its own trousers begin: over another's (wider, lower) ones the background showed through
// the waist. True: the top's own hips are drawn too, inside the bottom, in the bottom's color (fillColor), so nothing is open
bool needsWaist(int top, int bottom);
int waistColor(const Preset& p, bool pc);
// creator (user 12-23: "the bottom also includes the top suit shirt ... be careful with all models in both hotd1 and hotd2"): the hips
// of Rogan, G and Dr. Curien (class 9, the top's) end in a wedge of trousers under the jacket: that takes the Bottom color.
// DrawItem::charThird: -1 the part has none, -2 as painted (his own trousers in their own colors)
int hemColor(const Preset& p, int cls, bool pc);
// creator2: the blood a character's wounds are drawn in now (0xRRGGBB, -1 as painted): his own, else the game's Blood Color `game`
// (-1 red); the Magician's scar follows no Blood Color, only Rainbow Blood (`gameRainbow`: `game` is its color now)
int woundColor(const Preset& p, int game, bool gameRainbow, double seconds);
// the Blood Color option's presets on a painted wound (0 Red: -1; 1 Green .. 4 Yellow)
int bloodPreset(int option);
// creator: the 1998 PC files lack some cut creatures' models (Neozom's chest, all of Disiprin and Debu): with the PC models the
// page leaves those choices out and a character with one shows the nearest creature the PC has
int pcStandIn(int type);
// creator: how far a part of class `cls` is drawn toward the camera (DrawItem::push, units; 0: where it is): a person's jacket
// hem over another body's trousers or skirt (its hips part: the skirt's thighs stood out through the lab coat's front)
float partPush(const Preset& p, int cls);
// creator: the mean color (0xRRGGBB) a roster type's skin / hair / top / bottom (a Tint) shows in its own look (measured from the
// drawn models, pc: the PC's; -1: it has none): what "Own" looks like on the page, and the brightness a chosen color is laid at
int ownColor(int type, int tint, bool pc);
// maker2 (the colors landed patchy: Dr. Curien's beige coat, Rogan's grey suit, the stockings took the skin color): the
// skin test (the renderer's, by hue and saturation) only on the parts of a person that show skin: the head (class 1), the
// hands (6 / 7) and, where the body's clothes leave it bare, a part of its own (Sophie's open collar: her chest, 8); every
// other part of a person is clothes. The Creature group's bodies: the test on every part (bare skin anywhere)
bool partShowsSkin(int type, int cls);
// the color a part of class `cls` takes on its other pixels: its slot's (the waist, class 0: the top's)
int otherTint(int cls);

// the colors a preset can change (0xRRGGBB, -1: the model's own)
enum Tint : int { kTintSkin, kTintHair, kTintEye, kTintTop, kTintBottom, kTintBlood, kTintVeins, kTintWorms, kTints };   // (Veins, Worms: a pack's Magician only)
// creator2 (user 12-23: "creatures are able to customize their blood color and even choose rainbow"): kTintBlood, the Creature group's
// painted wounds and the blood he loses when hurt: -1 Default (the game's Blood Color), a color, or kBloodRainbow (it cycles)
constexpr int kBloodRainbow = 0x1000000;
int bloodNow(int blood, double seconds);   // the color to draw now (0xRRGGBB; -1 none chosen)
// creator2 (user 12-23: "I would also like the magician to be customizable too via color, however he can not have swappable body parts"):
// a character of his own, not one of bodies() (nothing of him goes to another, nothing of another to him): his colors only
enum Special : int { kNoSpecial, kMagician, kSpecials };
constexpr int kMagicianType = 76;
const char* tintName(int t);   // "Skin Color" ...

// the hurt sounds (game/charmaker_draw.cpp maps them to the arcade's cues): Auto, the seat's own (Rogan / G as now),
// Rogan's, G's, the zombies' two hit voices (their table 0xC6880 +0x10 / +0x14 by type), the hostages' woman's / man's
// death screams (port/hurt_set.h). Anything else: Auto
enum Hurt : int { kHurtAuto, kHurtSeat, kHurtRogan, kHurtG, kHurtZombieA, kHurtZombieB, kHurtWoman, kHurtMan, kHurts };
const char* hurtName(int h);
int hurtAuto(int body);   // what Auto is for a body
// creator: the sound code a hurt sound plays (n: which cry, in turn; zombieA / zombieB: the game's table's two codes; the seat's own: Rogan's)
uint32_t hurtCode(int hurt, int body, int n, uint32_t zombieA, uint32_t zombieB);

struct Preset {
    std::string name = "Custom";
    int body = 17;                 // creature type of the base body (its group is the preset's)
    int part[kSlots] = {17, 17, 17, 17};   // the source type per slot (kSlotBody unused: `body`)
    int height = 100, build = 100, head = 100;   // percent: body height, width, head size (clamped to the limits)
    int tint[kTints] = {-1, -1, -1, -1, -1, -1, -1, -1};
    // the hurt sound (user 2026-12-18: the cut-scenes keep the original lines whatever the body; the player's hurt cries
    // take this): a Hurt (0 Auto: by the body: the player types their seat's own, the women the woman's cry, the
    // zombies their voice set); hurtName, kHurts
    int hurt = 0;
    int special = kNoSpecial;   // (kMagician: body and parts are Sam's in the file: an older version shows him)
    bool rainbow = false;       // (his blood: kBloodRainbow)
    int blood() const { return rainbow ? kBloodRainbow : tint[kTintBlood]; }
    void setBlood(int c) { rainbow = c == kBloodRainbow, tint[kTintBlood] = rainbow ? -1 : c; }
    // creator (user 12-23: "for hotd2 only respectively"): a character of a pack's bodies instead: each slot's part by its name's number
    // (game/packparts.h; kSlotBody: the body picked). body / part are then the group's first: what an older version shows
    uint32_t pack[kSlots] = {0, 0, 0, 0};
    bool packed() const { return pack[kSlotTop] != 0; }
    int bodyType() const { return special == kMagician ? kMagicianType : body; }        // the creature type drawn
    int partType(int slot) const { return special == kMagician ? kMagicianType : part[slot]; }
    int group() const { return groupOf(body); }
    bool female() const { return group() == kFemale; }
    bool operator==(const Preset& o) const;
};
constexpr int kHeightMin = 85, kHeightMax = 115, kBuildMin = 85, kBuildMax = 125, kHeadMin = 80, kHeadMax = 130;

// a preset made valid: a known body, parts from its group (else the body's own), scales in their limits, colors 24-bit
Preset sanitized(const Preset& p);

// creator2: a preset as it is drawn: a special character's own creature type as its body and every part
Preset drawn(const Preset& p);

// the preset file (characters\<name>.ini in the settings folder; a mod's .ini files): `[character]` with name, body, head,
// top, bottom (creature types), height / build / head_size (percent), skin / hair / eye / top_color / bottom_color
// (#RRGGBB or "own"). Unknown keys are skipped; false: no [character] section
// Safety (user 2026-12-18): known keys only, typed values (whole numbers of at most 4 digits, #RRGGBB colors, the name),
// a file of at most kMaxFileBytes, lines over kMaxLineBytes skipped; no paths, no includes; the result is sanitized()
constexpr int kMaxFileBytes = 16384, kMaxLineBytes = 256;
bool parse(const std::string& text, Preset& out);
std::string write(const Preset& p);

// online (user 2026-12-18: "careful that this isn't abused or hacked"): a preset travels as this fixed, versioned
// struct only: part ids, sizes, colors, the name (never a path, model data or ini text). decode() validates every byte:
// the body and parts against the built-in roster (a part from another group: the body's own), the sizes clamped to the
// maker's limits, the colors 24-bit, the name printable ASCII, 20 bytes at most. false: the bytes are not a preset
// (wrong version / unknown body): the player's normal character is drawn
constexpr int kWireVersion = 1, kWireSpecial = 2, kNameMax = 20, kWireBytes = 25 + kNameMax;
void encode(const Preset& p, uint8_t out[kWireBytes]);
// creator: a character of a pack's parts: version kWirePack, the same bytes, then the head's, top's and bottom's numbers (packparts.h; 4
// bytes each, little-endian). Bytes 1-4 hold its group's first body, so nothing else of it is another meaning
constexpr int kWirePack = 3, kWirePackBytes = kWireBytes + 12;
bool decode(const uint8_t* in, size_t n, Preset& out);   // (either length)
std::vector<uint8_t> wire(const Preset& p);              // the preset's bytes as they travel
// online (roster3): a rig mod character (game/modchars.h) as kWireRigBytes: version kWireRig, its number (4 bytes,
// little-endian, never 0), the HOTD1 character drawn where it is missing. decodeRig checks every byte
constexpr int kWireRig = 4, kWireRigBytes = 6;
std::vector<uint8_t> wireRig(uint32_t id, int as);
bool decodeRig(const uint8_t* in, size_t n, uint32_t& id, int& as);
// a pack-part preset without its pack: the closest HOTD1 character of its group (its first body, no pack colors)
Preset standIn(const Preset& p);

// share codes (user 2026-12-18: the safest way to share a character): "HOTD-C1-" + base64url of the wire bytes and
// their 32-bit FNV-1a checksum (4 bytes, little-endian). fromShareCode: spaces / line breaks around it ignored, at most
// kMaxCodeChars, strict base64url, the checksum, then decode()'s checks; false: not a code (nothing changes)
// (creator: a pack's parts: "HOTD-C2-", its longer bytes: an older version says it is no code it knows)
constexpr int kMaxCodeChars = 128;
std::string shareCode(const Preset& p);
bool fromShareCode(const std::string& code, Preset& out);

// the character library (user 2026-12-18, as SM64CoOp's palettes): every character is its own .ini in the settings
// folder's characters\ (no slot count); a mod's characters (type = character) are listed too, read-only. Character
// Select's numbers for them: kCharFirst + the list index (port/game.h pm_custom), up to kMaxCharacters
constexpr int kCharFirst = 60, kMaxCharacters = 384;   // (rigfix: 128 -> 384: the player's own, the character mods' and the rig mods' characters)
struct Entry {
    std::string file;      // its .ini path
    std::string mod;       // the mod's name ("" the player's own)
    bool readOnly = false; // a mod's
    Preset preset;
    // rigchars (game/modchars.h): a rig mod's playable character (its index there; -1 a Character Maker character).
    // Its preset only names it and keeps the card's group; it is drawn as its rig over the seat's base character, and
    // never sent online (the others see the base character)
    int rigChar = -1;
    bool rigged() const { return rigChar >= 0 || preset.packed(); }   // drawn as a rig over the seat's base character
};
// rigchars: the PC character a list entry plays by for seat `seat` (a rig character: its base, else the seat's own
// Rogan / G; a Character Maker character: Sophie for the Female group, else Rogan)
int entryBase(const Entry& e, int seat);
struct Library {
    std::vector<Entry> list;   // the player's own (by file name), then the mods' (by mod, file)
    // online: the preset each seat's player sent (decode()d), drawn for that seat over the list's entry
    bool remote[4] = {};
    Preset remotePreset[4];
    Preset remoteStand[4];       // (roster3: of a pack-part preset: the HOTD1 character drawn where the pack is missing)
    uint32_t remoteRig[4] = {};  // (roster3: a rig mod character instead: modchars::netId, 0 none; remotePreset unused then)
    int remoteAs[4] = {};        // (and the HOTD1 character drawn where it is missing)
    uint64_t remoteTick[4] = {};   // (the rate limit: when the seat's last change was taken, ms)
};
Library& library();
std::string charactersDir(const std::string& prefDir);   // prefDir + "characters/" (made on save)
// the player's own .ini files, then each mod folder's (folder: its *.ini with a [character] section; mod: its name)
void loadLibrary(const std::string& prefDir, const std::vector<std::pair<std::string, std::string>>& modFolders = {});
// the list's operations (the player's own entries; false: a mod's, a bad index or a file error). New / Copy add at the
// end with a free file name (character1.ini ..); Rename changes the preset's name (the file keeps its name)
int newEntry(const std::string& prefDir, const Preset& p);   // -1: failed / the list is full
// v150fix (B5): a new character's default name, "Character N": N counts the player's own characters (never the mods' or
// the HOTD2 pack's), the next number no own character is already named
std::string newEntryName();
// makerpolish: a copy's name: the name without its number at the end, then " 2", " 3" .. (the first no own character
// has), the name shortened so it fits kNameMax ("Night Shift" -> "Night Shift 2" -> "Night Shift 3"; never the same name)
std::string copyName(const std::string& name);
int copyEntry(const std::string& prefDir, int index);
bool saveEntry(int index, const Preset& p);
bool renameEntry(int index, const std::string& name);
bool deleteEntry(int index);   // (the file removed)
// online's rate limit: a seat's new preset is taken at most once per kRemoteGapMs (the later ones: dropped, the last kept)
constexpr uint64_t kRemoteGapMs = 2000;
bool takeRemote(int seat, const uint8_t* bytes, size_t n, uint64_t nowMs);   // false: rejected (kept as before)
void clearRemote();
// Character Select's names / rules for the list (port/game.h pm_custom_*; game/charmaker_draw.cpp): after every change
void syncCharacterTable(bool creatureUnlocked = true);   // (locked: pm_custom_locked for the Creature group)
// testing / research: the skeleton families (charmaker_audit.cpp; --charmaker-audit <regions>)
// creator (user 12-22: "it does it wrong", "that the colors are expected"): what a part of class `cls` of roster type `type` is, so which
// of its pixels take the skin color, which the hair / top / bottom color and which stay (the gun, the eyes, the gore):
// Cloth all the slot's; Bare (a bare chest): the slot's color when one is chosen, else the skin's; Face: skin, the hair
// apart; Hand: skin only; Chest: clothes with the neck skin; ColdChest: the zombies' (their blue skin at the collar)
enum PartKind : int { kPartCloth, kPartBare, kPartFace, kPartHand, kPartChest, kPartColdChest, kPartMagician, kPartPack, kPartKinds };   // (kPartPack: a pack's character: kPartTexels by the picture's own classes, kPartSkin all skin, else all its part's)
enum PartFlag : int { kPartCreature = 8, kPartRedHair = 16, kPartRedSkin = 32, kPartBald = 64, kPartPaleHair = 128, kPartArmed = 16, kPartEven = 64, kPartDarkHair = 32, kPartTexels = 8, kPartSkin = 16, kPartHead = 64, kPartPackHair = 32, kPartVivid = 64 };   // (kPartVivid: with kPartPack: a Magician's: its light parts stay saturated)   // (kPartPackHair: with kPartPack: its head's, so hair)
constexpr int kClsBelly = 17;   // (the generated belly: the top's, no neck)
int partKind(int type, int cls);   // PartKind | PartFlags
// ... and into a DrawItem (charKind, charRefSkin / charRefOther: the brightness its own pixels have: ownColor)
void partColors(int type, int cls, bool pc, DrawItem& d);
// creator (Sam's thin chest on Simon's broad body: the arms stood off his shoulders): the joints of a character posed on a
// body's motion moved to where the part each hangs from has them (the arms and the neck: the top's; the thighs: the hips' creature's;
// the hips: as far under the chest as the top's), the feet kept in place. from: the body's tree, m: by role, the drawn matrices (axis
// images, then the place; only the places change), body: the body's own axes
struct FitNode {
    int cls = 0, role = 0, parent = -1;   // (parent -1: hangs from the body)
    uint32_t model = 0;                   // (0: a joint without a part)
    float off[3] = {0, 0, 0};             // (in the parent's axes, as applied: z negated from the ROM's)
};
using FitTree = std::vector<FitNode>;
void fitParts(const Preset& p, const FitTree& from, const std::function<const FitTree&(int type)>& treeOf, const float body[9], std::map<int, std::array<float, 12>>& m);
std::string skeletonSignature(const Skeleton& s);
std::string audit(const CreatureAnimations& anim);
// makerpolish (a head model built turned in its node: Dr. Curien's; charmaker_headfix.cpp): after the motions load
// (the game's view, the Gallery), each roster type whose part models are built for motions of its own
// (rig::ownMotionPrefix) gets the turn C (row-major, the motions' space) its head takes on a body the family's motions
// pose: the head (and what hangs from it) drawn W * C about the head's joint. headFix: null (none, or not measured yet)
void computeHeadFixes(const CreatureAnimations& anim);
const float* headFix(int type);
int headNode(const CreatureAnimations& anim, int type);   // the topmost class-1 node (-1 none)
// own / family: the mean head-on-parent turn over the type's own motions / the family's others (false: no own motions)
bool headTurns(const CreatureAnimations& anim, int type, float own[9], float family[9]);
const float* headOwn(int type);   // its own motions' mean head-on-parent turn (row-major; null none)
// testing: a drawn head's turn on its parent (row-major world rotations) off its own motions' mean, degrees (-1: none)
float headOffDeg(const float parent[9], const float head[9], int type);

}   // namespace hotd::game::charmaker
