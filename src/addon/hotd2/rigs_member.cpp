// HOTD2 add-on: the rig members (rigs_member.h). Our own code.
#include "addon/hotd2/uv_mirror.h"
#include "addon/hotd2/rigs_member.h"
#include "addon/hotd2/cancel.h"

#include "addon/hotd2/character.h"
#include "addon/hotd2/character_passes.h"
#include "addon/hotd2/civ_fit.h"
#include "addon/hotd2/no_children.h"
#include "addon/hotd2/rig_damage.h"
#include "addon/hotd2/prop_parts.h"
#include "addon/hotd2/tank_figure.h"
#include "addon/hotd2/zombie_parts.h"
#include "util/file64.h"

#include <cstdio>
#include <span>

namespace hotd::hotd2 {

namespace {

// THE table of which HOTD2 body stands in for which HOTD1 creature types, by role and weapon (docs/names.md).
struct Rig {
    const char* body;
    const char* replaces;
    double rollL = 0, rollR = 0;   // the upper arms' bind roll, degrees: HOTD2's elbows fold as HOTD1's motions bend them
    const char* keep = nullptr;    // the parts whose HOTD1 models stay (rigged_characters.md keep =)
};
constexpr Rig kZombies[] = {
    {"znsam2", "type11", 171.0, 140.4},
    {"znsam2b", "type28", 171.0, 140.4},
    {"znnick", "type16", 171.0, 140.4},   // (Simon: the user, 2026-12-30)
    {"znonoo", "type29", 171.0, 140.4},
    {"znnick", "type32, type58, type63, type74", 171.0, 140.4, "hand_r"},   // (all of Gilmore, his hammer stays: the user, 2026-12-30)
    // (the user's picks, 2026-12-28: the fat ones are Bob, the mime swings Harris's iron ball; the cut Neozom and Debu stay themselves)
    {"harold", "type33, type45, type51, type65, type72, type89", 171.0, 140.4},
    {"znele", "type82, type83", 171.0, 140.4},   // (Taalu: the user, 2026-12-30)
    {"harold", "type84, type85", 171.0, 140.4, "hand_r"},   // (the Burner's blowtorch is part of his own hand)
    {"znnickb", "type31, type47, type71, type77", 171.4, 140.0},
    {"znkage", "type24", 170.7, 140.6},
    {"znkagex", "type61", 170.7, 140.6},
    {"znkager", "type86", 171.0, 140.4},
    {"znebi3", "type57", 171.8, 140.0},
    {"znebi4", "type62, type46", 171.8, 140.0},
    {"znebi2", "type73, type3", 171.8, 140.0},
    {"zndina", "type53", 171.0, 140.4},
    {"zslman", "type68, type87, type38", 171.8, 138.8},
};
constexpr Rig kHostages[] = {
    {"hito_man", "type17, type22"}, {"hito_oyaji", "type19"},       {"hito_mario", "type20"},
    {"hito_manbest", "type21"},     {"hito_man2", "type49"},        {"hito_gal", "type23, type26"},
    {"hito_galjkaa", "type25"},     {"hito_galjk", "type27"},       {"hito_mario2", "type15"},
};
constexpr Rig kGoldman[] = {{"player_gold", "curien"}};
constexpr Rig kGoldmanZombie[] = {{"zngold", "curien"}};
constexpr Rig kAmy[] = {{"player3", "sophie"}};
struct Set {
    std::span<const Rig> rigs;
    const char* what;   // the ini's first line
    const char* name;
};
const Set& setOf(RigSet s)
{
    static const Set all[] = {{kZombies, "HOTD2's zombies", "Zombies"}, {kHostages, "HOTD2's civilians", "Civilians and Hostages"},
                              {kGoldman, "HOTD2's Goldman as Dr. Curien", "Dr. Curien: Goldman"},
                              {kGoldmanZombie, "HOTD2's Goldman after his change as Dr. Curien", "Dr. Curien: Goldman (Zombie)"},
                              {kAmy, "HOTD2's Amy as Sophie", "Sophie: Amy"}};
    return all[int(s)];
}
constexpr int kUpperArmR = 3, kUpperArmL = 6;

std::string text(const std::filesystem::path& p)
{
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}

} // namespace

BuildResult rigsMember(RigSet set, const Cart& cart, const std::filesystem::path& root, const Progress& progress,
                       std::vector<std::string>& notes, std::string& err, Hotd1Data* hotd1)
{
    const bool zombies = set == RigSet::Zombies;
    const std::span<const Rig> rigs = setOf(set).rigs;
    const int count = int(rigs.size());
    std::error_code ec;
    std::filesystem::create_directories(root / "rig", ec);
    if (ec) {
        err = "cannot make " + text(root) + ": " + ec.message();
        return BuildResult::Failed;
    }
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    CharacterBuilder builder(cart, files);

    std::string ini = std::string("; ") + setOf(set).what +
                      " (built from your own HOTD2 copy; never share)\r\n[mod]\r\nname = " +
                      setOf(set).name +
                      "\r\nauthor = ReWrithe\r\nversion = 1\r\ntype = models\r\nmodels = both\r\n"
                      "; rig bodies: HOTD2's own colors lit by the scene\r\n" +
                      (zombies ? "; zombies: the pack page offers HOTD1 | HOTD2 | Mixed for these creatures\r\nmix_looks = on\r\n"
                                 "; Ebitan B, replaced whole part by part: the game's own belly skin is left out\r\nwhole_types = type4\r\n" : "") +
                      "lighting = source\r\n";
    std::string missing;
    int written = 0;
    for (int i = 0; i < count; ++i) {
        const Rig& r = rigs[size_t(i)];
        if (progress && !progress(i, count, r.body)) return BuildResult::Cancelled;
        if (isChildBody(r.body)) {
            err = std::string("a child's body is in the rig list: ") + r.body;
            return BuildResult::Failed;
        }
        const Body* body = builder.body(r.body);
        if (!body) {
            missing += (missing.empty() ? "" : ", ") + std::string(r.body);
            continue;
        }
        CharacterModel model;
        CharacterStats stats;
        if (!builder.build(*body, model, stats, err)) return BuildResult::Failed;
        checkCancel();
        int wounds = 0;
        if (zombies && !addDamage(builder, *body, model, wounds, err)) return BuildResult::Failed;
        checkCancel();
        skinWaist(model);
        checkCancel();
        if (!chestUnderHips(model, err)) return BuildResult::Failed;
        if (holdsGun(r.body)) {   // (Sophie and Dr. Curien carry none)
            splitGun(model);
            for (auto& g : model.gun) g.clear();
        }
        redBlood(model);   // (with the dim wound rims of a few pictures, as the prototype's greenblood.py on every rig)
        if ((r.rollL != 0 && !rollLimb(model, kUpperArmL, r.rollL)) || (r.rollR != 0 && !rollLimb(model, kUpperArmR, r.rollR))) {
            err = std::string(r.body) + ": no arm to roll";
            return BuildResult::Failed;
        }
        // the civilians at HOTD1's civilians' height over the chest (men; the women's is a little more)
        if (set == RigSet::Hostages && !fitCivilian(model, std::string(r.body).rfind("hito_gal", 0) == 0 ? 5.2 : 4.93, err)) return BuildResult::Failed;
        checkCancel();
        if (set != RigSet::Zombies && set != RigSet::Hostages) labelClips(model), orderClips(model);   // (the pack page's picture: standing)
        // (the one civilian rig the reference pack tags too; only a [character] rig's tags are read)
        if (std::string(r.body) == "hito_galjkaa") labelClips(model), creatorTags(model, r.body);
        if (!writeCharacterGlb(model, text(root / "rig" / (std::string(r.body) + ".glb")), err)) return BuildResult::Failed;
        ini += std::string("\r\n[rig]\r\n; HOTD2 ") + r.body +
               ", whole (its own skeleton and proportions), moved by HOTD1's animation\r\nfile = rig\\" + r.body +
               ".glb\r\nreplaces = " + r.replaces + "\r\n" + (r.keep ? std::string("keep = ") + r.keep + "\r\n" : "");
        if (zombies && hotd1 && std::string(r.body) == "zslman" && !tankFigure(bakeMirrors(model), *hotd1, root, ini, err)) return BuildResult::Failed;
        ++written;
        files.dropCache();
        checkCancel();
    }
    if (!written) {
        err = "no body could be read from the cartridge";
        return BuildResult::Failed;
    }
    if (zombies && hotd1) {
        if (progress && !progress(count, count, "zombie parts")) return BuildResult::Cancelled;
        if (!zombiePartSections(builder, *hotd1, root, ini, notes, err)) return BuildResult::Failed;
        if (!propSections(builder, *hotd1, root, ini, err)) return BuildResult::Failed;
    } else if (zombies) {
        notes.push_back("Without HOTD1's files the zombies fitted part by part (Drake, Rubin, Moody, the small and far-off ones) stay HOTD1's.");
    }
    if (!missing.empty()) notes.push_back("Not on the arcade cartridge, so left out: " + missing + ".");

    std::FILE* f = hotd::fopenLong(text(root / "mod.ini"), "wb");
    const bool ok = f && std::fwrite(ini.data(), 1, ini.size(), f) == ini.size();
    if (!f || std::fclose(f) != 0 || !ok) {
        err = "cannot write the member's mod.ini";
        return BuildResult::Failed;
    }
    return BuildResult::Ok;
}

} // namespace hotd::hotd2
