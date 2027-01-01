// Character Maker presets (charmaker.h): the roster by group, the preset file, the online bytes and the slots
#include "util/save_file.h"
#include "game/charmaker.h"
#include "port/hurt_set.h"
#include "game/body_blood.h"
#include "game/hsv.h"
#include "game/modchars.h"
#include "game/packparts.h"
#include "port/game.h"

#include <set>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace hotd::game::charmaker {

const char* groupName(int g)
{
    static const char* n[kGroups] = {"Male", "Female", "Creature"};
    return g >= 0 && g < kGroups ? n[g] : "";
}

const char* hurtName(int h)
{
    static const char* n[kHurts] = {"Auto", "Seat's Own", "Rogan", "G", "Zombie (A)", "Zombie (B)", "Woman", "Man"};
    return h >= 0 && h < kHurts ? n[h] : "";
}

int bloodNow(int blood, double seconds)
{
    if (blood != kBloodRainbow) return blood;
    const double h = seconds * 0.2;   // (Rainbow Blood's: a cycle in 5 s)
    return int(hsvToRgb(float(h - std::floor(h)), 1.0f, 1.0f));
}

int hurtAuto(int body)
{
    if (body == 2 || (body >= 13 && body <= 15))
        return kHurtSeat;   // (Rogan / G / their second looks: as now)
    const int g = groupOf(body);
    if (g == kFemale)
        return kHurtWoman;
    if (g == kCreature) {   // (enemy_voice's set 0 types: +0x10, the others +0x14)
        static const int kSet0[] = {3, 4, 12, 16, 30, 31, 32, 33, 45, 46, 47, 51, 53, 58, 63, 65, 71, 72, 74, 77, 84, 85, 89};
        for (int t : kSet0)
            if (t == body)
                return kHurtZombieA;
        return kHurtZombieB;
    }
    return kHurtMan;
}

uint32_t hurtCode(int hurt, int body, int n, uint32_t zombieA, uint32_t zombieB)
{
    namespace hs = port::hurt;
    if (hurt == kHurtAuto && body == kMagicianType) return 0xA0145C;   // (his cry when hit, magician_hit_reaction; 0xA01466 only stops a sound)
    if (hurt == kHurtAuto) hurt = hurtAuto(body);
    const bool g = hurt == kHurtG || (hurt == kHurtSeat && (body == 13 || body == 15));
    switch (hurt) {
    case kHurtZombieA: return zombieA;
    case kHurtZombieB: return zombieB;
    case kHurtWoman: return hs::cry(hs::kWoman, uint32_t(n));
    case kHurtMan: return hs::cry(hs::kMan, uint32_t(n));
    default: return hs::cry(g ? hs::kG : hs::kRogan, uint32_t(n));
    }
}

const char* tintName(int t)
{
    static const char* n[kTints] = {"Skin Color", "Hair Color", "Eye Color", "Top Color", "Bottom Color", "Blood", "Veins", "Worms"};
    return t >= 0 && t < kTints ? n[t] : "";
}

// the roster (`--charmaker-audit`; docs/charmaker.md): the Male and Female groups have the players' part tree (the same
// parents and joints node for node: type 2's family), the Creature group the zombies' 18-node tree (type 3's family): a
// part fits every body of its group. On a player's body in the cut-scenes a Creature character's parts are placed by
// part class (Runtime::charmaker_part_map). Builds (regular / fat / buff) are bodies of the Creature group
const std::vector<Body>& bodies()
{
    static const std::vector<Body> b = {
        {2, kMale, "Thomas Rogan"},
        {13, kMale, "G"},
        {14, kMale, "Rogan (second look)"},
        {15, kMale, "G (second look)"},
        {17, kMale, "Researcher"},
        {19, kMale, "Researcher (2)"},
        {20, kMale, "Researcher (3)"},
        {21, kMale, "Researcher (4)"},
        {22, kMale, "Researcher (5)"},
        {49, kMale, "Researcher (6)"},
        {60, kMale, "Dr. Roy Curien"},
        {34, kFemale, "Sophie Richards"},
        {23, kFemale, "Researcher (woman)"},
        {25, kFemale, "Researcher (woman, 2)"},
        {26, kFemale, "Researcher (woman, 3)"},
        {27, kFemale, "Researcher (woman, 4)"},
        {67, kFemale, "Sophie (zombie)"},
        // Creature (unlocked by clearing the game once): the zombies of the 18-node family (the audit's type 3 family);
        // not Syndy (10: a special Character Select character), not the Chariot (35 / 36: a boss), not the Magician
        {11, kCreature, "Sam"},
        {28, kCreature, "Neil"},
        {29, kCreature, "Cyril"},
        {16, kCreature, "Simon"},
        {24, kCreature, "Kageo"},
        {57, kCreature, "Bourbon"},
        {3, kCreature, "Ebitan A"},
        {47, kCreature, "Harris"},
        {84, kCreature, "Burner"},
        {83, kCreature, "Taalu"},
        {56, kCreature, "Neozom (cut)"},
        {52, kCreature, "Disiprin (cut)"},
        {33, kCreature, "Bentley (Fat)"},
        {12, kCreature, "Debu (Fat, cut)"},
        {30, kCreature, "Samson (Buff)"},
        {32, kCreature, "Gilmore (Buff)"},
        {53, kCreature, "Robert (Buff)"},
    };
    return b;
}

