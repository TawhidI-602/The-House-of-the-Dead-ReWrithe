// The setup's HOTD2 Add-on page (addon_page.h).
#include "game/addon_page.h"

#include "addon/hotd2/hotd1_engine.h"
#include "game/lang.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace hotd::game {

namespace {

namespace fs = std::filesystem;
using hotd2::JobPhase;
using hotd2::PackRow;
using hotd2::PackState;
using hotd2::SourceProblem;

constexpr uint32_t kText = 0x000000, kDim = 0x404040, kBlue = 0x000080, kOk = 0x107010, kWarn = 0x8A5A00, kBad = 0xB00000,
                   kHead = 0x280A0C, kRow = 0xFFFFFF, kRow2 = 0xF4F1EC, kEdge = 0x808080, kWhite = 0xFFFFFF;

fs::path path(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string utf8(const fs::path& p)
{
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}

const char* rowLabel(PackRow r)
{
    switch (r) {
    case PackRow::Models: return "Characters, zombies and creatures";
    case PackRow::Hud: return "HUD, blood and crosshairs";
    case PackRow::Sounds: return "Sounds and voices";
    case PackRow::Music: return "Music";
    case PackRow::Recap: return "The HOTD1 recap intro";
    }
    return "";
}

std::string mbText(uint64_t bytes)
{
    char b[32];
    if (bytes >= (1ull << 30)) std::snprintf(b, sizeof b, "%.1f GB", double(bytes) / double(1ull << 30));
    else std::snprintf(b, sizeof b, "%.0f MB", double(bytes) / double(1ull << 20));
    return b;
}

// the builder's error in the player's language: the disk space one has a key (not lang::tr: the generic pattern
// "{type}, {chapter}" takes the whole sentence); the rest are the system's own words
std::string errorText(const std::string& e)
{
    unsigned long long need = 0, free = 0;
    if (std::sscanf(e.c_str(), "Not enough disk space: %llu MB needed, %llu MB free.", &need, &free) == 2)
        return lang::fmt("Not enough disk space: {n} MB needed, {n2} MB free.", {{"n", std::to_string(need)}, {"n2", std::to_string(free)}});
    return e;
}

// a path as the system writes it (the player reads these)
std::string native(const std::string& p) { return utf8(path(p).make_preferred()); }

std::string keepDir(const std::string& modsDir) { return native(utf8(path(modsDir).parent_path() / "mods-kept")); }

// where the files the last pack was built from are remembered (beside the log, in the player's settings): an
// outdated pack is then rebuilt with one click
fs::path sourceNote(const std::string& logFile) { return path(logFile).parent_path() / "hotd2_source.txt"; }

} // namespace

std::string addonSourceText(const hotd2::SourceReport& r, const std::string& name)
{
    std::string files;
    for (size_t i = 0; i < r.files.size() && i < 3; ++i) files += (i ? ", " : "") + r.files[i];
    if (r.files.size() > 3) files += ", ...";
    const std::string n = std::to_string(r.count);
    switch (r.problem) {
    case SourceProblem::None: return lang::fmt("OK: {name} is complete.", {{"name", name}});
    case SourceProblem::NotFound: return lang::tr("That file or folder was not found.");
    case SourceProblem::Hotd1: return lang::tr("This is HOTD1, not HOTD2. Choose your HOTD2 arcade files (MAME set \"hotd2\").");
    case SourceProblem::PcVersion: return lang::tr("This is the PC version of HOTD2. The arcade version is needed here (MAME set \"hotd2\").");
    case SourceProblem::DamagedZip: return lang::tr("This zip is damaged. Copy or make it again.");
    case SourceProblem::ZipInZip: return lang::tr("This zip holds another zip. Unpack it once, then choose what is inside.");
    case SourceProblem::Damaged: return lang::fmt("Damaged or from another dump: {files}. A good copy of the set \"hotd2\" is needed.", {{"files", files}});
    case SourceProblem::Missing:
        return r.count == 1 ? lang::fmt("1 file is missing: {files}", {{"files", files}})
                            : lang::fmt("{n} files are missing: {files}", {{"n", n}, {"files", files}});
    case SourceProblem::OtherSet: return lang::fmt("This is the set \"{set}\" (another region). Only \"hotd2\" is supported.", {{"set", r.set}});
    case SourceProblem::NotHotd2: return lang::tr("No HOTD2 arcade files found here.");
    case SourceProblem::Archive: return lang::tr("A .7z or .rar archive cannot be opened here. Unpack it, then choose what is inside.");
    }
    return {};
}

void AddonPage::open(const Where& w)
{
    open_ = true;
    question_ = kNoQuestion;
    if (job_ && (job_->phase() == JobPhase::Building || where_.modsDir == w.modsDir)) return;
    where_ = w;
    beside_ = hotd2::hotd2Beside(w.hotd1Arcade);
    hotd2::PackJob::Setup s;
    s.packsDir = utf8(path(w.modsDir) / "packs");
    s.keepDir = keepDir(w.modsDir);
    s.logFile = w.logFile;
    s.freeBytes = testFreeBytes;
    const std::string regions = w.regionsDir;
    s.hotd1 = [regions](std::string& err) { return hotd2::openArcadeHotd1(regions, err); };
    job_ = std::make_unique<hotd2::PackJob>(std::move(s));
    if (job_->pack() == PackState::Outdated && !where_.logFile.empty()) {
        if (const std::string pc = remembered(2); !pc.empty()) job_->choosePc(pc);
        if (const std::string last = remembered(1); !last.empty()) job_->choose(last);
    } else if (job_->pack() == PackState::Current && hotd2::readStamp(utf8(path(job_->setup().packsDir) / hotd2::kPackFolder)).pc) {
        if (const std::string pc = remembered(2); !pc.empty()) job_->choosePc(pc);   // (a rebuild keeps it)
    }
}

std::string AddonPage::remembered(int line) const
{
    if (where_.logFile.empty()) return {};
    std::ifstream in(sourceNote(where_.logFile), std::ios::binary);
    std::string l;
    for (int i = 0; i < line; ++i)
        if (!std::getline(in, l)) return {};
    if (!l.empty() && l.back() == '\r') l.pop_back();
    std::error_code ec;
    return !l.empty() && fs::exists(path(l), ec) ? l : std::string();
}

void AddonPage::build()
{
    if (!job_->start() || where_.logFile.empty()) return;
    std::ofstream(sourceNote(where_.logFile), std::ios::binary) << job_->source() << "\n" << (job_->pcReady() ? job_->pcSource() : std::string());
}

bool AddonPage::building() const { return job_ && job_->phase() == JobPhase::Building; }

void AddonPage::choose(const std::string& p)
{
    question_ = kNoQuestion;
    test_.reset();
    if (!job_) return;
    job_->choose(p);
    // the PC version added later: the arcade files of the last build are looked at again, so one click rebuilds
    if (job_->phase() == JobPhase::Empty && !job_->pcSource().empty())
        if (const std::string last = remembered(1); !last.empty()) job_->choose(last);
}

AddonPage::Shown AddonPage::shown() const
{
    if (test_) return *test_;
    Shown s;
    if (!job_) return s;
    s.phase = job_->phase();
    s.report = job_->report();
    s.pack = job_->pack();
    s.source = job_->source();
    s.step = job_->step();
    s.error = job_->error();
    s.fraction = job_->fraction();
    s.beside = beside_;
    std::error_code ec;
    s.hotd1 = fs::is_directory(path(where_.regionsDir), ec);
    s.pcSource = job_->pcSource();
    s.pc = job_->pcReport();
    s.pcInPack = hotd2::readStamp(utf8(path(job_->setup().packsDir) / hotd2::kPackFolder)).pc;
    return s;
}

void AddonPage::testShow(const Shown& s, int question)
{
    open_ = true;
    test_ = std::make_unique<Shown>(s);
    question_ = Question(question);
}

void AddonPage::act(int action)
{
    if (!job_) return;
    switch (action) {
    case kAddonBeside: choose(beside_); break;
    case kAddonBuild:
        if (job_->pack() == PackState::Foreign) question_ = kReplaceForeign;
        else build();
        break;
    case kAddonCancel: job_->cancel(); break;
    case kAddonRemove: question_ = kAskRemove; break;
    case kAddonYes:
        if (question_ == kReplaceForeign) build();
        else if (question_ == kAskRemove) job_->remove();
        question_ = kNoQuestion;
        break;
    case kAddonNo: question_ = kNoQuestion; break;
    default: break;
    }
}

bool AddonPage::back()
{
    if (question_ != kNoQuestion) {
        question_ = kNoQuestion;
        return true;
    }
    if (building()) return false;
    open_ = false;
    return true;
}

// a complete PC version is chosen and the installed pack was built without one: building again adds its parts
bool AddonPage::addsPc(const Shown& s)
{
    return !s.pcSource.empty() && s.pc.ok() && !s.pcInPack && (s.pack == PackState::Current || s.pack == PackState::Outdated);
}

int AddonPage::primary() const
{
    const Shown s = shown();
    if (question_ != kNoQuestion) return 0;   // (a question is answered by choosing, never by a held Enter)
    if (s.phase == JobPhase::Built) return addsPc(s) ? kAddonBuild : kAddonPlay;
    if (s.phase == JobPhase::Ready || s.phase == JobPhase::Failed || s.phase == JobPhase::Cancelled) return kAddonBuild;
    return 0;
}

std::string AddonPage::key() const
{
    if (!open_) return {};
    const Shown s = shown();
    return "addon" + std::to_string(int(s.phase)) + ',' + std::to_string(int(s.report.problem)) + ',' + std::to_string(int(s.pack)) + ',' +
           std::to_string(int(question_)) + ',' + std::to_string(int(s.fraction * 200)) + s.source + s.step + s.error + '|' + s.pcSource +
           std::to_string(s.pc.missing.size()) + ',' + std::to_string(s.pc.changed.size()) + ',' + std::to_string(int(s.pcInPack));
}

void AddonPage::draw(const PageCanvas& c, float width, float footerY) const
{
    auto T = [](const char* s) { return lang::tr(s); };
    const Shown s = shown();
    const float L = 24, R = width - 24, colW = 440, tx = L + colW + 24, tw = R - tx, cap = 8.5f;
    auto para = [&](const std::string& str, float x, float& y, float w, float size, uint32_t rgb) {
        for (const std::string& l : c.wrap(str, w, size)) {
            c.text(l, x, y + size, size, rgb);
            y += size * 1.85f;
        }
    };
    // a line that gets smaller capitals to fit (never under 7.5), then loses its end
    auto line = [&](std::string str, float x, float baseline, float w, float size, uint32_t rgb) {
        const float full = c.textW(str, size);
        if (full > w) size = std::max(7.5f, size * w / full * 0.98f);
        if (c.textW(str, size) > w) str = c.wrap(str, w - c.textW("...", size), size).front() + "...";
        c.text(str, x, baseline, size, rgb);
    };

    float y = 78;
    line(T("HOTD2 Add-on"), L, y + 14, colW, 13, kBad);
    y += 24;
    para(T("Optional. Made on your PC from your own copy of HOTD2."), L, y, R - L, cap, kDim);
    y += 6;
    const float top = y;

    const std::string name = s.source.empty() ? std::string() : utf8(path(s.source).filename());
    const std::string label = T("HOTD2 Arcade:");
    c.text(label, L, y + 10, 10, kText);
    const float nx = L + c.textW(label, 10) + 10;
    line(name.empty() ? T("not chosen") : name, nx, y + 10, L + colW - nx, 10, name.empty() ? kEdge : kBlue);
    y += 18;
    const bool busy = s.phase == JobPhase::Building || s.phase == JobPhase::Checking;
    c.button(T("Choose Zip..."), L, y, colW / 2 - 6, 34, kAddonZip, !busy && question_ == kNoQuestion, false);
    c.button(T("Choose Folder..."), L + colW / 2 + 6, y, colW / 2 - 6, 34, kAddonFolder, !busy && question_ == kNoQuestion, false);
    y += 44;
    para(T("Needed: the Sega NAOMI arcade version (MAME set \"hotd2\"). You can also drop a zip or a folder here."), L, y, colW, cap, kDim);
    y += 8;
    if (s.phase == JobPhase::Checking) para(T("Checking ..."), L, y, colW, cap, kDim);
    else if (s.phase != JobPhase::Empty)
        para(addonSourceText(s.report, name), L, y, colW, cap, s.report.ok() ? kOk : kBad);
    if (s.phase == JobPhase::Empty && !s.beside.empty()) {
        para(T("A hotd2.zip is next to your HOTD1 files."), L, y, colW, cap, kText);
        c.button(T("Use it"), L, y + 4, 200, 32, kAddonBeside, question_ == kNoQuestion, false);
        y += 44;
    }
    // the PC version, optional
    y += 10;
    const std::string pcName = s.pcSource.empty() ? std::string() : utf8(path(s.pcSource).filename());
    const std::string pcLabel = T("HOTD2 PC (optional):");
    c.text(pcLabel, L, y + 10, 10, kText);
    const float px = L + c.textW(pcLabel, 10) + 10;
    line(pcName.empty() ? T("not chosen") : pcName, px, y + 10, L + colW - px, 10, pcName.empty() ? kEdge : kBlue);
    y += 18;
    c.button(T("Choose Zip..."), L, y, colW / 2 - 6, 34, kAddonPcZip, !busy && question_ == kNoQuestion, false);
    c.button(T("Choose Folder..."), L + colW / 2 + 6, y, colW / 2 - 6, 34, kAddonPcFolder, !busy && question_ == kNoQuestion, false);
    y += 44;
    para(T("Adds the HOTD1 recap intro, its characters and the Bullseye, Scope and Cross crosshairs. Other models always come from the arcade version, the best quality."), L, y,
         colW, cap, kDim);
    if (!pcName.empty()) {
        y += 4;
        auto list = [](const std::vector<std::string>& files) {   // the first three
            std::string out;
            for (size_t i = 0; i < files.size() && i < 3; ++i) out += (i ? ", " : "") + files[i];
            return files.size() > 3 ? out + ", ..." : out;
        };
        if (s.pc.zippedImage) para(T("This zip holds a CD image. Unpack it, then choose the .iso or .cue file."), L, y, colW, cap, kBad);
        else if (!s.pc.missing.empty()) para(lang::fmt("Missing from the PC version: {files}", {{"files", list(s.pc.missing)}}), L, y, colW, cap, kBad);
        else if (!s.pc.changed.empty())
            para(lang::fmt("Changed, or another release: {files}. An unchanged copy is needed.", {{"files", list(s.pc.changed)}}), L, y,
                 colW, cap, kBad);
        else para(lang::fmt("OK: {name} is complete.", {{"name", pcName}}), L, y, colW, cap, kOk);
    }

    // the table: a row for each kind of part the importer builds
    std::vector<PackRow> rows;
    std::string without;
    for (const hotd2::PackPart& p : hotd2::packParts()) {
        if (!p.onCart) continue;
        if (std::find(rows.begin(), rows.end(), p.row) == rows.end()) rows.push_back(p.row);
    }
    std::sort(rows.begin(), rows.end());
    float ty = top;
    const float colArcade = 70, colPc = 96, both = colArcade + colPc;
    c.fill(tx, ty, tw, 30, kHead);
    line(T("What you get"), tx + 12, ty + 19, tw - both - 24, 9, kWhite);
    line(T("Arcade"), tx + tw - both, ty + 19, colArcade - 8, 9, kWhite);
    line(T("Arcade + PC"), tx + tw - colPc, ty + 19, colPc - 8, 9, kWhite);
    ty += 30;
    int n = 0;
    auto row = [&](const std::string& what, bool arcade) {
        const std::vector<std::string> lines = c.wrap(what, tw - both - 24, cap);
        const float h = std::max(26.0f, 10 + float(lines.size()) * cap * 1.85f);
        c.fill(tx, ty, tw, h, n++ % 2 ? kRow2 : kRow);
        float ly = ty + 7;
        for (const std::string& l : lines) c.text(l, tx + 12, ly + cap, cap, kText), ly += cap * 1.85f;
        line(arcade ? T("Yes") : std::string("-"), tx + tw - both, ty + 7 + cap, colArcade - 8, cap, arcade ? kOk : kDim);
        line(T("Yes"), tx + tw - colPc, ty + 7 + cap, colPc - 8, cap, kOk);
        ty += h;
    };
    for (PackRow r : rows) row(T(rowLabel(r)), true);
    row(T(rowLabel(PackRow::Recap)), false);
    row(T("Bullseye, Scope and Cross crosshairs"), false);
    ty += 8;
    para(T("Nothing is downloaded, and your files are only read."), tx, ty, tw, cap, kDim);
    if (!s.hotd1) {
        ty += 6;
        para(T("Without your HOTD1 arcade files these are left out: creatures, corpses, the gun model and the car."), tx, ty, tw, cap, kWarn);
    }

    // below the table: the pack that is there, the build and its end
    ty += 10;
    if (question_ == kReplaceForeign) {
        para(lang::fmt("A HOTD2 pack the setup did not make is here. It will be moved to {dir}, not deleted. Build?",
                       {{"dir", keepDir(where_.modsDir)}}), tx, ty, tw, cap, kWarn);
    } else if (question_ == kAskRemove) {
        para(T("Remove the add-on? You can build it again from your files."), tx, ty, tw, cap, kWarn);
    } else if (s.phase == JobPhase::Building) {
        const std::string member = s.step.substr(0, s.step.find(':'));
        std::string what;   // the step's row of the table (no spaces in some languages: not told by the text)
        for (const hotd2::PackPart& p : hotd2::packParts())
            if (member == p.member) what = T(rowLabel(p.row));
        const std::string percent = std::to_string(int(s.fraction * 100)) + " %";
        para(T("Building the add-on ...") + " " + percent, tx, ty, tw, cap, kText);
        line(what, tx, ty + cap, tw, cap, kDim);
        ty += 20;
        c.progress(tx, ty, tw, s.fraction);
    } else if (s.phase == JobPhase::Built) {
        para(T("Done. The add-on is built."), tx, ty, tw, cap, kOk);
        if (!s.pcInPack) para(T("The HOTD1 recap intro and the Bullseye, Scope and Cross crosshairs need the PC version."), tx, ty, tw, cap, kDim);
    } else if (s.phase == JobPhase::Failed) {
        para(T("The add-on could not be built."), tx, ty, tw, cap, kBad);
        para(errorText(s.error), tx, ty, tw, cap, kBad);
        para(lang::fmt("Details: {file}", {{"file", native(where_.logFile)}}), tx, ty, tw, cap, kDim);   // (wrapped: a path has no spaces)
    } else {
        if (s.phase == JobPhase::Cancelled) para(T("Cancelled. Nothing was changed."), tx, ty, tw, cap, kText);
        if (s.pack == PackState::Outdated) para(T("This add-on was made by an older ReWrithe. Build it again to update it."), tx, ty, tw, cap, kWarn);
        if (s.pack == PackState::Current) para(T("The add-on is installed."), tx, ty, tw, cap, kOk);
        if (s.phase == JobPhase::Ready) {
            std::error_code ec;
            fs::path at = path(where_.modsDir);
            while (!at.empty() && !fs::exists(at, ec) && at != at.parent_path()) at = at.parent_path();
            const fs::space_info space = fs::space(at, ec);
            para(lang::fmt("Free space: {free}    Needed: about {need}",
                           {{"free", ec ? T("unknown") : mbText(space.available)}, {"need", mbText(hotd2::kPackSpaceNeeded)}}), tx, ty, tw, cap, kDim);
        }
    }

    if (addsPc(s) && question_ == kNoQuestion && s.phase != JobPhase::Building) {
        if (s.phase == JobPhase::Empty)
            para(T("Choose your arcade files too, then build again to add what the PC version gives."), tx, ty, tw, cap, kWarn);
        else para(T("Build again to add what the PC version gives."), tx, ty, tw, cap, kWarn);
    }

    // the footer
    const float BH = 34, gap = 8, third = (R - L - 2 * gap) / 3;
    const float x1 = L, x2 = L + third + gap, x3 = L + 2 * (third + gap);
    if (question_ != kNoQuestion) {
        c.button(question_ == kAskRemove ? T("Remove the Add-on") : T("Build the Add-on"), x1, footerY, third, BH, kAddonYes, true, false);
        c.button(T("Back"), x3, footerY, third, BH, kAddonNo, true, true);
        return;
    }
    if (s.phase == JobPhase::Building) {
        c.button(T("Cancel"), x3, footerY, third, BH, kAddonCancel, true, false);
        return;
    }
    const bool adds = addsPc(s);
    const bool canBuild = s.phase == JobPhase::Ready || s.phase == JobPhase::Failed || s.phase == JobPhase::Cancelled ||
                          (s.phase == JobPhase::Built && adds);
    if (s.phase == JobPhase::Built && !adds) c.button(T("Turn on and play"), x1, footerY, third, BH, kAddonPlay, true, true);
    else c.button(s.pack == PackState::None || s.pack == PackState::Foreign ? T("Build the Add-on") : T("Rebuild the Add-on"), x1, footerY, third, BH,
                  kAddonBuild, canBuild, true);
    const bool ours = s.pack == PackState::Current || s.pack == PackState::Outdated;
    c.button(T("Remove the Add-on"), x2, footerY, third, BH, kAddonRemove, ours && s.phase != JobPhase::Checking, false);
    c.button(T("Back"), x3, footerY, third, BH, kAddonBack, true, false);
}

} // namespace hotd::game
