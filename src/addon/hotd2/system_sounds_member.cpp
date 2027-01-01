// HOTD2 add-on: system-sounds-hotd2: HOTD2's item pickup on HOTD1's life-up (cue 140) and its start sound on HOTD1's
// (cue 142). The prototype's audiopack.py.
#include "addon/hotd2/small_members.h"
#include "addon/hotd2/sound_member.h"

namespace hotd::hotd2 {

BuildResult systemSoundsMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress,
                               std::vector<std::string>&, std::string& err)
{
    const std::vector<SoundFile> files{{"cue140_life_up", "STAGE_COM", 52, 44100, ""}, {"cue142_start", "START_COIN", 1, 22050, ""}};
    return soundMember(cart, root, files,
                       "; HOTD2's item pickup and start sounds, from your own copy\n[mod]\nname = Item and Start Sounds\n"
                       "author = ReWrithe\nversion = 1\ntype = sounds\n",
                       progress, err);
}

} // namespace hotd::hotd2