std::vector<Body> bodiesOf(int group)
{
    std::vector<Body> v;
    for (const Body& b : bodies())
        if (b.group == group)
            v.push_back(b);
    return v;
}

const Body* bodyOf(int type)
{
    for (const Body& b : bodies())
        if (b.type == type)
            return &b;
    return nullptr;
}

int groupOf(int type)
{
    const Body* b = bodyOf(type);
    return b ? b->group : -1;
}

int slotOfClass(int cls)
{
    if (cls == 1)
        return kSlotHead;
    if ((cls >= 2 && cls <= 8) || cls == 16)
        return kSlotTop;
    if (cls >= 9 && cls <= 15)
        return kSlotBottom;
    return kSlotBody;
}

int slotOfPart(int group, int cls)
{
    if (group != kCreature && (cls == 9 || cls == 0))
        return kSlotTop;
    const int s = slotOfClass(cls);
    return s == kSlotBody ? kSlotBottom : s;   // (a creature's class 0 is its root: no model)
}

int tintOfPart(int group, int cls)
{
    switch (slotOfPart(group, cls)) {
    case kSlotHead: return kTintHair;
    case kSlotBottom: return kTintBottom;
    default: return kTintTop;
    }
}

void partTints(const Preset& p, int cls, int& skin, int& other)
{
    const bool body = p.special == kMagician && cls != 1;
    skin = p.tint[body ? kTintBottom : kTintSkin];
    other = p.special == kMagician ? p.tint[body ? kTintTop : kTintHair] : p.tint[tintOfPart(p.group(), cls)];
}

int bloodPreset(int option)
{
    static constexpr int c[5] = {-1, 0x1E8A12, 0x1630B4, 0x7C129E, 0xB09A10};
    return option >= 0 && option < 5 ? c[option] : -1;
}

int woundColor(const Preset& p, int game, bool gameRainbow, double seconds)
{
    if (const int own = gameRainbow ? -1 : bodyblood::ofPreset(p); own != -1 && p.group() == kCreature) return own == bodyblood::kPainted ? -1 : own;
    if (p.special == kNoSpecial && p.group() != kCreature) return -1;
    if (p.blood() >= 0) return bloodNow(p.blood(), seconds);
    return p.special == kNoSpecial || gameRainbow ? game : -1;
}

int sameLook(int slot, int type)
{
    if (slot != kSlotTop && slot != kSlotBottom)
        return type;
    switch (type) {   // (the part models' numbers compared: private notes, --charmaker-audit's trees)
    case 19: case 20: case 21: case 22: case 49: return 17;
    case 25: case 26: case 27: return 23;
    case 56: return slot == kSlotBottom ? 11 : type;   // (the cut Neozom: Sam's trousers)
    default: return type;
    }
}

int pcStandIn(int type)
{
    return type == 12 ? 33 : type == 52 || type == 56 ? 11 : type;
}

namespace {
bool wideWaist(int t) { return t == 84 || t == 33 || t == 12 || t == 30; }    // (Burner, Bentley, Debu, Samson)
bool broadChest(int t) { return t == 16 || t == 32 || t == 53 || t == 47; }   // (Simon, Gilmore, Robert, Harris)
}   // namespace

bool pairWorks(int top, int bottom)
{
    // (the fat zombies' trousers stood out round a thin one's waist like a barrel: 1.8 times as wide and more)
    return groupOf(top) != kCreature || groupOf(bottom) != kCreature || !wideWaist(bottom) || wideWaist(top) || (broadChest(top) && bottom != 30);   // (Samson's jeans hang too low for them)
}

int workingBottom(int top, int bottom)
{
    if (pairWorks(top, bottom)) return bottom;
    return bottom == 84 ? 16 : bottom == 30 ? 11 : 32;   // (the grey ones, the blue ones, the dark ones)
}

