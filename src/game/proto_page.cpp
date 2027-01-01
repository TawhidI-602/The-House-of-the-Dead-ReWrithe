// The setup's Prototype Add-on page (proto_page.h).
#include "game/proto_page.h"

#include "game/lang.h"

#include <algorithm>
#include <filesystem>

namespace hotd::game {

namespace {

namespace fs = std::filesystem;
using hotdp::PackState;

constexpr uint32_t kText = 0x000000, kDim = 0x404040, kBlue = 0x000080, kOk = 0x107010, kWarn = 0x8A5A00, kBad = 0xB00000,
                   kHead = 0x280A0C, kRow = 0xFFFFFF, kRow2 = 0xF4F1EC, kEdge = 0x808080, kWhite = 0xFFFFFF;

// the pack's members by their names, in the order of the game
constexpr const char* kItems[] = {"Title Logo", "Chapter Cards", "Continue Screen", "Game Over", "Bacchus Picture", "Devilon Picture", "Cyril's axe", "Kenfis"};

fs::path path(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string utf8(const fs::path& p)
{
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}

} // namespace

void ProtoPage::open(const std::string& modsDir)
{
    open_ = true;
    question_ = false;
    if (busy()) return;
    const std::string packs = utf8(path(modsDir) / "packs");
    std::lock_guard<std::mutex> lock(mutex_);
    if (packs != packs_) state_ = State(), packs_ = packs;
    state_.pack = hotdp::packState(packs_);
}

bool ProtoPage::busy() const
{
    const Phase p = shown().phase;
    return p == Phase::Checking || p == Phase::Building;
}

ProtoPage::State ProtoPage::shown() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

void ProtoPage::wait()
{
    if (thread_.joinable()) thread_.join();
}

void ProtoPage::choose(const std::string& p)
{
    if (busy()) return;
    wait();
    question_ = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        state_.phase = Phase::Checking;
        state_.source = p;
        state_.error.clear(), state_.missing.clear();
    }
    thread_ = std::thread([this, p] {
        std::string err, missing;
        bool ok = false;
        try {
            hotdp::Source source;
            source.offerPath(p);
            ok = source.finish(err);
            if (ok) regions_ = source.regions();
            const std::vector<std::string> names = source.missingChips();
            for (size_t i = 0; i < names.size() && i < 3; ++i) missing += (i ? ", " : "") + names[i];
            if (names.size() > 3) missing += ", ...";
        } catch (const std::exception& e) {
            err = e.what();
        }
        std::lock_guard<std::mutex> lock(mutex_);
        state_.phase = ok ? Phase::Ready : Phase::Failed;
        state_.missing = missing;
        state_.error = missing.empty() ? err : std::string();
    });
}

void ProtoPage::build()
{
    wait();
    if (regions_.maincpu.empty()) return;
    cancel_ = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        state_.phase = Phase::Building;
        state_.done = 0, state_.error.clear();
    }
    thread_ = std::thread([this] {
        std::string err;
        const hotdp::Result r = hotdp::buildPack(
            regions_, packs_,
            [this](int done, int total, const std::string&) {
                std::lock_guard<std::mutex> lock(mutex_);
                state_.done = done, state_.total = std::max(total, 1);
                return !cancel_;
            },
            err);
        std::lock_guard<std::mutex> lock(mutex_);
        state_.phase = r == hotdp::Result::Ok ? Phase::Built : r == hotdp::Result::Cancelled ? Phase::Ready : Phase::Failed;
        state_.error = err;
        state_.pack = hotdp::packState(packs_);
    });
}

void ProtoPage::act(int action)
{
    switch (action) {
    case kProtoBuild: build(); break;
    case kProtoCancel: cancel_ = true; break;
    case kProtoRemove: question_ = true; break;
    case kProtoNo: question_ = false; break;
    case kProtoYes: {
        question_ = false;
        std::string err;
        const bool ok = hotdp::removePack(packs_, err);
        std::lock_guard<std::mutex> lock(mutex_);
        if (!ok) state_.error = err, state_.phase = Phase::Failed;
        else if (state_.phase == Phase::Built) state_.phase = Phase::Ready;
        state_.pack = hotdp::packState(packs_);
        break;
    }
    default: break;
    }
}

bool ProtoPage::back()
{
    if (question_) {
        question_ = false;
        return true;
    }
    if (busy()) return false;
    open_ = false;
    return true;
}

int ProtoPage::primary() const
{
    if (question_) return 0;
    const Phase p = shown().phase;
    return p == Phase::Built ? kProtoPlay : p == Phase::Ready ? kProtoBuild : 0;
}

std::string ProtoPage::key() const
{
    if (!open_) return {};
    const State s = shown();
    return "proto" + std::to_string(int(s.phase)) + ',' + std::to_string(int(s.pack)) + ',' + std::to_string(int(question_)) + ',' +
           std::to_string(s.done) + s.source + s.error + s.missing;
}

