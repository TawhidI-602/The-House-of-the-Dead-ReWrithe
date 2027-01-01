// HOTD2 add-on: what was given (source_probe.h). Our own code.
#include "addon/hotd2/source_probe.h"

#include "addon/hotd2/pc_source.h"
#include "assets/archive.h"

#include <algorithm>
#include <filesystem>

namespace hotd::hotd2 {

namespace {

namespace fs = std::filesystem;

fs::path path(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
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

bool holdsZips(const fs::path& p)
{
    ZipFile z;
    std::string err;
    if (lower(utf8(p.extension())) != ".zip" || !z.open(utf8(p), err)) return false;
    return std::any_of(z.entries().begin(), z.entries().end(), [](const ZipFile::Entry& e) {
        const std::string n = lower(e.name);
        return n.size() > 4 && (n.compare(n.size() - 4, 4, ".zip") == 0 || n.compare(n.size() - 3, 3, ".7z") == 0);
    });
}

} // namespace

bool looksPcVersion(const std::string& given)
{
    PcSource pc;
    std::string err;
    return pc.open(given, err) || pc.zippedImage();
}

SourceReport probeSource(const std::string& given, Cart& cart)
{
    SourceReport r;
    std::error_code ec;
    const fs::path p = path(given);
    if (given.empty() || !fs::exists(p, ec)) {
        r.problem = SourceProblem::NotFound;
        return r;
    }
    if (const std::string ext = lower(utf8(p.extension())); (ext == ".7z" || ext == ".rar") && !fs::is_directory(p, ec)) {
        r.problem = SourceProblem::Archive;
        r.detail = "a " + ext + " archive is not read";
        return r;
    }
    std::vector<std::string> log;
    const int chips = cart.offerPath(given, log);
    std::string err;
    bool ready = cart.finish(err);
    // a clone's own zip holds the program only: the data chips are in the parent's, usually beside it
    if (!ready && cart.program() && !cart.missingChips().empty() && !fs::is_directory(p, ec)) {
        const fs::path parent = p.parent_path() / (std::string(cart.layout().programs[0].id) + ".zip");
        if (parent != p && fs::is_regular_file(parent, ec)) {
            cart.offerPath(utf8(parent), log);
            ready = cart.finish(err);
        }
    }
    r.detail = err;
    if (ready) {
        r.problem = SourceProblem::None;
        return r;
    }
    const std::vector<std::string> missing = cart.missingChips();
    const bool anything = chips > 0;
    bool unreadableZip = false;
    for (const std::string& s : cart.problems()) unreadableZip |= s.find(" cannot be read as a zip") != std::string::npos;
    if (!anything && cart.sawHotd1()) {
        r.problem = SourceProblem::Hotd1;
    } else if (!anything && looksPcVersion(given)) {
        r.problem = SourceProblem::PcVersion;
    } else if (unreadableZip && !anything) {
        r.problem = SourceProblem::DamagedZip;
    } else if (!anything && holdsZips(p)) {
        r.problem = SourceProblem::ZipInZip;
    } else if (!cart.problems().empty() && (anything || !unreadableZip)) {
        r.problem = SourceProblem::Damaged;
        r.count = int(cart.problems().size());
        for (const std::string& s : cart.problems()) r.files.push_back(s.substr(0, s.find(' ')));
    } else if (anything && !missing.empty()) {
        r.problem = SourceProblem::Missing;
        r.count = int(missing.size()) + (cart.program() ? 0 : 1);
        r.files = missing;
        if (!cart.program()) r.files.push_back(cart.layout().programs[0].chip);
    } else if (cart.program() && !cart.program()->supported) {
        r.problem = SourceProblem::OtherSet;
        r.set = cart.program()->id;
    } else if (anything && !cart.program()) {
        r.problem = SourceProblem::Missing;
        r.count = 1;
        r.files = {cart.layout().programs[0].chip};
    } else {
        r.problem = SourceProblem::NotHotd2;
    }
    return r;
}

std::string hotd2Beside(const std::string& hotd1Arcade)
{
    if (hotd1Arcade.empty()) return {};
    std::error_code ec;
    const fs::path a = path(hotd1Arcade);
    const fs::path f = (fs::is_directory(a, ec) ? a : a.parent_path()) / "hotd2.zip";
    return fs::is_regular_file(f, ec) ? utf8(f) : std::string();
}

} // namespace hotd::hotd2