bool needsWaist(int top, int bottom)
{
    if (groupOf(top) != kCreature || groupOf(bottom) != kCreature || top == bottom)
        return false;
    if (wideWaist(top)) return bottom == 52;                  // (a wide torso covers the waist; not the narrow Disiprin's)
    return !broadChest(top) || !broadChest(bottom);          // (the four broad ones share one waist)
}

int waistColor(const Preset& p, bool pc)
{
    return p.tint[kTintBottom] >= 0 ? p.tint[kTintBottom] : std::max(0, ownColor(p.part[kSlotBottom], kTintBottom, pc));
}

int hemColor(const Preset& p, int cls, bool pc)
{
    const int top = p.part[kSlotTop];
    if (cls != 9 || p.special != kNoSpecial || p.packed() || (top != 2 && top != 60 && (top < 13 || top > 15))) return -1;
    if (p.tint[kTintBottom] < 0 && p.part[kSlotBottom] == top) return -2;
    return waistColor(p, pc);
}

float partPush(const Preset& p, int cls)
{
    return p.group() != kCreature && cls == 9 && sameLook(kSlotTop, p.part[kSlotTop]) != sameLook(kSlotBottom, p.part[kSlotBottom]) ? -1.5f : 0.0f;
}

bool partShowsSkin(int type, int cls)
{
    if (groupOf(type) == kCreature || groupOf(type) < 0)
        return true;
    if (cls == 1 || cls == 6 || cls == 7)   // (the head and neck, the hands: measured, maker2 classes.sh on Rogan)
        return true;
    return cls == 8 && (type == 34 || type == 67);   // (Sophie's open collar, as Sophie and as a zombie)
}

int otherTint(int cls)
{
    switch (slotOfClass(cls)) {
    case kSlotHead: return kTintHair;
    case kSlotBottom: return kTintBottom;
    default: return kTintTop;   // (the top, and the waist (class 0): it was left out, a white band on the lab coats)
    }
}

bool Preset::operator==(const Preset& o) const
{
    return name == o.name && body == o.body && std::equal(part + kSlotHead, part + kSlots, o.part + kSlotHead)   // (part[kSlotBody]: unused)
           && height == o.height && build == o.build &&
           head == o.head && std::equal(tint, tint + kTints, o.tint) && hurt == o.hurt && special == o.special && rainbow == o.rainbow && std::equal(pack, pack + kSlots, o.pack);
}

Preset drawn(const Preset& p)
{
    Preset q = p;
    if (p.special != kNoSpecial) q.body = p.bodyType(), std::fill(q.part, q.part + kSlots, q.body);
    return q;
}

Preset sanitized(const Preset& p)
{
    Preset q = p;
    if (q.special < 0 || q.special >= kSpecials) q.special = kNoSpecial;
    if (q.special == kMagician) {   // (his own body, whole: no parts, no sizes)
        q.body = 11;
        std::fill(q.part, q.part + kSlots, q.body);
        q.height = q.build = q.head = 100;
    }
    if (!bodyOf(q.body))
        q.body = 17;
    const int g = groupOf(q.body);
    if (q.packed() && q.special == kNoSpecial) {
        q.body = bodiesOf(g).front().type;
        std::fill(q.part, q.part + kSlots, q.body);
        for (uint32_t& k : q.pack) k = k ? k : q.pack[kSlotTop];
    } else
        std::fill(q.pack, q.pack + kSlots, 0u);
    q.part[kSlotBody] = q.body;
    for (int s = kSlotHead; s < kSlots; ++s)
        if (groupOf(q.part[s]) != g)
            q.part[s] = q.body;
    q.part[kSlotBottom] = workingBottom(q.part[kSlotTop], q.part[kSlotBottom]);   // creator: (an older character's pair that does not meet)
    q.height = std::clamp(q.height, kHeightMin, kHeightMax);
    q.build = std::clamp(q.build, kBuildMin, kBuildMax);
    q.head = std::clamp(q.head, kHeadMin, kHeadMax);
    if (q.hurt < 0 || q.hurt >= kHurts)
        q.hurt = kHurtAuto;
    if (g != kCreature) q.setBlood(-1);
    if (g != kCreature || !q.packed() || q.height != 100 || q.build != 100 || q.head != 100) q.tint[kTintVeins] = q.tint[kTintWorms] = -1;   // (a character that is colors only: encode)
    if (q.rainbow) q.tint[kTintBlood] = -1;
    for (int& t : q.tint)
        if (t < -1 || t > 0xFFFFFF)
            t = -1;
    std::string n;
    for (char c : q.name)   // (one line, printable, kNameMax bytes at most: a card's name)
        if (c >= 0x20 && c <= 0x7E && n.size() < size_t(kNameMax) && (c != ' ' || !n.empty()))   // (printable ASCII: also what
            n += c;                                                                               // travels online; makerpolish: no
                                                                                                  // spaces in front)
    while (!n.empty() && n.back() == ' ')
        n.pop_back();
    q.name = n.empty() ? "Custom" : n;
    return q;
}

