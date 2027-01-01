// HOTD2 add-on: creature-voices-hotd2: HOTD2's zombie and frog voices on HOTD1's creature voice cues, by role (hurt, death,
// attack, hit impact: HOTD2's enemy voice table against HOTD1's). The prototype's audiopack.py.
// The bats: HOTD2's bat (its spawn class 0x46, docs/hotd2/swarm.md) has two cries, one of them when it is shot
// (requests 0x4B17A9 and 0x4C17A9: sounds 17 and 18 of STAGE_COM2 at 22,050 Hz, the PC version's koumori1 and
// koumori2, sample for sample as long). HOTD1's bat (src/port/enemy_bats.cpp) cries when it dives and bites (cue
// 138) and when it dies (cue 137): one cry each. Its third sound (cue 136, at the bite) and the swarm's hit (cue 89)
// stay HOTD1's: HOTD2's bat has no other sound of its own (no wing beat: the PC version's "habataki" files are other
// creatures').
#include "addon/hotd2/small_members.h"
#include "addon/hotd2/sound_member.h"

// The monkey (HOTD2: Keith, spawn class 0x31's body type 30; docs/hotd2_addon.md "Keith"): the two cries of HOTD1's only the
// little creatures make: the monkeys' death (code A0120E, cue 36) and the cry of a leap or a stance (A01323, cue 108).
// HOTD2's creature voice 0x0C051B0C gives his type the second of each pair: the death 0xD17A9 (table 0x0C13B4C8), the cry
// 0x1617A9 (0x0C13B4DC): sounds 56 and 65 of STAGE_COM2. (His hurt cry is the zombies' cue 37)

namespace hotd::hotd2 {

BuildResult creatureVoicesMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress,
                                 std::vector<std::string>&, std::string& err)
{
    // the zombies' voices are samples of STAGE_COM2 (a sample per HOTD2 file zombie_NNN)
    auto zombie = [](const char* file, int index) { return SoundFile{file, "STAGE_COM2", index, 22050, ""}; };
    const std::vector<SoundFile> files{
        zombie("cue104_enemy_death", 57),     zombie("cue37_enemy_hurt", 49),       zombie("cue97_enemy_death_b", 56),
        {"cue102_boss_death", "STAGE5_SE", 33, 22050, ""},                          zombie("cue95_ebitan_cry", 62),
        zombie("cue105_ebitan_spit", 77),     zombie("cue98_enemy_attack", 65),     zombie("cue110_enemy_attack_b", 44),
        {"cue87_frog", "STAGE_COM", 53, 22050, ""},                                 zombie("cue106_enemy_hurt_a", 49),
        zombie("cue96_enemy_hurt_b", 51),     zombie("cue107_enemy_death_a", 57),   zombie("cue103_enemy_death_b2", 56),
        zombie("cue101_enemy_attack_a", 62),  zombie("cue100_enemy_attack_b", 65),  zombie("cue99_enemy_attack_b2", 44),
        {"cue132_hit_impact", "STAGE_COM", 2, 22050, ""},                           {"cue131_hit_impact_b", "STAGE_COM", 3, 22050, ""},
        zombie("cue36_monkey_death", 56),     zombie("cue108_monkey_cry", 65),
        {"cue138_bat_cry", "STAGE_COM2", 17, 22050, ""},                            {"cue137_bat_death", "STAGE_COM2", 18, 22050, ""}};
    return soundMember(cart, root, files,
                       "; HOTD2's zombie, frog and bat voices, from your own copy\n[mod]\nname = Creature Voices\nauthor = ReWrithe\n"
                       "version = 1\ntype = sounds\n",
                       progress, err);
}

} // namespace hotd::hotd2
