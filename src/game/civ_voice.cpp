#include "game/civ_voice.h"

#include "assets/mod_audio.h"
#include "game/runtime.h"
#include "game/subtitles.h"

#include <cstdio>
#include <filesystem>
#include <fstream>

namespace hotd::civ {

int voiceOf(int type)
{
    // one civilian body, one voice for all its lines. The men by age (user 2026-12-27: "the young male civilians ... play the old man
    // voice"): HOTD2's old man (hito_oyaji) stands for type 19, young men for the others
    switch (type) {
    case 17: case 20: case 21: case 22: case 49: return 0;
    case 19: return 1;
    case 23: case 26: return 2;
    case 25: case 27: return 3;
    default: return -1;
    }
}

bool isCode(uint32_t code) { return (code & 0xFFFFFF00u) == kCodeBase; }

uint32_t codeFor(int type, int role)
{
    const int v = voiceOf(type);
    if (v < 0)
        return 0;
    const uint32_t code = kCodeBase | uint32_t(v) << 4 | uint32_t(role);
    if (!hotd::modSoundFile(-1, code).empty())
        return code;
    return role == kGift ? codeFor(type, kThanks) : 0;
}

std::string captionFor(uint32_t code)
{
    const std::string file = code ? hotd::modSoundFile(-1, code) : std::string();
    if (file.empty())
        return {};
    std::ifstream in(std::filesystem::path(file).replace_extension(".txt"));
    std::string line;
    std::getline(in, line);
    while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
        line.pop_back();
    return line;
}

int test(int& checks)
{
    namespace fs = std::filesystem;
    int failed = 0;
    auto expect = [&](const char* what, int type, bool ok) {
        ++checks;
        if (!ok) { ++failed; std::printf("mods test: civilian voices: %s (type %d)   FAILED\n", what, type); }
    };
    for (int t : {17, 19, 20, 21, 22, 49}) expect("a man has a man's voice", t, voiceOf(t) == 0 || voiceOf(t) == 1);
    for (int t : {17, 20, 21, 22, 49}) expect("a young man has the young man's voice", t, voiceOf(t) == 0);
    expect("the old man has the old man's voice", 19, voiceOf(19) == 1);
    for (int t : {23, 25, 26, 27}) expect("a woman has a woman's voice", t, voiceOf(t) == 2 || voiceOf(t) == 3);
    for (int t : {0, 14, 15, 18, 24, 60, 78}) expect("no voice for anyone else", t, voiceOf(t) < 0);
    std::error_code ec;
    const fs::path root = fs::temp_directory_path() / "hotd_civvoice_test";
    fs::remove_all(root, ec);
    fs::create_directories(root / "sounds", ec);
    for (int v = 0; v < 4; ++v)
        for (int r = 0; r < (v < 2 ? 3 : 4); ++r) {   // (men: no gift file of their own)
            char name[40];
            std::snprintf(name, sizeof name, "code_A0E0%d%d", v, r);
            std::ofstream(root / "sounds" / (std::string(name) + ".wav")) << "x";
            if (r >= kThanks) std::ofstream(root / "sounds" / (std::string(name) + ".txt"), std::ios::binary) << "line " << v << r << "\r\n";
        }
    hotd::setModAudioDirs({root.string()});
    for (int t : {17, 19, 23, 25})
        for (int role = kHelp; role <= kGift; ++role) {
            const uint32_t v = uint32_t(voiceOf(t)), want = kCodeBase | v << 4 | uint32_t(role == kGift && v < 2 ? kThanks : role);
            expect("the role's own file, the speaker's voice", t, codeFor(t, role) == want);
        }
    expect("the caption beside a thanks", 23, captionFor(codeFor(23, kThanks)) == "line 22");
    expect("no caption beside a cry", 23, captionFor(codeFor(23, kHelp)).empty());
    expect("not a researcher: the game's sound", 14, codeFor(14, kThanks) == 0);
    hotd::setModAudioDirs({});
    for (int role = kHelp; role <= kGift; ++role) expect("mod off: the game's sound", 17, codeFor(17, role) == 0);
    fs::remove_all(root, ec);
    return failed;
}

} // namespace hotd::civ

namespace hotd::game {

void Runtime::civ_cue(uint32_t obj, int role, uint32_t cue)
{
    civCue_ = civ::codeFor(mem.at<uint16_t>(obj + 0xCC), role);
    sound_cue(cue);
    civCue_ = 0;
}

void Runtime::civ_message(uint32_t task, uint32_t obj) { civTasks_[task] = mem.at<uint16_t>(obj + 0xCC); }

// voice_message_task's sound: a civilian's (civ_message named the task) is thanks, "take this" lines with the gift
void Runtime::civ_message_cue(uint32_t task, uint32_t event, uint32_t cue)
{
    civCaptions_.erase(int(event));
    const auto it = civTasks_.find(task);
    if (it == civTasks_.end()) {
        sound_cue(cue);
        return;
    }
    const int type = it->second;
    civTasks_.erase(it);
    constexpr uint32_t kTakeThis = 0xA01420;   // the message "Thank you!! Take this."
    civCue_ = civ::codeFor(type, cue == kTakeThis ? civ::kGift : civ::kThanks);
    if (const std::string c = civ::captionFor(civCue_); !c.empty())
        civCaptions_[int(event)] = c;
    if (subs::trace())
        std::fprintf(stderr, "subs: civilian type %d, code 0x%X, event %u: caption \"%s\"\n", type, civCue_, event, civCaptions_[int(event)].c_str());
    sound_cue(cue);
    civCue_ = 0;
}

const std::string* Runtime::civCaption(int event) const
{
    const auto it = civCaptions_.find(event);
    return it == civCaptions_.end() ? nullptr : &it->second;
}

} // namespace hotd::game