namespace {
std::string trim(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}
int parseColor(std::string v)
{
    for (char& c : v)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    if (v.empty() || v == "own" || v == "-1")
        return -1;
    if (v[0] == '#')
        v = v.substr(1);
    if (v.size() != 6 || v.find_first_not_of("0123456789abcdef") != std::string::npos)
        return -1;
    return int(std::strtol(v.c_str(), nullptr, 16));
}
// a whole number of at most 4 digits (no sign, no overflow); -1: not one (the key is skipped)
int parseNumber(const std::string& v)
{
    if (v.empty() || v.size() > 4 || v.find_first_not_of("0123456789") != std::string::npos)
        return -1;
    return std::atoi(v.c_str());
}
std::string colorText(int c)
{
    if (c < 0)
        return "own";
    char b[8];
    std::snprintf(b, sizeof b, "#%06X", unsigned(c) & 0xFFFFFFu);
    return b;
}
}   // namespace

bool parse(const std::string& text, Preset& out)
{
    // (user 2026-12-18, safety: only known keys with typed values; limits on the file and its lines; nothing here opens
    // a file or runs anything, and the result goes through sanitized())
    if (text.size() > size_t(kMaxFileBytes))
        return false;
    std::istringstream in(text);
    std::string line;
    bool inSection = false, seen = false;
    Preset p;
    bool partSet[kSlots] = {};
    static const char* kPackKeys[kSlots] = {"pack_body", "pack_head", "pack_top", "pack_bottom"};
    static const char* kTintKeys[kTints] = {"skin", "hair", "eye", "top_color", "bottom_color", "blood", "veins", "worms"};
    while (std::getline(in, line)) {
        if (line.size() > size_t(kMaxLineBytes))
            continue;
        line = trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#')
            continue;
        if (line[0] == '[') {
            inSection = line == "[character]";
            seen = seen || inSection;
            continue;
        }
        const size_t eq = line.find('=');
        if (!inSection || eq == std::string::npos)
            continue;
        const std::string k = trim(line.substr(0, eq)), v = trim(line.substr(eq + 1));
        bool color = false;
        for (int t = 0; t < kTints; ++t)
            if (k == kTintKeys[t])
                p.tint[t] = parseColor(v), color = true, p.rainbow = t == kTintBlood ? v == "rainbow" : p.rainbow;
        const int n = parseNumber(v);
        if (color)
            continue;
        if (const char* const* at = std::find(kPackKeys, kPackKeys + kSlots, k); at != kPackKeys + kSlots)
            p.pack[at - kPackKeys] = packparts::idFromText(v);
        else if (k == "special")
            p.special = v == "magician" ? int(kMagician) : int(kNoSpecial);
        else if (k == "name")
            p.name = v.substr(0, size_t(kNameMax) * 4);   // (sanitized() keeps kNameMax printable ASCII bytes)
        else if (n < 0)
            continue;   // (every other key is a whole number)
        else if (k == "body")
            p.body = n;
        else if (k == "head")
            p.part[kSlotHead] = n, partSet[kSlotHead] = true;
        else if (k == "top")
            p.part[kSlotTop] = n, partSet[kSlotTop] = true;
        else if (k == "bottom")
            p.part[kSlotBottom] = n, partSet[kSlotBottom] = true;
        else if (k == "height")
            p.height = n;
        else if (k == "build")
            p.build = n;
        else if (k == "head_size")
            p.head = n;
        else if (k == "hurt")
            p.hurt = n;
    }
    if (!seen)
        return false;
    for (int s = kSlotHead; s < kSlots; ++s)   // (a part not given: the body's own)
        if (!partSet[s])
            p.part[s] = p.body;
    out = sanitized(p);
    return true;
}

