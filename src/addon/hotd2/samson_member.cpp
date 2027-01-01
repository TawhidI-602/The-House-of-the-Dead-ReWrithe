// HOTD2 add-on: samson-strength: HOTD2's Strength (the masked giant with the chainsaw) as HOTD1's chainsaw zombie Samson:
// his rig with the upper body a quarter larger, the saw turned toward the arm and smaller, the chest and head raised to
// where Samson's hit places are, and empty stump meshes (so the game hides a part it shoots off and keeps this body). The
// prototype's saw.py, torso.py, stumps.py and lift.py, in that order. Our own code.
#include "addon/hotd2/character.h"
#include "addon/hotd2/character_passes.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/samson_shape.h"
#include "addon/hotd2/small_members.h"
#include "addon/hotd2/rig_damage.h"
#include "addon/hotd2/wound_fit.h"

namespace hotd::hotd2 {

namespace {
// Samson's steps in HOTD1 (part_replacement, type 30): the chest opened, ribs, a hole through him, then torn off with the head and
// arms; a torn jaw; an upper and a lower arm and a thigh to the bone, one step each. HOTD2 has no wounds for Strength: they are
// Harold's, its other giant
bool samsonWounds(CharacterBuilder& builder, CharacterModel& model, std::string& err)
{
    const Body* body = builder.body("harold");
    if (!body) return true;   // (a cartridge without him: Strength as before)
    CharacterModel donor;
    CharacterStats stats;
    int wounds = 0;
    if (!builder.build(*body, donor, stats, err) || !addDamage(builder, *body, donor, wounds, err)) return false;
    redBlood(donor);
    const std::vector<WoundPick> picks = {{1, 1, 1}, {1, 2, 2}, {2, 2, 1}, {2, 3, 2}, {2, 3, 3}, {1, 3, 3}, {3, 1, 1}, {4, 1, 1},
                                          {6, 1, 1}, {7, 1, 1}, {10, 1, 1}, {13, 1, 1}};
    return fitWounds(donor, model, picks, err);
}
} // namespace

BuildResult samsonStrengthMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress,
                                 std::vector<std::string>&, std::string& err)
{
    if (progress && !progress(0, 1, "boss4")) return BuildResult::Cancelled;
    std::error_code ec;
    std::filesystem::create_directories(root / "rig", ec);
    if (ec) {
        err = "cannot make the member's folders: " + ec.message();
        return BuildResult::Failed;
    }
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    CharacterBuilder builder(cart, files);
    const Body* body = builder.body("boss4");
    if (!body) {
        err = "the cartridge has no body boss4";
        return BuildResult::Failed;
    }
    CharacterModel model;
    CharacterStats stats;
    if (!builder.build(*body, model, stats, err)) return BuildResult::Failed;
    skinWaist(model);
    if (!chestUnderHips(model, err)) return BuildResult::Failed;
    redBlood(model);
    labelClips(model);
    creatorTags(model, "boss4");
    if (!shapeSamson(model, err) || !samsonWounds(builder, model, err) || !writeCharacterGlb(model, utf8Path(root / "rig" / "boss4.glb"), err)) return BuildResult::Failed;
    const std::string ini = "; HOTD2's Strength (the masked chainsaw giant) as HOTD1's chainsaw zombie Samson (built from your own HOTD2\n"
                            "; copy; never share)\n[mod]\nname = Samson (Strength)\nauthor = ReWrithe\nversion = 1\ntype = models\n"
                            "models = both\nlighting = source\n\n[rig]\n; HOTD2 boss4, whole, with its own chainsaw, moved by HOTD1's "
                            "animation\nfile = rig\\boss4.glb\nreplaces = type30\nscale = 1.0\nroll.04_R_forearm = 90\n";
    return writeText(root / "mod.ini", ini, err) ? BuildResult::Ok : BuildResult::Failed;
}

} // namespace hotd::hotd2
