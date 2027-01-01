// HOTD2 add-on: the recap's boss rigs (recap_rigs_member.h).
#include "addon/hotd2/recap_rigs_member.h"
#include "addon/hotd2/scar_mark.h"

#include "addon/hotd2/character_passes.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/rebind.h"
#include "addon/hotd2/static_glb.h"

namespace hotd::hotd2 {

namespace {

constexpr int kWingFrame = 18;   // of the 100 flap frames (both wings in one model); hung on the chest, still

struct Rig {
    const char* member;
    const char* title;
    const char* body;
    const char* how;         // the comment over [rig]
    const char* replaces;
    const char* extra;       // more lines of [rig]
};
const Rig kRigs[] = {
    {"magician-rig", "Bosses: Magician (HOTD2 rig, recap)", "boss4_hod1", "whole, by role", "magician", ""},
    {"hangedman-rig", "Bosses: Hangedman (HOTD2 rig, static wings)", "boss2_hod1", "whole, node by node", "hangedman",
     "attach.01_node = parts\\wings.glb\n"},
    {"hermit-rig", "Bosses: Hermit (HOTD2 rig, recap)", "boss3_hod1", "whole, by role", "hermit", ""},
    // (his left and right as they sit after the engine's half turn: his toes point backward)
    {"curien-recap", "Bosses: Dr. Curien", "curien", "whole (its own skeleton and proportions), moved by HOTD1's animation", "curien",
     "joint.01_node = hips\njoint.02_node = none\njoint.03_node = none\njoint.04_node = thigh_l\njoint.05_node = shin_l\n"
     "joint.06_node = foot_l\njoint.07_node = toe_l\njoint.08_node = thigh_r\njoint.09_node = shin_r\njoint.10_node = foot_r\n"
     "joint.11_node = toe_r\njoint.12_node = chest\njoint.13_node = head\njoint.14_node = upperarm_l\njoint.15_node = forearm_l\n"
     "joint.16_node = hand_l\njoint.17_node = upperarm_r\njoint.18_node = forearm_r\njoint.19_node = hand_r\n"},
};

const Rig* rigOf(const std::string& member)
{
    for (const Rig& r : kRigs)
        if (member == r.member) return &r;
    return nullptr;
}

bool writeWings(PcGame& game, const std::filesystem::path& path, std::string& err)
{
    const std::string file = "boss2_hane_hod1.bin";
    const CartFiles::Pol* pol = game.pol(file);
    std::optional<Model> m;
    if (pol && size_t(kWingFrame) < pol->entries.size())
        m = parseModel(pol->data, pol->entries[kWingFrame].root, pol->entries[kWingFrame].end);
    if (!m) {
        err = "the PC version's pol/" + file + " cannot be read";
        return false;
    }
    return writeStaticGlb(path, *m, [&](int t) { return game.texture(file, t); }, "boss2_hane_hod1", "18_m2535", err);
}

} // namespace

bool isRecapRig(const std::string& member) { return rigOf(member) != nullptr; }

BuildResult recapRigMember(const std::string& member, PcGame& game, const std::filesystem::path& root, const Progress& progress,
                           std::string& err)
{
    const Rig* rig = rigOf(member);
    if (!rig) {
        err = "unknown member " + member;
        return BuildResult::Failed;
    }
    if (progress && !progress(0, 1, rig->body)) return BuildResult::Cancelled;
    const Body* body = game.body(rig->body);
    if (!body) {
        err = std::string(rig->body) + " is not in the PC version";
        return BuildResult::Failed;
    }
    CharacterModel model;
    CharacterStats stats;
    if (!buildBody(game, *body, model, stats, err) || !standRecapBody(model, err)) return BuildResult::Failed;
    const std::string name = rig->body;
    if (name == "boss4_hod1") {
        skinWaist(model);
        if (!chestUnderHips(model, err)) return BuildResult::Failed;
    }
    if (name == "curien" && !chestUnderHips(model, err, 12, 1)) return BuildResult::Failed;
    redBlood(model, false);
    if (name == "boss4_hod1") markRecapScar(model);

    std::error_code ec;
    std::filesystem::create_directories(root / "rig", ec);
    if (ec) {
        err = "cannot make " + utf8Path(root) + ": " + ec.message();
        return BuildResult::Failed;
    }
    if (!writeCharacterGlb(model, utf8Path(root / "rig" / (name + ".glb")), err)) return BuildResult::Failed;
    if (name == "boss2_hod1") {
        std::filesystem::create_directories(root / "parts", ec);
        if (!writeWings(game, root / "parts" / "wings.glb", err)) return BuildResult::Failed;
    }
    const std::string ini = std::string("; ") + rig->title + " (built from your own HOTD2 copy; never share)\n[mod]\nname = " +
                            rig->title + "\nauthor = ReWrithe\nversion = 1\ntype = models\nmodels = both\n"
                            "; rig bodies: HOTD2's own colors lit by the scene\nlighting = source\nblood = red\n\n[rig]\n; HOTD2 " +
                            name + ", " + rig->how + "\nfile = rig\\" + name + ".glb\nreplaces = " + rig->replaces + "\n" + rig->extra;
    return writeText(root / "mod.ini", ini, err) ? BuildResult::Ok : BuildResult::Failed;
}

} // namespace hotd::hotd2
