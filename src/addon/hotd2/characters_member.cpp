// HOTD2 add-on: the characters-hotd2 member (characters_member.h). The cards, their names (the HOTD wiki's where it
// names a body, else HOTD2's file name), groups and the Character Creator's lines: the prototype's charpack.py,
// frontpack.py and creatorkeys.py.
#include "addon/hotd2/characters_member.h"

#include "addon/hotd2/character.h"
#include "addon/hotd2/character_passes.h"
#include "addon/hotd2/dtpk.h"
#include "addon/hotd2/gallery_creatures.h"
#include "addon/hotd2/gun_part.h"
#include "addon/hotd2/items.h"
#include "addon/hotd2/no_children.h"
#include "addon/hotd2/pc_clips.h"
#include "addon/hotd2/recap_cards.h"
#include "addon/hotd2/small_members.h"
#include "util/file64.h"

#include <cstdio>

namespace hotd::hotd2 {

namespace {

struct Card {
    const char* body;
    const char* name;       // 20 characters at most, no two the same
    const char* category;   // player, human, creature, boss
    int order;              // 0: none (Character Select's HOTD2 tab: these first)
    const char* creator;    // the Character Creator's line, nullptr: none
    const char* creatorNot;
    const char* voice;      // HOTD1's cries by name (rogan, g)
    int hurt, hurts;        // its own cries: samples of the common voice bank
    int chapter;            // the chapter it is in (0: not said; most are not read from the cartridge)
};

constexpr const char* kTops = "hito_gal, hito_gal3, hito_galaa, tutorial";   // (bottoms that leave these waists open)
constexpr const char* kKageNot = "znken, znchain";

constexpr Card kCards[] = {
    {"player1", "James Taylor", "player", 1, "male", nullptr, nullptr, 0, 2},
    {"player2", "Gary Stewart", "player", 2, "male", nullptr, nullptr, 2, 3},
    {"player3", "Amy Crystal", "human", 11, "female"},   // (HOTD2's players are the two seats; everyone else a human)
    {"player4", "Harry Harris", "human", 12, "male"},
    {"player_gold", "Caleb Goldman", "human", 13, "male"},
    {"logan", "Thomas Rogan (HOTD2)", "human", 3, "male", nullptr, "rogan"},
    {"hou", "G (HOTD2)", "human", 4, "male", nullptr, "g"},
    {"logan_hod1", "Thomas Rogan (RECAP)", "human", 5, "male, colors", nullptr, "rogan"},
    {"hou_hod1", "G (RECAP)", "human", 6, "male, colors", nullptr, "g"},
    {"curien", "Dr. Curien (RECAP)", "human", 7, "male, colors"},
    {"deka_otoko", "deka_otoko", "human", 0, "male, own bottom"},
    {"deka_musume", "deka_musume", "human", 0, "female, own bottom"},
    {"tutorial", "tutorial", "human", 10, "female"},
    {"hito_baba", "hito_baba", "human", 0, "female", kTops},
    {"hito_babann", "hito_babann", "human", 0, "female", kTops},
    {"hito_buru", "hito_buru", "human", 0, "male"},
    {"hito_fem", "hito_fem", "human", 0, "male"},
    {"hito_gal", "hito_gal", "human", 0, "female"},
    {"hito_gal3", "hito_gal3", "human", 0, "female"},
    {"hito_galaa", "hito_galaa", "human", 0, "female"},
    {"hito_galjk", "hito_galjk", "human", 0, "female"},
    {"hito_galjkaa", "hito_galjkaa", "human", 0, "female"},
    {"hito_man", "hito_man", "human", 0, "male"},
    {"hito_man2", "hito_man2", "human", 0, "male"},
    {"hito_manbest", "hito_manbest", "human", 0, "male"},
    {"hito_mario", "hito_mario", "human", 0, "male"},
    {"hito_mario2", "hito_mario2", "human", 0, "male"},
    {"hito_marioaa", "hito_marioaa", "human", 0, "male"},
    {"hito_oyaji", "hito_oyaji", "human", 0, "male"},
    {"hito_oyaji2", "hito_oyaji2", "human", 0, "male"},
    {"hito_oyajiaa", "hito_oyajiaa", "human", 0, "male"},
    {"hito_oyajisagyo", "hito_oyajisagyo", "human", 0, "male"},
    {"harold", "Bob", "creature", 0, "creature, colors"},
    {"char_adv04_2", "char_adv04_2", "creature", 0, nullptr},
    // Chapter 1's boss (judgment.h): the armored body and the flying one
    {"boss1q", "Judgment: Kuarl", "boss", 0, nullptr, nullptr, nullptr, 0, 0, 1},
    {"boss1z", "Judgment: Zeal", "boss", 0, nullptr, nullptr, nullptr, 0, 0, 1},
    {"boss2", "Hierophant", "boss", 0, "creature, colors"},
    {"boss4", "Strength", "boss", 0, "creature, colors"},
    {"boss5", "Magician", "boss", 0, "creature, colors"},
    {"boss4_hod1", "Magician (RECAP)", "boss", 8, "creature, colors"},
    {"boss6", "Emperor", "boss", 0, "creature, colors"},
    {"b6boss1z", "Emperor (Judgment)", "boss", 0, nullptr},
    {"b6boss2", "Emperor (Hierophant)", "boss", 0, nullptr},
    {"b6boss4", "Emperor (Strength)", "boss", 0, nullptr},
    {"b6boss5", "Emperor (Magician)", "boss", 0, nullptr},
    {"samson", "Samson", "creature", 9, "creature, colors"},
    {"znassb", "Ryan", "creature", 0, "creature"},
    {"znchain", "Max", "creature", 0, "creature, keep belt"},
    {"zndina", "Eric", "creature", 0, "creature"},
    {"zngold", "Goldman (Zombie)", "human", 0, "male"},   // (Goldman after his change: only in cut-scenes, with the people as the zombie Sophie is; a zombie's skeleton, so none of the men's parts)
    {"znnick", "Ricky", "creature", 0, "creature"},
    {"znnickb", "Patrick", "creature", 0, "creature"},
    {"znsam2", "David", "creature", 0, "creature"},
    {"znsam2b", "Steve", "creature", 0, "creature"},
    {"znjikken1", "znjikken1", "creature", 0, "creature", "znchain"},
    {"znjoe", "Peter", "creature", 0, "creature"},
    {"znkage", "Kageo", "creature", 0, "creature", kKageNot},
    {"znkager", "znkager", "creature", 0, "creature", kKageNot},
    {"znkagex", "Ken", "creature", 0, "creature", "znchain"},
    {"znken", "Gregory", "creature", 0, "creature", "znchain"},
    {"znebi2", "Ebitan (green)", "creature", 0, "creature"},
    {"znebi3", "Ebitan (brown)", "creature", 0, "creature"},
    {"znebi4", "Ebitan (black)", "creature", 0, "creature"},
    {"znele", "Franklin", "creature", 0, "creature"},
    {"znonoo", "Johnny", "creature", 0, "creature"},
    {"znonoopa", "Cecil", "creature", 0, "creature"},
    {"zsass", "Mickey", "creature", 0, "creature"},
    {"zslman", "Lance", "creature", 0, "creature"},
    {"zstin", "Randy", "creature", 0, "creature"},
    // on the cartridge, never spawned by the arcade (its event scripts walked, 2026-12-30): by their file names, last
    {"znjikken2", "znjikken2", "creature", 0, "creature", "znchain"},
    {"znkagey", "znkagey", "creature", 0, "creature", kKageNot},
    {"znred", "znred", "creature", 0, "creature"},
    {"znmacho", "znmacho", "creature", 0, "creature"},
    {"znmachob", "znmachob", "creature", 0, "creature"},
};

constexpr const char* kCryBank = "HOD2DAT_COMMON_VO.bin";
constexpr int kCryRate = 22050;

std::string text(const std::filesystem::path& p)
{
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}

bool writeFile(const std::filesystem::path& path, const std::string& data)
{
    std::FILE* f = hotd::fopenLong(text(path), "wb");
    const bool ok = f && std::fwrite(data.data(), 1, data.size(), f) == data.size();
    return f && std::fclose(f) == 0 && ok;
}

std::string monoWave(const std::vector<int16_t>& pcm, int rate)
{
    std::string out;
    auto le = [&](uint32_t v, int n) {
        for (int i = 0; i < n; ++i) out += char(v >> (8 * i) & 0xFF);
    };
    const uint32_t bytes = uint32_t(pcm.size() * 2);
    out += "RIFF", le(36 + bytes, 4), out += "WAVEfmt ", le(16, 4);
    le(1, 2), le(1, 2), le(uint32_t(rate), 4), le(uint32_t(rate) * 2, 4), le(2, 2), le(16, 2), out += "data", le(bytes, 4);
    for (int16_t v : pcm) le(uint16_t(v), 2);
    return out;
}

// the players' hurt cries as sounds\<who>_hurt<n>.wav; false: not all of them are on this cartridge
bool writeCries(const Cart& cart, const std::filesystem::path& dir, std::vector<std::string> (&names)[2])
{
    Volume v;
    std::string err;
    if (!cart.volume(Cart::kSoundVolume, v, err)) return false;
    const auto f = v.find(kCryBank);
    if (f == v.end()) return false;
    const std::vector<uint8_t> bank(cart.bytes(f->second), cart.bytes(f->second) + f->second.size);
    for (const Card& c : kCards) {
        if (!c.hurts) continue;
        const int who = c.hurt ? 1 : 0;
        for (int i = 0; i < c.hurts; ++i) {
            const std::vector<int16_t> pcm = bankSample(bank, c.hurt + i);
            const std::string name = std::string(who ? "gary" : "james") + "_hurt" + std::to_string(i + 1) + ".wav";
            if (pcm.empty() || !writeFile(dir / name, monoWave(pcm, kCryRate))) return false;
            names[who].push_back(name);
        }
    }
    return true;
}

// HOTD2's zombies' hurt cries (hurt A, hurt B, the short death B: creature_voices_member.cpp's samples)
const std::vector<int> kZombieCries{49, 51, 56};
// HOTD2's citizens' (user 2026-12-28), the only two without words that are no death scream: the men's grunt (210_M), the
// women's shriek (200_Y_W)
const std::vector<int> kManCries{19}, kWomanCries{7};
int citizenOf(const Card& c)   // -1: no citizen; 0 a man, 1 a woman
{
    if (std::string(c.body).rfind("hito_", 0) != 0) return -1;
    return std::string(c.creator ? c.creator : "").rfind("female", 0) == 0 ? 1 : 0;
}

// the screams of a fall (mod.ini fall_sound; user 2026-12-28): their death sounds in HOTD2, the Magician's long cry
struct Fall {
    const char* file;
    const char* bank;
    int sample;
};
constexpr Fall kFalls[] = {
    {"man_fall.wav", kCryBank, 28},   {"old_man_fall.wav", kCryBank, 18},          {"woman_fall.wav", kCryBank, 5},
    {"zombie_fall.wav", "HOD2DAT_STAGE_COM2.bin", 57}, {"magician_fall.wav", "HOD2DAT_STAGE5_SE.bin", 33},
};

// a sample of a sound bank as sounds\<name>; false: not on this cartridge
bool writeBankSample(const Cart& cart, const std::filesystem::path& dir, const char* bankName, int sample, const std::string& name)
{
    Volume v;
    std::string err;
    if (!cart.volume(Cart::kSoundVolume, v, err)) return false;
    const auto f = v.find(bankName);
    if (f == v.end()) return false;
    const std::vector<uint8_t> bank(cart.bytes(f->second), cart.bytes(f->second) + f->second.size);
    const std::vector<int16_t> pcm = bankSample(bank, sample);
    return !pcm.empty() && writeFile(dir / name, monoWave(pcm, kCryRate));
}

// samples as sounds\<who>_hurt<n>.wav; false: not all of them are on this cartridge
bool writeBankCries(const Cart& cart, const std::filesystem::path& dir, const char* bankName, const std::vector<int>& samples,
                    const std::string& who, std::vector<std::string>& names)
{
    for (const int sample : samples) {
        const std::string name = who + "_hurt" + std::to_string(names.size() + 1) + ".wav";
        if (!writeBankSample(cart, dir, bankName, sample, name)) return false;
        names.push_back(name);
    }
    return true;
}

// where each body appears (HOTD2's event tables say which bodies each stage loads); not listed: not said
struct Appears {
    const char* body;
    const char* chapters;
};
constexpr Appears kAppears[] = {
    {"player1", "1, 2, 3, 4, 5, 6, intro, ending"},
    {"player2", "1, 2, 3, 4, 5, 6, intro, ending"},
    {"player3", "1, 2, 3, 4, intro, ending"},
    {"player4", "1, 2, 3, 4, intro, ending"},
    {"player_gold", "2, 3, 4, 5, 6, intro, recap"},
    {"logan", "ending"},
    {"hou", "1, intro, ending"},
    {"logan_hod1", "recap"},
    {"hou_hod1", "recap"},
    {"curien", "recap"},
    {"deka_musume", "6"},
    {"tutorial", "training"},
    {"hito_baba", "1, training"},
    {"hito_babann", "2, ending"},
    {"hito_buru", "3, 4, training"},
    {"hito_fem", "1, training"},
    {"hito_gal", "1, 2, 3"},
    {"hito_galaa", "2"},
    {"hito_galjk", "2, 3"},
    {"hito_galjkaa", "2, training"},
    {"hito_man", "1, 2, 3, intro, ending"},
    {"hito_man2", "3, training"},
    {"hito_manbest", "4, ending, training"},
    {"hito_mario", "1, 2, 3, intro, ending, training"},
    {"hito_mario2", "3"},
    {"hito_marioaa", "1"},
    {"hito_oyaji", "2, 3, intro, training"},
    {"hito_oyaji2", "2, 3"},
    {"hito_oyajiaa", "2, 4"},
    {"hito_oyajisagyo", "4, ending"},
    {"harold", "2, 3"},
    {"boss2", "2, 5"},
    {"boss4", "3, 4"},
    {"boss5", "5"},
    {"boss4_hod1", "recap"},
    {"boss6", "5, 6, intro"},
    {"b6boss1z", "6"},
    {"b6boss2", "6"},
    {"b6boss4", "6"},
    {"b6boss5", "6"},
    {"samson", "recap"},
    {"znassb", "4, 5"},
    {"znchain", "1, 2"},
    {"zndina", "6"},
    {"zngold", "ending"},
    {"znnick", "3, 5"},
    {"znnickb", "5"},
    {"znsam2", "1, 2, 3, 5, 6, intro, training"},
    {"znsam2b", "1, 2, 3, training"},
    {"znjikken1", "6"},
    {"znjoe", "5, 6"},
    {"znkage", "2, 3, 4, 6, training"},
    {"znkager", "2"},
    {"znkagex", "4, 6"},
    {"znken", "4"},
    {"znebi2", "1, 2, 3, intro, training"},
    {"znebi3", "3, 6"},
    {"znebi4", "2"},
    {"znele", "6"},
    {"znonoo", "1, 2, 3, 6, training"},
    {"znonoopa", "2, 3"},
    {"zsass", "2, 6"},
    {"zslman", "5, 6"},
    {"zstin", "1, 2, 6"},
};

// the Emperor and the forms he takes (silent, user 2026-12-28: BOSS6_KIIN_22, all that Hod2.exe plays when he is hit, is no cry of his)
bool isEmperor(const Card& c) { return std::string(c.body) == "boss6" || std::string(c.body).rfind("b6boss", 0) == 0; }
// whose cry it has when it is hurt (user's picks 2026-12-28): Rogan and G their own, the Magicians theirs, a man's / woman's of
// HOTD1's civilians; HOTD2's zombies and bosses their own files (kZombieCries), its citizens theirs (kManCries / kWomanCries), the Emperor none (isEmperor);
// the changed Goldman the one he makes in the ending
bool zombieCries(const Card& c)
{
    const std::string category = c.category, body = c.body;
    return (category == "creature" && body != "samson") || (category == "boss" && body != "boss5" && body != "boss4_hod1" && !isEmperor(c));
}
const char* voiceOf(const Card& c)
{
    const std::string body = c.body;
    if (c.voice) return c.voice;
    if (isEmperor(c)) return "silent";
    if (body == "curien") return "curien";
    if (body == "zngold") return "creature";   // (its file is not on the cartridge)
    if (body == "samson") return "large creature";
    if (body == "boss5" || body == "boss4_hod1") return "magician";
    if (zombieCries(c)) return "creature";   // (the files are not on the cartridge)
    return body == "player3" || (c.creator && std::string(c.creator).rfind("female", 0) == 0) ? "woman" : "man";
}

// its fall's file (kFalls), nullptr: by its voice
const char* fallOf(const Card& c)
{
    const std::string body = c.body;
    if (body == "boss5") return "magician_fall.wav";
    if (zombieCries(c) || body == "zngold") return "zombie_fall.wav";
    if (body == "player3" || citizenOf(c) == 1) return "woman_fall.wav";
    if (body == "player_gold" || body.rfind("hito_oyaji", 0) == 0) return "old_man_fall.wav";
    return body == "player4" || citizenOf(c) == 0 ? "man_fall.wav" : nullptr;
}

std::string section(const Card& c, const std::vector<std::string>& cries, bool falls, const RecapCard* recap = nullptr)
{
    const std::string body = c.body, category = c.category;
    std::string s = "\r\n[character]\r\n; HOTD2 " + body + "\r\nname = " + (recap ? recap->name : c.name) + "\r\nrig = rig/" +
                    body + ".glb\r\n";
    const bool zombie = category == "creature" || body == "zngold";   // (the body's group: what its cards and motions go by)
    if (c.creator) s += std::string("creator = ") + c.creator + "\r\n";
    if (c.creatorNot) s += std::string("creator_not = ") + c.creatorNot + "\r\n";
    s += std::string("group = ") + (zombie ? "creature" : "human") + "\r\ncategory = " + category +
         "\r\nfranchise = HOTD2\r\nbase = seat\r\n";
    if (c.order) s += "order = " + std::to_string(c.order) + "\r\n";
    if (c.chapter) s += "chapter = " + std::to_string(c.chapter) + "\r\n";
    // (the recap's cards carry their own "chapter = recap" in their lines)
    for (const Appears& a : kAppears)
        if (body == a.body && !recap) s += std::string("chapter = ") + a.chapters + "\r\n";
    if (recap) s += recap->lines;
    // the HOTD1 recap's bodies bleed red at the default color, as in HOTD1 (mod.ini blood =; game/body_blood.h)
    if (body.find("_hod1") != std::string::npos || body == "curien" || body == "samson") s += "blood = red\r\n";
    const bool bare = body.rfind("hito_", 0) == 0;
    const bool gunCard = body == "deka_otoko" || body == "deka_musume" || body == "tutorial";
    if (bare || gunCard) s += std::string("gallery_gun = off\r\nattach.05_R_hand = parts\\") + (bare ? "grip" : "gun") + ".glb\r\n";
    if (!cries.empty()) {
        s += "hurt_sound = ";
        for (size_t i = 0; i < cries.size(); ++i) s += (i ? ", " : "") + cries[i];
        s += "\r\n";
    } else s += std::string("voice = ") + voiceOf(c) + "\r\n";
    if (const char* file = falls ? fallOf(c) : nullptr) s += std::string("fall_sound = ") + file + "\r\n";
    return s;
}

} // namespace

BuildResult charactersMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress,
                             std::vector<std::string>& notes, std::string& err, PcGame* pc)
{
    std::error_code ec;
    for (const char* dir : {"rig", "parts", "sounds", "items"}) std::filesystem::create_directories(root / dir, ec);
    if (ec) {
        err = "cannot make " + text(root) + ": " + ec.message();
        return BuildResult::Failed;
    }
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    CharacterBuilder builder(cart, files);

    std::vector<std::string> cries[2];
    if (!writeCries(cart, root / "sounds", cries)) {
        cries[0].clear(), cries[1].clear();
        notes.push_back("James's and Gary's hurt cries are not on your cartridge: they will cry with the game's own voices.");
    }

    std::vector<std::string> zombies;
    if (!writeBankCries(cart, root / "sounds", "HOD2DAT_STAGE_COM2.bin", kZombieCries, "zombie", zombies)) {
        zombies.clear();
        notes.push_back("The zombies' hurt cries are not on your cartridge: as playable characters they cry with HOTD1's zombies' voice.");
    }

    std::vector<std::string> citizens[2];
    if (!writeBankCries(cart, root / "sounds", kCryBank, kManCries, "man", citizens[0]) ||
        !writeBankCries(cart, root / "sounds", kCryBank, kWomanCries, "woman", citizens[1])) {
        citizens[0].clear(), citizens[1].clear();
        notes.push_back("The citizens' hurt cries are not on your cartridge: they will cry as HOTD1's.");
    }

    bool falls = true;
    for (const Fall& f : kFalls) falls = falls && writeBankSample(cart, root / "sounds", f.bank, f.sample, f.file);
    if (!falls) notes.push_back("The screams of a fall are not all on your cartridge: the characters scream with the game's own voices.");

    std::string ini = "; Characters (built from your own HOTD2 copy; never share)\r\n[mod]\r\nname = Characters\r\n"
                      "author = ReWrithe\r\nversion = 1\r\ntype = models\r\nmodels = both\r\n"
                      "; rig bodies: HOTD2's own colors lit by the scene\r\nlighting = source\r\n";
    std::string missing;
    const int total = int(std::size(kCards)) + 1;
    int done = 0, written = 0;
    for (const Card& c : kCards) {
        if (progress && !progress(done++, total, c.body)) return BuildResult::Cancelled;
        if (isChildBody(c.body)) {
            err = std::string("a child's body is in the character list: ") + c.body;
            return BuildResult::Failed;
        }
        const RecapCard* recap = pc ? recapCard(c.body) : nullptr;
        CharacterModel model;
        CharacterStats stats;
        if (recap) {
            if (!buildRecapCard(*pc, builder, *recap, model, err)) return BuildResult::Failed;
            ini += section(c, {}, falls, recap);
            if (c.creator) creatorTags(model, c.body);
            if (!writeCharacterGlb(model, text(root / "rig" / (std::string(c.body) + ".glb")), err)) return BuildResult::Failed;
            if (std::string(c.body) == "boss4_hod1") {
                std::string loops;
                if (!recapMagicianLoops(*pc, root, loops, err)) return BuildResult::Failed;
                ini += loops;
            }
            ++written;
            continue;
        }
        const Body* body = builder.body(c.body);
        if (!body) {
            missing += (missing.empty() ? "" : ", ") + std::string(c.name);
            continue;
        }
        if (!builder.build(*body, model, stats, err)) return BuildResult::Failed;
        if (std::string(c.body) == "player1" && (!writeGunPart(model, root / "parts" / "gun.glb", err) || !writeGripPart(model, root / "parts" / "grip.glb", err))) return BuildResult::Failed;
        skinWaist(model);
        if (!chestUnderHips(model, err)) return BuildResult::Failed;
        redBlood(model);
        if (std::string(c.body) == "logan" && !tuckRogansJacket(model)) return err = "logan: his jacket is not as expected", BuildResult::Failed;
        if (holdsGun(c.body)) splitGun(model);
        if (pc && hasPcClips(c.body) && !addPcClips(*pc, model, err)) return BuildResult::Failed;   // (pc_clips.h)
        labelClips(model);
        orderClips(model);
        if (c.creator) creatorTags(model, c.body);
        if (!writeCharacterGlb(model, text(root / "rig" / (std::string(c.body) + ".glb")), err)) return BuildResult::Failed;
        ini += section(c, c.hurts ? cries[c.hurt ? 1 : 0] : citizenOf(c) >= 0 ? citizens[citizenOf(c)] : zombieCries(c) ? zombies
                          : std::string(c.body) == "zngold" && zombies.size() == 3 ? std::vector<std::string>{zombies[2]}   // (his one sound in the ending: 0xD17A9 zombie_018)
                          : std::vector<std::string>{}, falls);
        if (std::string(c.body) == "boss5") {
            std::string loops;
            if (!magicianRigLoops(builder, root, loops, err)) return BuildResult::Failed;
            ini += loops;
        }
        ++written;
        files.dropCache();
    }
    if (!written) {
        err = "no character could be read from the cartridge";
        return BuildResult::Failed;
    }
    if (!missing.empty()) notes.push_back("Not on the arcade cartridge, so left out: " + missing + ".");

    if (progress && !progress(done, total, "items")) return BuildResult::Cancelled;
    std::string items;
    if (!writeItems(files, root / "items", items, err)) return BuildResult::Failed;
    if (!writeGalleryCreatures(builder, root / "items", items, err)) return BuildResult::Failed;
    if (!writeFile(root / "mod.ini", ini + items)) {
        err = "cannot write the characters' mod.ini";
        return BuildResult::Failed;
    }
    return BuildResult::Ok;
}

} // namespace hotd::hotd2
