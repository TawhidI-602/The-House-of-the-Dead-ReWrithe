// HOTD2 add-on: the setup's state machine (pack_job.h). Our own code.
#include "addon/hotd2/pack_job.h"

#include "addon/hotd2/pc_game.h"

#include <cstdio>
#include <filesystem>
#include <fstream>

namespace hotd::hotd2 {

PackJob::PackJob(Setup setup) : setup_(std::move(setup))
{
    if (!setup_.check) setup_.check = probeSource;
    if (!setup_.build)
        setup_.build = [this](const Cart& cart, Hotd1Data* hotd1, const Progress& progress, PackResult& result, std::string& err) {
            return buildPack(cart, setup_.packsDir, hotd1, progress, result, err, setup_.freeBytes, setup_.keepDir, pc_.get());
        };
}

PackJob::~PackJob()
{
    cancel();
    join();
}

void PackJob::join()
{
    if (thread_.joinable()) thread_.join();
}

void PackJob::wait() { join(); }

void PackJob::cancel() { cancel_ = true; }

void PackJob::log(const std::string& line)
{
    if (setup_.logFile.empty()) return;
    std::ofstream out(std::filesystem::path(std::u8string(setup_.logFile.begin(), setup_.logFile.end())), std::ios::app | std::ios::binary);
    out << line << "\n";
}

bool PackJob::choosePc(const std::string& path)
{
    if (phase_ == JobPhase::Building) return false;
    auto pc = std::make_unique<PcSource>();
    std::string err;
    PcCheck check;
    if (pc->open(path, err)) {
        check = checkPc(*pc);
        PcGame game;   // (the program's tables are looked at too: its files can be whole and its build unknown)
        if (check.ok() && !game.open(*pc, err)) check.changed.push_back("Hod2.exe");
    } else
        for (const PcNeed& n : pcNeeds()) check.missing.push_back(n.file);
    check.zippedImage = pc->zippedImage();
    std::string what = check.ok() ? "complete" : err;
    for (const std::string& f : check.missing) what += " missing " + f;
    for (const std::string& f : check.changed) what += " changed " + f;
    log("check PC version " + path + ": " + what);
    std::lock_guard<std::mutex> l(mutex_);
    pcPath_ = path;
    pc_ = check.ok() ? std::move(pc) : nullptr;
    pcCheck_ = std::move(check);
    return true;
}

void PackJob::clearPc()
{
    if (phase_ == JobPhase::Building) return;
    std::lock_guard<std::mutex> l(mutex_);
    pcPath_.clear();
    pc_.reset();
    pcCheck_ = {};
}

std::string PackJob::pcSource() const
{
    std::lock_guard<std::mutex> l(mutex_);
    return pcPath_;
}
PcCheck PackJob::pcReport() const
{
    std::lock_guard<std::mutex> l(mutex_);
    return pcCheck_;
}
bool PackJob::pcReady() const
{
    std::lock_guard<std::mutex> l(mutex_);
    return pc_ != nullptr;
}

bool PackJob::choose(const std::string& path)
{
    if (phase_ == JobPhase::Building) return false;
    if (looksPcVersion(path)) return choosePc(path);
    join();
    {
        std::lock_guard<std::mutex> l(mutex_);
        source_ = path;
        report_ = {};
        error_.clear();
        step_.clear();
    }
    cart_.reset();
    cancel_ = false;
    phase_ = JobPhase::Checking;
    thread_ = std::thread([this, path] {
        auto cart = std::make_unique<Cart>();
        SourceReport r;
        try {
            r = setup_.check(path, *cart);
        } catch (const std::exception& e) {
            r.problem = SourceProblem::NotHotd2;
            r.detail = e.what();
        }
        log("check " + path + ": " + (r.ok() ? "complete" : r.detail));
        {
            std::lock_guard<std::mutex> l(mutex_);
            report_ = r;
        }
        if (r.ok()) cart_ = std::move(cart);
        phase_ = r.ok() ? JobPhase::Ready : JobPhase::Unusable;
    });
    return true;
}

bool PackJob::start()
{
    const JobPhase p = phase_;
    if (p != JobPhase::Ready && p != JobPhase::Built && p != JobPhase::Failed && p != JobPhase::Cancelled) return false;
    join();
    if (!cart_) return false;
    cancel_ = false;
    fraction_ = 0;
    {
        std::lock_guard<std::mutex> l(mutex_);
        error_.clear();
        step_.clear();
        result_ = {};
    }
    phase_ = JobPhase::Building;
    thread_ = std::thread([this] {
        PackResult result;
        std::string err;
        BuildResult r = BuildResult::Failed;
        log("build into " + setup_.packsDir);
        try {
            std::unique_ptr<Hotd1Data> hotd1;
            if (setup_.hotd1) {
                std::string h1;
                hotd1 = setup_.hotd1(h1);
                if (!hotd1) log("HOTD1 not read: " + h1);
            }
            const Progress progress = [this](int done, int total, const std::string& step) {
                fraction_ = total > 0 ? float(done) / float(total) : 0.0f;
                std::lock_guard<std::mutex> l(mutex_);
                step_ = step;
                return !cancel_;
            };
            r = setup_.build(*cart_, hotd1.get(), progress, result, err);
        } catch (const std::exception& e) {
            err = e.what();
        }
        for (const PackItem& i : result.items) {
            char t[32];
            std::snprintf(t, sizeof t, " %.1f s", i.seconds);
            log(i.built ? "  " + i.member + t : "  " + i.member + " left out: " + i.why);
            for (const std::string& n : i.notes) log("    " + n);
        }
        log(r == BuildResult::Ok ? "built" : r == BuildResult::Cancelled ? "cancelled" : "failed: " + err);
        {
            std::lock_guard<std::mutex> l(mutex_);
            result_ = result;
            error_ = err;
        }
        phase_ = r == BuildResult::Ok ? JobPhase::Built : r == BuildResult::Cancelled ? JobPhase::Cancelled : JobPhase::Failed;
    });
    return true;
}

bool PackJob::remove()
{
    if (phase_ == JobPhase::Building) return false;
    join();
    std::string err;
    const bool ok = removePack(setup_.packsDir, err);
    log(ok ? "pack removed" : "remove: " + err);
    {
        std::lock_guard<std::mutex> l(mutex_);
        error_ = err;
    }
    if (ok && phase_ == JobPhase::Built) phase_ = JobPhase::Ready;
    return ok;
}

std::string PackJob::source() const
{
    std::lock_guard<std::mutex> l(mutex_);
    return source_;
}
SourceReport PackJob::report() const
{
    std::lock_guard<std::mutex> l(mutex_);
    return report_;
}
std::string PackJob::step() const
{
    std::lock_guard<std::mutex> l(mutex_);
    return step_;
}
std::string PackJob::error() const
{
    std::lock_guard<std::mutex> l(mutex_);
    return error_;
}
PackResult PackJob::result() const
{
    std::lock_guard<std::mutex> l(mutex_);
    return result_;
}

} // namespace hotd::hotd2
