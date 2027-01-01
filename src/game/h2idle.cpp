#include "game/h2idle.h"

#include "assets/model_import.h"

#include <algorithm>
#include <filesystem>
#include <initializer_list>

namespace hotd::game {
namespace {

struct Row {
    const char* body;
    const char* clip;   // family_place (the same on the PC copy and on the cartridge)
    const char* other = nullptr;   // for a file without it
    const char* old = nullptr;     // (and one without that)
};
// Creatures: the motion they wait for their turn to attack in (user 12-28: "how do the creatures stand idle when they are
// waiting to attack you? that should be the animation"), from HOTD2's program: Hod2.exe's list per skeleton (0x59192C, then
// the way it fights), of which the waiting state (0x455000) plays the first or the second; the second here, which it draws
// 7 times in 10 (0x5651C4). The little ones have a list of their own (0x591660). A pack of an older importer lacks some:
// then the zombies' second, then the stance used before. Bosses: the stance they show their weak
// spot in, place 14 of their family for the Magician and the Emperor (the user named them). The Hierophant's and
// Strength's place 14 are leaps, not stances: their standing clips. Each picked against its picture.
constexpr Row kIdle[] = {
    {"harold", "debu_17", "zom_55", "zom_52"},      // Bob
    {"znassb", "zom_55", "zom_52", "zom_19"},       // Ryan
    {"znchain", "cha_05", "zom_55", "zom_52"},      // Max, with his chainsaw
    {"zndina", "cha_13", "zom_55", "zom_52"},       // Eric
    {"zngold", "zom_51", "gold_05"},                // Goldman after his change: his one motion in the ending (endevtbl.bin 0x2350)
    {"znnick", "nick_07"},                          // Ricky
    {"znnickb", "nick_07"},                         // Patrick
    {"znsam2", "zom_55", "zom_52", "zom_19"},       // David
    {"znsam2b", "zom_55", "zom_52", "zom_19"},      // Steve
    {"znjikken1", "ebi_11", "zom_55", "zom_52"},
    {"znele", "ebi_11", "zom_55", "zom_52"},        // Franklin
    {"znebi2", "ebi_11", "ebi_10"},                 // the Ebitans
    {"znebi3", "ebi_11", "ebi_10"},
    {"znebi4", "ebi_11", "ebi_10"},
    {"znjoe", "ksei_04", "zom_55", "zom_52"},       // Peter
    {"znkage", "zom_55", "zom_52", "kage_14"},      // Kageo
    {"znkager", "zom_55", "zom_52", "zom_19"},
    {"znkagex", "skag_08", "zom_55", "zom_52"},     // Ken
    {"znken", "zom_55", "zom_52", "zom_19"},        // Gregory
    {"znonoo", "ono_12", "zom_55", "zom_52"},       // Johnny, with his axes
    {"znonoopa", "ono_12", "zom_55", "zom_52"},     // Cecil
    {"zsass", "szom_13", "szom_01", "szom_05"},     // Mickey, Lance, Randy: down on their hands
    {"zslman", "szom_13", "szom_01", "szom_05"},
    {"zstin", "szom_13", "szom_01", "szom_05"},
    {"samson", "hod1_28"},    {"boss2", "boss2_28"},  {"b6boss2", "boss2_28"}, {"boss4", "boss4_26"},
    {"b6boss4", "boss4_26"},  {"boss5", "boss5_14"},  {"b6boss5", "boss5_14"}, {"boss4_hod1", "boss5_14"},
    {"boss6", "boss6_14"},
    // Judgment: Kuarl crouched with the axe, both soles on the floor (place 14 of boss1, as above); Zeal in the air
    {"boss1q", "boss1_14"},   {"boss1z", "boss1_35"},   {"b6boss1z", "boss1_35"},
};

}   // namespace

const char* h1IdleMotion(int type)
{
    switch (type) {
    case 24: case 57: case 30: case 32: case 84:   // Kageo, Bourbon, Samson, Gilmore (the drum), Burner
        return "MO_z_kamae";                        // (the zombies' stance, arms forward)
    default: return nullptr;
    }
}

namespace {
const Row* rowOf(const std::string& rigFile)
{
    std::string body = std::filesystem::path(rigFile).stem().string();
    for (char& c : body) c = char(c >= 'A' && c <= 'Z' ? c + 32 : c);
    for (const Row& r : kIdle)
        if (body == r.body) return &r;
    // the civilians: standing still (user 2026-12-28: the pack page's "looks like shes doing martial arts")
    static constexpr Row kPeople = {"hito_", "people_147"};
    if (body.rfind("hito_", 0) == 0) return &kPeople;
    return nullptr;
}
}   // namespace

const char* h2IdleClip(const std::string& rigFile)
{
    const Row* row = rowOf(rigFile);
    return row ? row->clip : nullptr;
}

float h2IdleYaw(const std::string& rigFile)
{
    const char* c = h2IdleClip(rigFile);
    return c && (std::string(c) == "boss5_14" || std::string(c) == "boss6_14") ? 90.0f : 0.0f;
}

namespace {
// the walks up to the player: the third and fourth of the body's list (the approaching state 0x454E60 draws one of the
// two); a creature not here: the zombies'
struct Walk {
    const char* body;
    const char* a;
    const char* b = nullptr;
};
constexpr Walk kWalks[] = {
    {"harold", "debu_19", "debu_11"}, {"znchain", "cha_02"},          {"zndina", "cha_09", "cha_10"}, {"znnick", "nick_01", "nick_03"},
    {"znnickb", "nick_01", "nick_03"}, {"znjikken1", "ebi_13", "ebi_02"}, {"znele", "ebi_13", "ebi_02"},  {"znebi2", "ebi_13", "ebi_02"},
    {"znebi3", "ebi_13", "ebi_02"},   {"znebi4", "ebi_13", "ebi_02"},  {"znjoe", "ksei_07", "zom_25"},  {"znkage", "kage_16", "kage_13"},
    {"znkager", "kage_16", "kage_13"}, {"znkagex", "skag_12", "skag_04"}, {"znonoo", "ono_18", "ono_10"}, {"znonoopa", "ono_18", "ono_10"},
    {"zsass", "szom_31"},             {"zslman", "szom_31"},           {"zstin", "szom_31"},
};

// the clip of that family and place moved to `to` (from after it); false: the file has none there
bool bring(ImportSkin& skin, const char* want, size_t to)
{
    const std::string key = std::string(want) + "_m";
    for (auto c = skin.clips.begin() + std::ptrdiff_t(std::min(to, skin.clips.size())); c != skin.clips.end(); ++c) {
        const size_t at = c->name.find(key);   // ("still_zom_19_m962": a label before it)
        if (at == std::string::npos || (at && c->name[at - 1] != '_')) continue;
        std::rotate(skin.clips.begin() + std::ptrdiff_t(to), c, c + 1);
        return true;
    }
    return false;
}
bool firstOf(ImportSkin& skin, std::initializer_list<const char*> wants)
{
    for (const char* want : wants)
        if (want && bring(skin, want, 0)) return true;
    return false;
}
}   // namespace

bool h2IdleFirst(ImportSkin& skin, const std::string& rigFile)
{
    const Row* row = rowOf(rigFile);
    return row && firstOf(skin, {row->clip, row->other, row->old});
}

namespace {
size_t walksAfter(ImportSkin& skin, const std::string& rigFile);   // how many
}
void h2WalksNext(ImportSkin& skin, const std::string& rigFile) { walksAfter(skin, rigFile); }
void h2WalkFirst(ImportSkin& skin, const std::string& rigFile)
{
    if (h2IdleFirst(skin, rigFile))
        if (const size_t n = walksAfter(skin, rigFile)) std::rotate(skin.clips.begin(), skin.clips.begin() + 1, skin.clips.begin() + std::ptrdiff_t(1 + n));
}

namespace {
size_t walksAfter(ImportSkin& skin, const std::string& rigFile)
{
    const std::string body = std::filesystem::path(rigFile).stem().string();
    if (body == "zngold" || (body != "harold" && body.rfind("zn", 0) != 0 && body.rfind("zs", 0) != 0)) return 0;
    const Walk* own = nullptr;
    for (const Walk& w : kWalks)
        if (body == w.body) own = &w;
    size_t to = 1;
    if (own)
        for (const char* w : {own->a, own->b})
            if (w && bring(skin, w, to)) ++to;
    if (to == 1)   // (the zombies' own, or an older importer's rig)
        for (const char* w : {"zom_72", "zom_25"})
            if (bring(skin, w, to)) ++to;
    return to - 1;
}
}   // namespace

bool h2StandFirst(ImportSkin& skin, const std::string& rigFile)
{
    const std::string body = std::filesystem::path(rigFile).stem().string();
    if (body.rfind("zs", 0) == 0 && firstOf(skin, {"szom_01", "szom_05"})) return true;   // (the little ones: the zombies' stance would hold them off the floor there)
    const bool creature = body == "harold" || (body.rfind("zn", 0) == 0 && body != "zngold");
    return (creature && firstOf(skin, {"zom_55"})) || h2IdleFirst(skin, rigFile);
}

}   // namespace hotd::game
