// HOTD2 add-on: the setup's state machine: a source is chosen and checked, the pack built in the background with
// progress and cancel, removed again. No drawing, no game code; the check and the build can be swapped (the tests).
// Our own code.
#pragma once

#include "addon/hotd2/pack_build.h"
#include "addon/hotd2/pack_state.h"
#include "addon/hotd2/pc_source.h"
#include "addon/hotd2/source_probe.h"

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace hotd::hotd2 {

enum class JobPhase {
    Empty,       // nothing chosen
    Checking,
    Unusable,    // report() says why
    Ready,       // the source is complete
    Building,
    Built,
    Failed,      // error(); the source stays chosen
    Cancelled,   // nothing left half-built; the source stays chosen
};

class PackJob {
public:
    struct Setup {
        std::string packsDir;      // the player's mods\packs
        std::string keepDir;       // where a pack of the same name that is not ours is moved before a build over it
        std::string logFile;       // "" none
        uint64_t freeBytes = 0;    // (testing) not 0: the free disk space the build sees
        // the player's HOTD1 (arcade); null / returning null: the parts fitted to it are left out
        std::function<std::unique_ptr<Hotd1Data>(std::string& err)> hotd1;
        // null: probeSource / buildPack
        std::function<SourceReport(const std::string& path, Cart& cart)> check;
        std::function<BuildResult(const Cart&, Hotd1Data*, const Progress&, PackResult&, std::string& err)> build;
    };

    explicit PackJob(Setup setup);
    ~PackJob();   // (cancels and waits)
    PackJob(const PackJob&) = delete;
    PackJob& operator=(const PackJob&) = delete;

    // a new source; false while building (refused)
    bool choose(const std::string& path);
    // The PC version (optional). choose() sends a PC version here by itself. Checked at once (only the files used);
    // false while building. A changed or missing file: pcReport() says which and the build goes on without the PC version.
    bool choosePc(const std::string& path);
    void clearPc();
    std::string pcSource() const;   // "" none chosen
    PcCheck pcReport() const;
    bool pcReady() const;

    // false: not Ready / Built / Failed / Cancelled with a usable source, or already building
    bool start();
    void cancel();   // a build stops at its next step
    void wait();     // (tests) until no thread works

    // removes the importer's own pack; false while building, or not ours (error())
    bool remove();

    JobPhase phase() const { return phase_; }
    std::string source() const;
    SourceReport report() const;
    float fraction() const { return fraction_; }   // 0..1
    std::string step() const;                      // the member being made
    std::string error() const;
    PackResult result() const;
    PackState pack() const { return packState(setup_.packsDir); }
    const Setup& setup() const { return setup_; }

private:
    Setup setup_;
    std::thread thread_;
    mutable std::mutex mutex_;
    std::atomic<JobPhase> phase_{JobPhase::Empty};
    std::atomic<float> fraction_{0};
    std::atomic<bool> cancel_{false};
    std::string source_, step_, error_;
    SourceReport report_;
    PackResult result_;
    std::unique_ptr<Cart> cart_;   // the checked source (kept for the build)
    std::string pcPath_;
    PcCheck pcCheck_;
    std::unique_ptr<PcSource> pc_;   // set only when its check passed
    void join();
    void log(const std::string& line);
};

} // namespace hotd::hotd2
