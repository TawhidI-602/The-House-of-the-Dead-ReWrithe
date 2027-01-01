// HOTD2 add-on: civ-voices-hotd2: HOTD2's civilians' voices on HOTD1's (game/civ_voice.h: code_A0E0<voice><role>; voices 0
// and 1 men, 2 and 3 women; role 0 help, 1 death, 2 thanks, 3 thanks with a gift). Only adults' lines (HOTD2's man and
// woman speakers), never a child's. The captions are read from the player's own program. The prototype's civpack.py.
#include "addon/hotd2/civ_voices_pc.h"
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/small_members.h"
#include "addon/hotd2/sound_member.h"
#include "addon/hotd2/tables.h"

#include <cstring>

namespace hotd::hotd2 {

namespace {

struct Line {
    const char* file;
    const char* bank;   // nullptr: not on the cartridge
    int index;
    uint32_t caption;   // program offset of its subtitle (0: none)
};
constexpr uint32_t kOweYou = 0x11676c, kSavingMe = 0x115eec, kSavingLife = 0x1165ac, kTakeThis = 0x1151ec;
constexpr Line kLines[] = {
    {"code_A0E000_man1_help", "COMMON_VO", 47, 0},
    {"code_A0E001_man1_death", "COMMON_VO", 28, 0},
    {"code_A0E002_man1_thanks", "STAGE2_VO", 102, kOweYou},
    {"code_A0E010_man2_help", "STAGE2_VO", 64, 0},
    {"code_A0E011_man2_death", "COMMON_VO", 18, 0},
    {"code_A0E012_man2_thanks", "COMMON_VO", 49, kSavingMe},
    {"code_A0E020_woman1_help", "STAGE2_VO", 61, 0},
    {"code_A0E021_woman1_death", "COMMON_VO", 5, 0},
    {"code_A0E022_woman1_thanks", nullptr, 0, kSavingLife},
    {"code_A0E023_woman1_gift", "STAGE1_VO", 38, kTakeThis},
    {"code_A0E030_woman2_help", "STAGE2_VO", 62, 0},
    {"code_A0E031_woman2_death", "COMMON_VO", 5, 0},
    {"code_A0E032_woman2_thanks", nullptr, 0, kSavingLife},
    {"code_A0E033_woman2_gift", "STAGE1_VO", 38, kTakeThis},
};

// the subtitle at a program offset (empty: cannot be read)
std::string captionAt(const Cart& cart, uint32_t offset)
{
    const Tables tables(cart);
    const uint8_t* p = tables.programBytes(offset, 64);
    const void* end = p ? std::memchr(p, 0, 64) : nullptr;
    return end ? std::string(reinterpret_cast<const char*>(p), static_cast<const char*>(end)) : std::string();
}

} // namespace

const PcNeed& pcThanksNeed()
{
    static const PcNeed need{"sound/voice/st2/91_Y_W.wav", 0x1fe28831u, 0};
    return need;
}

bool addPcThanks(const Cart& cart, const PcSource& pc, const std::filesystem::path& member, std::string& err)
{
    const std::optional<std::vector<uint8_t>> wav = pc.read(pcThanksNeed().file);
    const std::string caption = captionAt(cart, kSavingLife);
    if (!wav || caption.empty()) {
        err = "the PC version's civilian thanks line cannot be read";
        return false;
    }
    const std::string bytes(wav->begin(), wav->end());
    for (const Line& l : kLines)
        if (!l.bank) {
            const std::filesystem::path base = member / "sounds" / l.file;
            std::filesystem::path sound = base, text = base;
            sound += ".wav", text += ".txt";
            if (!writeBytes(sound, bytes.data(), bytes.size(), err) || !writeText(text, caption + "\n", err)) return false;
        }
    return true;
}

BuildResult civVoicesMember(const Cart& cart, const std::filesystem::path& root, const Progress& progress,
                            std::vector<std::string>& notes, std::string& err)
{
    std::vector<SoundFile> files;
    for (const Line& l : kLines) {
        if (!l.bank) continue;
        std::string caption;
        if (l.caption && (caption = captionAt(cart, l.caption)).empty()) {
            err = "a civilian's subtitle cannot be read from the program";
            return BuildResult::Failed;
        }
        files.push_back({l.file, l.bank, l.index, 22050, caption});
    }
    notes.push_back("The women's \"thank you for saving my life\" line is not on the arcade dump: HOTD1's own voice stays for it.");
    return soundMember(cart, root, files,
                       "; HOTD2's civilians' voices, from your own copy\n[mod]\nname = Civilian Voices\nauthor = ReWrithe\n"
                       "version = 1\ntype = sounds\n",
                       progress, err);
}

} // namespace hotd::hotd2
