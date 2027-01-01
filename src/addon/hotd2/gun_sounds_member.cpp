// HOTD2 add-on: gun-hotd2: HOTD2's handgun shot (its per-player gun table, one for player 1 and one for player 2; HOTD2RE by
// GitFist, MIT; its codes 0x3416A9 / 0x3316A9 are the PC program's GUN5_22 and GUN4_22) and reload
// on HOTD1's (cue 30 / 28 and the arcade codes). The prototype's audiopack.py.
#include "addon/hotd2/small_members.h"
#include "addon/hotd2/sound_member.h"

namespace hotd::hotd2 {

BuildResult gunSoundsMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress, std::vector<std::string>&,
                            std::string& err)
{
    const std::vector<SoundFile> files{{"cue30_shot", "STAGE_COM", 50, 22050, ""},
                                       {"cue29_shot_p2", "STAGE_COM", 49, 22050, ""},
                                       {"code_a01208_shot_p1", "STAGE_COM", 50, 22050, ""},
                                       {"code_a01207_shot_p2", "STAGE_COM", 49, 22050, ""},
                                       {"cue28_reload", "STAGE_COM2", 22, 44100, ""},
                                       {"code_a01200_reload", "STAGE_COM2", 22, 44100, ""}};
    return soundMember(cart, root, files,
                       "; HOTD2's handgun shot and reload, from your own copy\n[mod]\nname = Gun Sounds\nauthor = ReWrithe\n"
                       "version = 1\ntype = sounds\n",
                       progress, err);
}

} // namespace hotd::hotd2