std::string write(const Preset& in)
{
    const Preset p = sanitized(in);
    std::ostringstream o;
    o << "; HOTD ReWrithe Character Creator preset: choices only (creature types, sizes, colors), no game data\n";
    o << "[character]\n";
    o << "name = " << p.name << "\n";
    o << "body = " << p.body << "\n";
    o << "head = " << p.part[kSlotHead] << "\n";
    o << "top = " << p.part[kSlotTop] << "\n";
    o << "bottom = " << p.part[kSlotBottom] << "\n";
    o << "height = " << p.height << "\n";
    o << "build = " << p.build << "\n";
    o << "head_size = " << p.head << "\n";
    o << "skin = " << colorText(p.tint[kTintSkin]) << "\n";
    o << "hair = " << colorText(p.tint[kTintHair]) << "\n";
    o << "eye = " << colorText(p.tint[kTintEye]) << "\n";
    o << "top_color = " << colorText(p.tint[kTintTop]) << "\n";
    o << "bottom_color = " << colorText(p.tint[kTintBottom]) << "\n";
    if (p.blood() >= 0) o << "blood = " << (p.rainbow ? "rainbow" : colorText(p.tint[kTintBlood])) << "\n";
    if (p.tint[kTintVeins] >= 0) o << "veins = " << colorText(p.tint[kTintVeins]) << "\n";
    if (p.tint[kTintWorms] >= 0) o << "worms = " << colorText(p.tint[kTintWorms]) << "\n";
    o << "hurt = " << p.hurt << "\n";
    if (p.special == kMagician) o << "special = magician\n";
    if (p.packed())
        o << "; a pack's character: its parts by name (without that pack the seat's own character is drawn)\n"
          << "pack_body = " << packparts::textOf(p.pack[kSlotBody]) << "\npack_head = " << packparts::textOf(p.pack[kSlotHead]) << "\npack_top = "
          << packparts::textOf(p.pack[kSlotTop]) << "\npack_bottom = " << packparts::textOf(p.pack[kSlotBottom]) << "\n";
    return o.str();
}

// creator2: the blood color travels in the eye color's bytes (nothing draws an eye color) with mask bit 5, the rainbow as mask bit 6: an
// older version reads the rest and draws the wounds red. A special character: version kWireSpecial, byte 1 which: an older version draws
// the seat's normal character
// byte 0: kWireVersion; 1: body; 2-4: head / top / bottom; 5-7: height / build / head (percent); 8: tint mask (bit t:
// set); 9..23: the five colors, 3 bytes each (R, G, B); 24: the hurt sound; 25..44: the name (ASCII, zero-padded)
constexpr int kWireOwn = 0x0100FE;   // (a color of its own: that one blue step is given up)
void encode(const Preset& in, uint8_t out[kWireBytes])
{
    const Preset p = sanitized(in);
    std::fill(out, out + kWireBytes, uint8_t(0));
    out[0] = uint8_t(kWireVersion);
    out[1] = uint8_t(p.body);
    for (int s = kSlotHead; s < kSlots; ++s)
        out[1 + s] = uint8_t(p.part[s]);
    out[5] = uint8_t(p.height), out[6] = uint8_t(p.build), out[7] = uint8_t(p.head);
    const int blood = p.blood();
    if (p.special != kNoSpecial) out[0] = uint8_t(kWireSpecial), out[1] = uint8_t(p.special);
    if (blood == kBloodRainbow) out[8] |= 1u << 6;
    else if (blood >= 0) out[8] |= 1u << 5, out[15] = uint8_t(blood >> 16), out[16] = uint8_t(blood >> 8), out[17] = uint8_t(blood);
    for (int t = 0; t < kTintBlood; ++t)
        if (p.tint[t] >= 0 && !(t == kTintEye && blood >= 0 && blood != kBloodRainbow)) {
            out[8] |= uint8_t(1u << t);
            out[9 + 3 * t] = uint8_t(p.tint[t] >> 16), out[10 + 3 * t] = uint8_t(p.tint[t] >> 8), out[11 + 3 * t] = uint8_t(p.tint[t]);
        }
    // a pack's Magician: mask bit 7: his veins' and his worms' colors in the bytes of the parts and the sizes (he has neither)
    if (p.tint[kTintVeins] >= 0 || p.tint[kTintWorms] >= 0) {
        out[8] |= 1u << 7;
        for (int k = 0; k < 2; ++k) {
            const int c = p.tint[kTintVeins + k], v = c < 0 ? kWireOwn : c == kWireOwn ? kWireOwn + 1 : c;
            out[2 + 3 * k] = uint8_t(v >> 16), out[3 + 3 * k] = uint8_t(v >> 8), out[4 + 3 * k] = uint8_t(v);
        }
    }
    out[24] = uint8_t(p.hurt);
    for (size_t i = 0; i < p.name.size() && i < size_t(kNameMax); ++i)
        out[25 + i] = uint8_t(p.name[i]);
}

std::vector<uint8_t> wire(const Preset& in)
{
    const Preset p = sanitized(in);
    std::vector<uint8_t> b(size_t(p.packed() ? kWirePackBytes : kWireBytes));
    uint8_t head[kWireBytes];
    encode(p, head);
    std::copy(head, head + kWireBytes, b.begin());
    if (p.packed()) {
        b[0] = uint8_t(kWirePack);
        for (int s = 0; s < 3; ++s)
            for (int k = 0; k < 4; ++k) b[size_t(kWireBytes + s * 4 + k)] = uint8_t(p.pack[kSlotHead + s] >> (8 * k));
    }
    return b;
}

