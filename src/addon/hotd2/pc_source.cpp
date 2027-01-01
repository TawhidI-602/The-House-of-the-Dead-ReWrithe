// HOTD2 add-on: the player's HOTD2 PC version (pc_source.h).
#include "addon/hotd2/pc_source.h"

#include "addon/hotd2/civ_voices_pc.h"
#include "addon/hotd2/pc_crosshairs.h"
#include "addon/hotd2/pc_disc.h"
#include "addon/hotd2/pc_recap_files.h"
#include "addon/hotd2/prs.h"
#include "util/file64.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>

namespace hotd::hotd2 {

namespace {

namespace fs = std::filesystem;

fs::path fsPath(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string utf8(const fs::path& p)
{
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}
std::string lower(std::string s)
{
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return s;
}
constexpr const char* kProgram = "hod2.exe";
constexpr uint64_t kBiggestFile = 64ull << 20;   // (no file the importer uses is near this)

// the entry of `dir` with this name, whatever its case ("" none)
fs::path child(const fs::path& dir, const std::string& name)
{
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (lower(utf8(it->path().filename())) == name) return it->path();
    return {};
}

// the file `rel` (lower case, forward slashes) under `dir`, whatever its case ("" none). Every folder that fits is
// looked into: a case-sensitive disk can hold both "BGM" and "bgm" of one game
fs::path below(const fs::path& dir, const std::string& rel)
{
    const size_t slash = rel.find('/');
    std::error_code ec, ec2;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (lower(utf8(it->path().filename())) != rel.substr(0, slash)) continue;
        if (slash == std::string::npos) return it->path();
        if (!it->is_directory(ec2)) continue;
        if (fs::path at = below(it->path(), rel.substr(slash + 1)); !at.empty()) return at;
    }
    return {};
}

} // namespace

PcSource::PcSource() = default;
PcSource::~PcSource() = default;

bool PcSource::open(const std::string& path, std::string& err)
{
    path_ = path;
    root_.clear();
    zip_.reset();
    entries_.clear();
    disc_.reset();
    zippedImage_ = false;
    std::error_code ec;
    const fs::path p = fsPath(path);
    if (fs::is_directory(p, ec)) {
        std::vector<fs::path> level{p};
        for (int depth = 0; depth <= 3 && !level.empty(); ++depth) {
            std::vector<fs::path> next;
            for (const fs::path& d : level) {
                if (!child(d, kProgram).empty()) {
                    root_ = utf8(d);
                    return true;
                }
                for (fs::directory_iterator it(d, ec), end; !ec && it != end && next.size() < 2000; it.increment(ec))
                    if (it->is_directory(ec)) next.push_back(it->path());
            }
            level = std::move(next);
        }
    } else if (lower(utf8(p.filename())) == kProgram) {
        root_ = utf8(p.parent_path());
        return true;
    } else if (disc::isDiscImage(path)) {
        auto d = std::make_unique<PcDisc>();
        std::string why;
        if (d->open(path, why)) {
            disc_ = std::move(d);
            return true;
        }
    } else if (lower(utf8(p.extension())) == ".zip") {
        auto z = std::make_unique<ZipFile>();
        if (!z->open(path, err)) return false;
        const std::string program = kProgram;
        std::optional<std::string> prefix;
        for (const ZipFile::Entry& e : z->entries()) {
            const std::string n = lower(e.name);
            if (n == program) prefix = "";
            else if (n.size() > program.size() && n.ends_with("/" + program)) prefix = n.substr(0, n.size() - program.size());
            if (prefix) break;
        }
        if (prefix) {
            for (size_t i = 0; i < z->entries().size(); ++i) {
                const std::string n = lower(z->entries()[i].name);
                if (n.starts_with(*prefix)) entries_[n.substr(prefix->size())] = i;
            }
            zip_ = std::move(z);
            return true;
        }
        zippedImage_ = std::any_of(z->entries().begin(), z->entries().end(), [](const ZipFile::Entry& e) {
            const std::string n = lower(e.name);
            return n.ends_with(".iso") || n.ends_with(".img") || n.ends_with(".cue");
        });
    }
    err = path + ": not the PC version of HOTD2 (no Hod2.exe)";
    return false;
}

std::optional<std::vector<uint8_t>> PcSource::read(const std::string& rel) const
{
    if (disc_) {   // (the English CD's cabinet stores no folders: the files the importer knows are told by content)
        std::vector<uint32_t> accept;
        for (const PcNeed& n : pcRecapFiles())
            if (lower(n.file) == lower(rel)) accept = {n.crc, n.otherForm.front().crc};
        if (lower(rel) == lower(pcThanksNeed().file)) accept = {pcThanksNeed().crc};
        return disc_->read(lower(rel), accept);
    }
    std::vector<uint8_t> out;
    if (zip_) {
        const auto e = entries_.find(lower(rel));
        if (e == entries_.end()) return std::nullopt;
        const ZipFile::Entry& entry = zip_->entries()[e->second];
        std::string err;
        if (entry.size > kBiggestFile || !zip_->read(entry, out, err)) return std::nullopt;
        return out;
    }
    const fs::path at = root_.empty() ? fs::path() : below(fsPath(root_), lower(rel));
    std::error_code ec;
    if (root_.empty() || at.empty() || !fs::is_regular_file(at, ec) || fs::file_size(at, ec) > kBiggestFile || ec)
        return std::nullopt;
    std::FILE* f = hotd::fopenLong(utf8(at));
    if (!f) return std::nullopt;
    uint8_t buf[65536];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) out.insert(out.end(), buf, buf + n);
    std::fclose(f);
    return out;
}

