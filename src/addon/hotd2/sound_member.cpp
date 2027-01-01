// HOTD2 add-on: sound members (sound_member.h).
#include "addon/hotd2/sound_member.h"

#include "addon/hotd2/dtpk.h"
#include "addon/hotd2/member_file.h"

#include <map>

namespace hotd::hotd2 {

BuildResult soundMember(const Cart& cart, const std::filesystem::path& root, const std::vector<SoundFile>& files,
                        const std::string& ini, const Progress& progress, std::string& err)
{
    Volume v;
    if (!cart.volume(Cart::kSoundVolume, v, err)) return BuildResult::Failed;
    std::map<std::string, std::vector<uint8_t>> banks;
    int done = 0;
    for (const SoundFile& f : files) {
        if (progress && !progress(done++, int(files.size()), f.file)) return BuildResult::Cancelled;
        std::vector<uint8_t>& bank = banks[f.bank];
        if (bank.empty()) {
            const auto at = v.find(std::string("HOD2DAT_") + f.bank + ".bin");
            if (at != v.end()) bank.assign(cart.bytes(at->second), cart.bytes(at->second) + at->second.size);
        }
        const std::vector<int16_t> pcm = bankSample(bank, f.index);
        if (pcm.empty()) {
            err = std::string("sound ") + std::to_string(f.index) + " of HOD2DAT_" + f.bank + ".bin is not on the cartridge";
            return BuildResult::Failed;
        }
        const std::filesystem::path base = root / "sounds" / f.file;
        std::filesystem::path wav = base, txt = base;
        wav += ".wav", txt += ".txt";
        if (!writeWave(wav, pcm, f.rate, err)) return BuildResult::Failed;
        if (!f.caption.empty() && !writeText(txt, f.caption + "\n", err)) return BuildResult::Failed;
    }
    return writeText(root / "mod.ini", ini, err) ? BuildResult::Ok : BuildResult::Failed;
}

} // namespace hotd::hotd2