std::vector<uint8_t> wireRig(uint32_t id, int as)
{
    std::vector<uint8_t> b = {uint8_t(kWireRig)};
    for (int k = 0; k < 4; ++k) b.push_back(uint8_t(id >> (8 * k)));
    b.push_back(uint8_t(as));
    return b;
}

bool decodeRig(const uint8_t* in, size_t n, uint32_t& id, int& as)
{
    if (!in || n != size_t(kWireRigBytes) || in[0] != kWireRig) return false;
    const uint32_t v = uint32_t(in[1]) | uint32_t(in[2]) << 8 | uint32_t(in[3]) << 16 | uint32_t(in[4]) << 24;
    const int c = in[5];
    if (v == 0 || c < 1 || !port::Game<port::A>::pm_known(c)) return false;
    id = v, as = c;
    return true;
}

Preset standIn(const Preset& p)
{
    Preset r = p;
    for (uint32_t& v : r.pack) v = 0;
    for (int& t : r.tint) t = -1;
    r = sanitized(r);
    r.name = p.name;
    return r;
}

bool decode(const uint8_t* in, size_t n, Preset& out)
{
    if (in && n == size_t(kWirePackBytes) && in[0] == kWirePack) {
        uint8_t b[kWireBytes];
        std::copy(in, in + kWireBytes, b);
        b[0] = uint8_t(kWireVersion);
        Preset p;
        if (!decode(b, kWireBytes, p)) return false;
        for (int s = 0; s < 3; ++s)
            for (int k = 0; k < 4; ++k) p.pack[kSlotHead + s] |= uint32_t(in[kWireBytes + s * 4 + k]) << (8 * k);
        for (int s = 0; s < 3; ++s)
            if (p.pack[kSlotHead + s] == 0) return false;
        p.pack[kSlotBody] = p.pack[kSlotTop];
        for (int k = 0; k < 2 && ((in[8] >> 7) & 1); ++k)
            if (const int c = int(in[2 + 3 * k]) << 16 | int(in[3 + 3 * k]) << 8 | int(in[4 + 3 * k]); c != kWireOwn) p.tint[kTintVeins + k] = c;
        out = sanitized(p);
        return true;
    }
    if (!in || n != size_t(kWireBytes))
        return false;
    const bool special = in[0] == kWireSpecial && in[1] > kNoSpecial && in[1] < kSpecials;
    if (!special && (in[0] != kWireVersion || !bodyOf(in[1])))
        return false;
    Preset p;
    if (special) p.special = in[1];
    else p.body = in[1];
    for (int s = kSlotHead; s < kSlots; ++s)
        p.part[s] = in[1 + s];
    p.height = in[5], p.build = in[6], p.head = in[7];
    if ((in[8] >> 7) & 1) {
        for (int s = kSlotHead; s < kSlots; ++s) p.part[s] = p.body;
        p.height = p.build = p.head = 100;   // (the colors themselves: a pack's character only, above)
    }
    for (int t = 0; t < kTintBlood; ++t)
        p.tint[t] = (in[8] >> t) & 1 ? int(in[9 + 3 * t]) << 16 | int(in[10 + 3 * t]) << 8 | int(in[11 + 3 * t]) : -1;
    if ((in[8] >> 6) & 1) p.setBlood(kBloodRainbow);
    else if ((in[8] >> 5) & 1) p.tint[kTintBlood] = int(in[15]) << 16 | int(in[16]) << 8 | int(in[17]), p.tint[kTintEye] = -1;
    p.hurt = in[24];
    p.name.clear();
    for (int i = 0; i < kNameMax && in[25 + i] != 0; ++i)
        p.name += char(in[25 + i]);
    out = sanitized(p);   // (every field checked again: a part of another group, sizes, colors, the name)
    return true;
}

namespace {
uint32_t fnv1a(const uint8_t* b, size_t n)
{
    uint32_t h = 0x811C9DC5u;
    for (size_t i = 0; i < n; ++i)
        h = (h ^ b[i]) * 0x01000193u;
    return h;
}
const char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
const char kCodePrefix[] = "HOTD-C1-", kCodePrefixPack[] = "HOTD-C2-";
}   // namespace

