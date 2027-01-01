// HOTD2 add-on: the recap's cards (recap_cards.h).
#include "addon/hotd2/recap_cards.h"

#include "addon/hotd2/body_data.h"
#include "addon/hotd2/character_passes.h"
#include "addon/hotd2/part_glb.h"
#include "addon/hotd2/part_tris.h"
#include "addon/hotd2/rebind.h"

#include <cstdio>
#include <set>

namespace hotd::hotd2 {

namespace {

// (the two players' left and right follow HOTD1's node order; no toes, so the facing is told here)
constexpr const char* kPlayerJoints =
    "chapter = recap\r\njoint_blend = off\r\n"
    "joint.01_chest = chest\r\njoint.02_head = head\r\njoint.03_R_upperarm = upperarm_r\r\njoint.04_R_forearm = forearm_r\r\n"
    "joint.05_R_hand = hand_r\r\njoint.06_L_upperarm = upperarm_l\r\njoint.07_L_forearm = forearm_l\r\njoint.08_L_hand = hand_l\r\n"
    "joint.09_hips = hips\r\njoint.10_R_thigh = thigh_r\r\njoint.11_R_shin = shin_r\r\njoint.12_R_foot = foot_r\r\n"
    "joint.13_L_thigh = thigh_l\r\njoint.14_L_shin = shin_l\r\njoint.15_L_foot = foot_l\r\nrotation = 0, 180, 0\r\n";

const RecapCard kCards[] = {
    {"logan_hod1", "Thomas Rogan (RECAP)", kPlayerJoints},
    {"hou_hod1", "G (RECAP)", kPlayerJoints},
    {"curien", "Dr. Curien (RECAP)",
     "chapter = recap\r\ncard_roll = 12\r\n"
     "joint.01_node = hips\r\njoint.02_node = none\r\njoint.03_node = none\r\njoint.04_node = thigh_l\r\njoint.05_node = shin_l\r\n"
     "joint.06_node = foot_l\r\njoint.07_node = toe_l\r\njoint.08_node = thigh_r\r\njoint.09_node = shin_r\r\njoint.10_node = foot_r\r\n"
     "joint.11_node = toe_r\r\njoint.12_node = chest\r\njoint.13_node = head\r\njoint.14_node = upperarm_l\r\n"
     "joint.15_node = forearm_l\r\njoint.16_node = hand_l\r\njoint.17_node = upperarm_r\r\njoint.18_node = forearm_r\r\n"
     "joint.19_node = hand_r\r\n"},
    {"boss4_hod1", "Magician (RECAP)", "chapter = recap\r\n"},
    {"samson", "Samson (RECAP)",
     "chapter = recap\r\njoint_blend = off\r\n"
     "joint.01_node = chest\r\njoint.02_node = head\r\njoint.03_node = upperarm_l\r\njoint.04_node = forearm_l\r\n"
     "joint.05_node = hand_l\r\njoint.06_node = upperarm_r\r\njoint.07_node = forearm_r\r\njoint.08_node = hand_r\r\n"
     "joint.09_node = hips\r\njoint.10_node = thigh_l\r\njoint.11_node = shin_l\r\njoint.12_node = foot_l\r\n"
     "joint.13_node = toe_l\r\njoint.14_node = thigh_r\r\njoint.15_node = shin_r\r\njoint.16_node = foot_r\r\n"
     "joint.17_node = toe_r\r\n"},
};

} // namespace

const RecapCard* recapCard(const std::string& body)
{
    for (const RecapCard& c : kCards)
        if (body == c.body) return &c;
    return nullptr;
}

bool buildRecapCard(PcGame& pc, CharacterBuilder& cart, const RecapCard& card, CharacterModel& model, std::string& err)
{
    const std::string name = card.body;
    const Body* body = pc.body(name);
    if (!body) {
        err = name + " is not in the PC version";
        return false;
    }
    CharacterStats stats;
    if (!buildBody(pc, *body, model, stats, err) || !standRecapBody(model, err)) return false;
    if (name == "boss4_hod1") skinWaist(model);
    const bool curien = name == "curien";
    if (!chestUnderHips(model, err, curien ? 12 : 1, curien ? 1 : 9)) return false;
    redBlood(model);
    if (holdsGun(name)) splitGun(model);
    labelClips(model);
    if (name == "boss4_hod1") {   // HOTD2's Magician's clips too, before the recap's shared ones
        const Body* theirs = cart.body("boss5");
        CharacterModel other;
        // (its clips as this body holds them: the chest under the hips)
        if (!theirs || !cart.build(*theirs, other, stats, err) || other.nodes.size() != model.nodes.size() ||
            !chestUnderHips(other, err)) {
            if (err.empty()) err = "the cartridge's Magician does not fit the recap's";
            return false;
        }
        labelClips(other);
        std::set<std::string> have;
        for (const CharClip& c : model.clips) have.insert(c.name);
        for (CharClip& c : other.clips)
            if (c.family == "boss5" && !have.count(c.name)) model.clips.push_back(std::move(c));
    }
    orderClips(model);
    return true;
}

bool recapMagicianLoops(PcGame& pc, const std::filesystem::path& root, std::string& lines, std::string& err)
{
    // (the nodes HOTD1's own Magician draws the same loops with: its right shin, left upper arm and left thigh)
    struct Loop {
        int node;
        const char* pol;
    };
    constexpr Loop kLoops[] = {{6, "boss4_kls_hod1.bin"}, {11, "boss4_hrs_hod1.bin"}, {13, "boss4_mls_hod1.bin"}};
    constexpr int kFrames = 50;
    std::error_code ec;
    std::filesystem::create_directories(root / "parts" / "magician_recap", ec);
    if (ec) {
        err = "cannot make the recap Magician's folder: " + ec.message();
        return false;
    }
    lines = "; the tendrils that pulse on him: a loop a limb, one model a frame\r\n";
    const M3 same{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    auto texture = [&](const std::string& pol, int index) { return pc.texture(pol, index); };
    for (const Loop& l : kLoops) {
        const CartFiles::Pol* pol = pc.pol(l.pol);
        for (int k = 0; k < kFrames; ++k) {
            std::optional<Model> m;
            if (pol && size_t(k) < pol->entries.size()) m = parseModel(pol->data, pol->entries[size_t(k)].root, pol->entries[size_t(k)].end);
            if (!m) {
                err = std::string(l.pol) + " in the PC version cannot be read";
                return false;
            }
            char name[32];
            std::snprintf(name, sizeof name, "n%02d_%02d.glb", l.node, k);
            if (!writePartGlb(root / "parts" / "magician_recap" / name, texture, l.pol, partTriangles(*m), same, V3{0, 0, 0}, "tendrils", err))
                return false;
        }
        char line[160];
        std::snprintf(line, sizeof line, "attach.%02d = parts\\magician_recap\\n%02d_%%02d.glb\r\nattach_frames.%02d = %d\r\n", l.node, l.node, l.node, kFrames);
        lines += line;
    }
    return true;
}

} // namespace hotd::hotd2
