// The setup's HOTD2 Add-on page (docs/hotd2_addon.md): what it shows and what its buttons do. The work is
// hotd2::PackJob's (src/addon/hotd2/pack_job.h); the drawing primitives are the setup window's (launcher.cpp).
#pragma once

#include "addon/hotd2/pack_job.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace hotd::game {

// the page's clickable places (after launcher.cpp's own)
enum AddonAction { kAddonOpen = 100, kAddonZip, kAddonFolder, kAddonBeside, kAddonBuild, kAddonCancel, kAddonRemove,
                   kAddonBack, kAddonYes, kAddonNo, kAddonPlay,
                   kAddonPcZip, kAddonPcFolder };

// the setup window's painter, in its 960 x 600 units (a button at y = 556 is in the footer)
struct PageCanvas {
    std::function<void(const std::string&, float x, float y, float w, float h, int action, bool enabled, bool primary)> button;
    std::function<void(const std::string&, float x, float baseline, float cap, uint32_t rgb)> text;
    std::function<float(const std::string&, float cap)> textW;
    std::function<std::vector<std::string>(const std::string&, float maxW, float cap)> wrap;
    std::function<void(float x, float y, float w, float h, uint32_t rgb)> fill;
    std::function<void(float x, float y, float w, float frac)> progress;
};

class AddonPage {
public:
    struct Where {
        std::string modsDir;      // the mods folder the pack goes into (packs\ is made in it)
        std::string regionsDir;   // the HOTD1 arcade regions the files check extracted
        std::string hotd1Arcade;  // the player's HOTD1 arcade zip / folder ("": not known)
        std::string logFile;
    };
    // the page opened for these places (a job already made for the same mods folder is kept)
    void open(const Where& w);
    bool isOpen() const { return open_; }
    void close() { open_ = false; }
    bool building() const;
    // a zip or folder chosen or dropped
    void choose(const std::string& path);
    void act(int action);   // the page's own buttons (not Zip / Folder / Back / Play: the window's)
    bool back();            // Esc: a question closed or the page left; false while building (Cancel is the way out)
    int primary() const;    // Enter's button (0: none)
    void draw(const PageCanvas& c, float width, float footerY) const;
    std::string key() const;   // what the picture shows (redrawn when it changes)
    hotd2::PackJob* job() { return job_.get(); }
    uint64_t testFreeBytes = 0;   // (testing) not 0: the free disk space the build sees
    // (testing, the screenshots): a state put straight in, no job run
    struct Shown {
        hotd2::JobPhase phase = hotd2::JobPhase::Empty;
        hotd2::SourceReport report;
        hotd2::PackState pack = hotd2::PackState::None;
        std::string source, step, error;
        std::string beside;   // a hotd2.zip offered beside the HOTD1 files
        float fraction = 0;
        bool hotd1 = true;
        std::string pcSource;    // the PC version chosen ("" none)
        hotd2::PcCheck pc;       // what is wrong with it
        bool pcInPack = false;   // the pack was built with it
    };
    void testShow(const Shown& s, int question = 0);

private:
    enum Question { kNoQuestion, kReplaceForeign, kAskRemove };
    bool open_ = false;
    Where where_;
    std::unique_ptr<hotd2::PackJob> job_;
    std::string beside_;   // hotd2.zip beside the HOTD1 files
    Question question_ = kNoQuestion;
    std::unique_ptr<Shown> test_;
    Shown shown() const;
    static bool addsPc(const Shown& s);
    void build();   // the build started, its files remembered
    // the files the last pack was built from (line 1 the arcade's, line 2 the PC version's), "" when gone
    std::string remembered(int line) const;
};

// the sentence for what was chosen (translated)
std::string addonSourceText(const hotd2::SourceReport& r, const std::string& name);

} // namespace hotd::game