std::string shareCode(const Preset& p)
{
    std::vector<uint8_t> b = wire(p);
    const size_t len = b.size();
    const uint32_t h = fnv1a(b.data(), len);
    for (int k = 0; k < 4; ++k)
        b.push_back(uint8_t(h >> (8 * k)));
    std::string s = len == size_t(kWireBytes) ? kCodePrefix : kCodePrefixPack;
    const size_t n = b.size();
    for (size_t i = 0; i < n; i += 3) {   // (no padding)
        const uint32_t v = uint32_t(b[i]) << 16 | (i + 1 < n ? uint32_t(b[i + 1]) << 8 : 0) | (i + 2 < n ? uint32_t(b[i + 2]) : 0);
        s += kB64[(v >> 18) & 63];
        s += kB64[(v >> 12) & 63];
        if (i + 1 < n)
            s += kB64[(v >> 6) & 63];
        if (i + 2 < n)
            s += kB64[v & 63];
    }
    return s;
}

bool fromShareCode(const std::string& code, Preset& out)
{
    if (code.size() > size_t(kMaxCodeChars) * 2)
        return false;
    std::string c;
    for (char ch : code)
        if (ch != ' ' && ch != '\t' && ch != '\r' && ch != '\n')
            c += ch;
    const size_t pre = sizeof kCodePrefix - 1;
    if (c.size() > size_t(kMaxCodeChars) || c.size() <= pre)
        return false;
    const bool pack = c.compare(0, pre, kCodePrefixPack) == 0;
    if (!pack && c.compare(0, pre, kCodePrefix) != 0)
        return false;
    const size_t want = size_t(pack ? kWirePackBytes : kWireBytes);
    std::vector<uint8_t> b;
    uint32_t acc = 0;
    int bits = 0;
    for (size_t i = pre; i < c.size(); ++i) {
        const char* at = std::strchr(kB64, c[i]);
        if (!at || c[i] == 0)
            return false;
        acc = (acc << 6) | uint32_t(at - kB64);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            b.push_back(uint8_t(acc >> bits));
            acc &= (1u << bits) - 1;
        }
    }
    if (b.size() != want + 4 || acc != 0)
        return false;
    uint32_t h = 0;
    for (int k = 0; k < 4; ++k)
        h |= uint32_t(b[want + size_t(k)]) << (8 * k);
    if (h != fnv1a(b.data(), want))
        return false;
    return decode(b.data(), want, out);
}

Library& library()
{
    static Library l;
    return l;
}

std::string charactersDir(const std::string& prefDir)
{
    std::string d = prefDir;
    if (!d.empty() && d.back() != '/' && d.back() != '\\')
        d += '/';
    return d + "characters/";
}

namespace {
bool readText(const std::filesystem::path& p, std::string& out)
{
    std::ifstream f(p, std::ios::binary);
    if (!f)
        return false;
    std::stringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return out.size() <= 16384;   // (a preset is a few hundred bytes)
}
void addFolder(const std::string& dir, const std::string& mod, std::vector<Entry>& out)
{
    std::error_code ec;
    std::vector<std::filesystem::path> files;
    for (const auto& e : std::filesystem::directory_iterator(dir, ec))
        if (e.is_regular_file(ec) && e.path().extension() == ".ini" && e.path().filename() != "mod.ini")
            files.push_back(e.path());
    std::sort(files.begin(), files.end());
    for (const auto& f : files) {
        std::string text;
        Entry e;
        if (out.size() >= size_t(kMaxCharacters) || !readText(f, text) || !parse(text, e.preset))
            continue;
        e.file = f.string(), e.mod = mod, e.readOnly = !mod.empty();
        out.push_back(std::move(e));
    }
}
bool writeFile(const std::string& path, const Preset& p)
{
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
    return util::writeSaveFile(path, write(p), true);
}
std::string gPrefDir;
}   // namespace

void loadLibrary(const std::string& prefDir, const std::vector<std::pair<std::string, std::string>>& modFolders)
{
    Library& l = library();
    gPrefDir = prefDir;
    l.list.clear();
    addFolder(charactersDir(prefDir), "", l.list);
    for (const auto& [mod, dir] : modFolders)
        addFolder(dir, mod.empty() ? "mod" : mod, l.list);
}

int newEntry(const std::string& prefDir, const Preset& p)
{
    Library& l = library();
    if (l.list.size() >= size_t(kMaxCharacters))
        return -1;
    const std::string dir = charactersDir(prefDir);
    std::error_code ec;
    std::string path;
    for (int k = 1; k < 10000 && path.empty(); ++k) {
        const std::string c = dir + "character" + std::to_string(k) + ".ini";
        if (!std::filesystem::exists(c, ec))
            path = c;
    }
    if (path.empty() || !writeFile(path, p))
        return -1;
    Entry e;
    e.file = path, e.preset = sanitized(p);
    // (after the player's own entries, before the mods')
    size_t at = 0;
    while (at < l.list.size() && !l.list[at].readOnly)
        ++at;
    l.list.insert(l.list.begin() + std::ptrdiff_t(at), e);
    return int(at);
}