const std::vector<PcNeed>& pcNeeds()
{
    static const std::vector<PcNeed> needs = [] {
        std::vector<PcNeed> out{pcCrosshairNeed(), pcThanksNeed()};
        out.insert(out.end(), pcRecapFiles().begin(), pcRecapFiles().end());
        return out;
    }();
    return needs;
}

std::optional<size_t> findWindow(const std::vector<uint8_t>& data, size_t len, uint32_t crc)
{
    for (size_t at = 0; len && at + len <= data.size(); at += 2)
        if (hotd::crc32(data.data() + at, len) == crc) return at;
    return std::nullopt;
}

bool pcNeedMet(const PcSource& pc, const PcNeed& need, bool* there)
{
    const std::optional<std::vector<uint8_t>> data = pc.read(need.file);
    if (there) *there = data.has_value();
    if (!data) return false;
    if (need.window) return findWindow(*data, need.window, need.crc).has_value();
    if (!need.tail) return hotd::crc32(data->data(), data->size()) == need.crc;
    const std::vector<uint8_t> d = prsLoad(data->data(), data->size());
    return d.size() >= need.tail && hotd::crc32(d.data() + d.size() - need.tail, need.tail) == need.crc;
}

PcCheck checkPc(const PcSource& pc, const std::vector<PcNeed>& needs)
{
    PcCheck out;
    for (const PcNeed& need : needs) {
        bool there = false;
        if (pcNeedMet(pc, need, &there)) continue;
        // the other release's form: its first file says whether this is that release, then the rest is named
        if (there && !need.otherForm.empty() && pcNeedMet(pc, need.otherForm.front())) {
            for (const PcNeed& other : need.otherForm) {
                bool has = false;
                if (!pcNeedMet(pc, other, &has)) (has ? out.changed : out.missing).push_back(other.file);
            }
        } else {
            (there ? out.changed : out.missing).push_back(need.file);
        }
    }
    // (two needs may name one file)
    for (std::vector<std::string>* list : {&out.missing, &out.changed})
        list->erase(std::unique(list->begin(), list->end()), list->end());
    return out;
}

} // namespace hotd::hotd2