void ProtoPage::draw(const PageCanvas& c, float width, float footerY) const
{
    auto T = [](const char* s) { return lang::tr(s); };
    const State s = shown();
    const float L = 24, R = width - 24, colW = 440, tx = L + colW + 24, tw = R - tx, cap = 8.5f;
    auto para = [&](const std::string& str, float x, float& y, float w, float size, uint32_t rgb) {
        for (const std::string& l : c.wrap(str, w, size)) {
            c.text(l, x, y + size, size, rgb);
            y += size * 1.85f;
        }
    };

    float y = 78;
    c.text(T("Prototype Add-on"), L, y + 14, 13, kBad);
    y += 24;
    para(T("Optional. Made on your PC from your own copy of the HOTD1 prototype."), L, y, R - L, cap, kDim);
    y += 6;
    const float top = y;

    const std::string name = s.source.empty() ? std::string() : utf8(path(s.source).filename());
    const std::string label = T("HOTD1 Prototype:");
    c.text(label, L, y + 10, 10, kText);
    const float nx = L + c.textW(label, 10) + 10;
    const std::string shownName = name.empty() ? T("not chosen") : name;
    c.text(c.wrap(shownName, L + colW - nx, 10).front(), nx, y + 10, 10, name.empty() ? kEdge : kBlue);
    y += 18;
    const bool working = s.phase == Phase::Building || s.phase == Phase::Checking;
    c.button(T("Choose Zip..."), L, y, colW / 2 - 6, 34, kProtoZip, !working && !question_, false);
    c.button(T("Choose Folder..."), L + colW / 2 + 6, y, colW / 2 - 6, 34, kProtoFolder, !working && !question_, false);
    y += 44;
    para(T("Needed: the arcade prototype (MAME set \"hotdp\"). You can also drop a zip or a folder here."), L, y, colW, cap, kDim);
    y += 8;
    if (s.phase == Phase::Checking) para(T("Checking ..."), L, y, colW, cap, kDim);
    else if (!s.missing.empty()) para(lang::fmt("Not all of the prototype's files are here: {files}", {{"files", s.missing}}), L, y, colW, cap, kBad);
    else if (s.phase == Phase::Ready || s.phase == Phase::Built)
        para(lang::fmt("OK: {name} is complete.", {{"name", name}}), L, y, colW, cap, kOk);

    float ty = top;
    c.fill(tx, ty, tw, 30, kHead);
    c.text(T("What you get"), tx + 12, ty + 19, 9, kWhite);
    ty += 30;
    int n = 0;
    for (const char* item : kItems) {
        c.fill(tx, ty, tw, 26, n++ % 2 ? kRow2 : kRow);
        c.text(T(item), tx + 12, ty + 7 + cap, cap, kText);
        ty += 26;
    }
    ty += 8;
    para(T("Nothing is downloaded, and your files are only read."), tx, ty, tw, cap, kDim);
    ty += 10;
    if (question_) {
        para(T("Remove the add-on? You can build it again from your files."), tx, ty, tw, cap, kWarn);
    } else if (s.phase == Phase::Building) {
        para(T("Building the add-on ..."), tx, ty, tw, cap, kText);
        c.progress(tx, ty + 4, tw, float(s.done) / float(s.total));
    } else if (s.phase == Phase::Built) {
        para(T("Done. The add-on is built."), tx, ty, tw, cap, kOk);
    } else {
        if (s.phase == Phase::Failed && !s.error.empty()) {
            para(T("The add-on could not be built."), tx, ty, tw, cap, kBad);
            para(s.error, tx, ty, tw, cap, kBad);
        }
        if (s.pack == PackState::Outdated) para(T("This add-on was made by an older ReWrithe. Build it again to update it."), tx, ty, tw, cap, kWarn);
        if (s.pack == PackState::Current) para(T("The add-on is installed."), tx, ty, tw, cap, kOk);
    }

    const float BH = 34, gap = 8, third = (R - L - 2 * gap) / 3;
    const float x1 = L, x2 = L + third + gap, x3 = L + 2 * (third + gap);
    if (question_) {
        c.button(T("Remove the Add-on"), x1, footerY, third, BH, kProtoYes, true, false);
        c.button(T("Back"), x3, footerY, third, BH, kProtoNo, true, true);
        return;
    }
    if (s.phase == Phase::Building) {
        c.button(T("Cancel"), x3, footerY, third, BH, kProtoCancel, true, false);
        return;
    }
    if (s.phase == Phase::Built) c.button(T("Turn on and play"), x1, footerY, third, BH, kProtoPlay, true, true);
    else c.button(s.pack == PackState::None || s.pack == PackState::Foreign ? T("Build the Add-on") : T("Rebuild the Add-on"), x1, footerY,
                  third, BH, kProtoBuild, s.phase == Phase::Ready, true);
    c.button(T("Remove the Add-on"), x2, footerY, third, BH, kProtoRemove,
             (s.pack == PackState::Current || s.pack == PackState::Outdated) && !working, false);
    c.button(T("Back"), x3, footerY, third, BH, kProtoBack, true, false);
}

} // namespace hotd::game