std::string newEntryName()
{
    const Library& l = library();
    std::set<std::string> own;
    for (const Entry& e : l.list)
        if (!e.readOnly && e.mod.empty())
            own.insert(e.preset.name);
    for (size_t n = own.size() + 1;; ++n) {
        const std::string name = "Character " + std::to_string(n);
        if (!own.count(name))
            return name;
    }
}

std::string copyName(const std::string& name)
{
    std::string base = name;
    const size_t sp = base.find_last_of(' ');
    if (sp != std::string::npos && sp > 0 && sp + 1 < base.size() && base.find_first_not_of("0123456789", sp + 1) == std::string::npos)
        base.erase(sp);   // ("Night Shift 2" -> "Night Shift")
    std::set<std::string> own;
    for (const Entry& e : library().list)
        if (!e.readOnly)
            own.insert(e.preset.name);
    for (int n = 2;; ++n) {
        const std::string suffix = " " + std::to_string(n);
        std::string b = base.substr(0, size_t(kNameMax) - std::min(suffix.size(), size_t(kNameMax)));
        while (!b.empty() && b.back() == ' ')
            b.pop_back();
        const std::string c = b + suffix;
        if (!own.count(c) || n > kMaxCharacters + 1)
            return c;
    }
}

int copyEntry(const std::string& prefDir, int index)
{
    Library& l = library();
    if (index < 0 || index >= int(l.list.size()) || l.list[size_t(index)].rigChar >= 0)   // (makerpolish: a rigged character's
        return -1;                                                                         // preset is a placeholder: no copy)
    Preset p = l.list[size_t(index)].preset;
    p.name = copyName(p.name);
    return newEntry(prefDir, p);
}

bool saveEntry(int index, const Preset& p)
{
    Library& l = library();
    if (index < 0 || index >= int(l.list.size()) || l.list[size_t(index)].readOnly)
        return false;
    if (!writeFile(l.list[size_t(index)].file, p))
        return false;
    l.list[size_t(index)].preset = sanitized(p);
    return true;
}

bool renameEntry(int index, const std::string& name)
{
    Library& l = library();
    if (index < 0 || index >= int(l.list.size()))
        return false;
    Preset p = l.list[size_t(index)].preset;
    p.name = name;
    return saveEntry(index, p);
}

bool deleteEntry(int index)
{
    Library& l = library();
    if (index < 0 || index >= int(l.list.size()) || l.list[size_t(index)].readOnly)
        return false;
    std::error_code ec;
    std::filesystem::remove(l.list[size_t(index)].file, ec);
    l.list.erase(l.list.begin() + index);
    return !ec;
}

bool takeRemote(int seat, const uint8_t* bytes, size_t n, uint64_t nowMs)
{
    Library& l = library();
    if (seat < 0 || seat > 3)
        return false;
    Preset p;
    uint32_t rig = 0;
    int as = 0;
    if (!decodeRig(bytes, n, rig, as) && !decode(bytes, n, p)) {
        l.remote[seat] = false, l.remoteRig[seat] = 0;   // (not a preset: the seat's normal character)
        return false;
    }
    const bool same = l.remote[seat] && l.remoteRig[seat] == rig && l.remoteAs[seat] == as && (rig != 0 || l.remotePreset[seat] == p);
    if (same)
        return true;   // (the sender repeats it every second)
    if (l.remote[seat] && nowMs - l.remoteTick[seat] < kRemoteGapMs && nowMs >= l.remoteTick[seat])
        return false;   // (rate limit: a change at most every kRemoteGapMs)
    l.remote[seat] = true, l.remotePreset[seat] = p, l.remoteTick[seat] = nowMs;
    l.remoteRig[seat] = rig, l.remoteAs[seat] = as;
    l.remoteStand[seat] = p.packed() ? standIn(p) : Preset{};
    return true;
}

void clearRemote()
{
    Library& l = library();
    for (int s = 0; s < 4; ++s)
        l.remote[s] = false, l.remoteTick[s] = 0, l.remoteRig[s] = 0;
}

}   // namespace hotd::game::charmaker

namespace hotd::game::charmaker {
int entryBase(const Entry& e, int seat)
{
    if (e.rigChar >= 0) {   // rigchars: its base, else the seat's own (Rogan for seats 1 / 3, G for 2 / 4)
        const auto& d = modchars::list();
        const int b = size_t(e.rigChar) < d.size() ? d[size_t(e.rigChar)].c.base : 0;
        return b > 0 ? b : (seat & 1) ? 2 : 1;
    }
    if (e.preset.packed()) return (seat & 1) ? 2 : 1;
    return e.preset.female() ? 5 : 1;
}
} // namespace hotd::game::charmaker
