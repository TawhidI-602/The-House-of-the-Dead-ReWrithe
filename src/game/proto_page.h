// The setup's Prototype Add-on page: what it shows and what its buttons do. The work is addon/hotdp's (the reader and
// the pack), run on a thread of its own; the drawing primitives are the HOTD2 add-on page's (addon_page.h).
#pragma once

#include "addon/hotdp/pack.h"
#include "game/addon_page.h"

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

namespace hotd::game {

// the page's clickable places (after addon_page.h's)
enum ProtoAction { kProtoOpen = 130, kProtoZip, kProtoFolder, kProtoBuild, kProtoCancel, kProtoRemove, kProtoBack,
                   kProtoYes, kProtoNo, kProtoPlay };

class ProtoPage {
public:
    enum class Phase { Empty, Checking, Ready, Building, Built, Failed };
    ~ProtoPage() { wait(); }
    void open(const std::string& modsDir);
    bool isOpen() const { return open_; }
    void close() { open_ = false; }
    bool busy() const;
    void choose(const std::string& path);   // a zip or folder chosen or dropped
    void act(int action);                   // the page's own buttons (not Zip / Folder / Play: the window's)
    bool back();                            // Esc: a question closed or the page left; false while busy
    int primary() const;                    // Enter's button (0: none)
    void draw(const PageCanvas& c, float width, float footerY) const;
    std::string key() const;                // what the picture shows (redrawn when it changes)
    void wait();                            // until the thread's work is done

private:
    struct State {
        Phase phase = Phase::Empty;
        std::string source, error, missing;
        int done = 0, total = 1;
        hotdp::PackState pack = hotdp::PackState::None;
    };
    State shown() const;
    void build();
    bool open_ = false, question_ = false;
    std::string packs_;                     // <mods>/packs
    std::thread thread_;
    std::atomic<bool> cancel_{false};
    mutable std::mutex mutex_;              // state_
    State state_;
    hotdp::Regions regions_;                // the thread's, then the page's (Ready and after)
};

} // namespace hotd::game
