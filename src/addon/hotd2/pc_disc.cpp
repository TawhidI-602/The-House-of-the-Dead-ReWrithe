// HOTD2 add-on: the PC version from its CD image (pc_disc.h).
#include "addon/hotd2/pc_disc.h"

#include "assets/archive.h"

#include <algorithm>

namespace hotd::hotd2 {

namespace {

std::string lower(std::string s)
{
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return s;
}

// Microsoft's installer names a cabinet's files "F<number>_<name>"
std::string plainName(const std::string& n)
{
    const size_t u = n.find('_');
    if (n.empty() || n[0] != 'f' || u == std::string::npos || u < 2) return n;
    for (size_t i = 1; i < u; ++i)
        if (n[i] < '0' || n[i] > '9') return n;
    return n.substr(u + 1);
}

} // namespace

ReadAt PcDisc::opened(const std::string& name) const
{
    const auto it = files_.find(name);
    if (it == files_.end()) return {};
    return [volume = volume_, file = it->second](uint64_t off, uint8_t* out, size_t n) {
        return volume->read(file, off, out, n);
    };
}

bool PcDisc::open(const std::string& path, std::string& err)
{
    files_.clear();
    cab_.reset();
    volume_ = std::make_shared<disc::Volume>();
    if (!volume_->open(path, err)) return false;
    for (const disc::Volume::File& f : volume_->files()) files_[lower(f.path)] = f;
    if (!files_.count("hod2.exe")) {
        err = "no Hod2.exe on the disc";
        return false;
    }
    folders_ = false;
    if (const auto it = files_.find("data1.hdr"); it != files_.end() && it->second.size <= (8u << 20)) {
        std::vector<uint8_t> header(it->second.size);
        if (volume_->read(it->second, 0, header.data(), header.size())) {
            cab_ = openIsCab(std::move(header),
                             [this](int n) { return opened("data" + std::to_string(n) + ".cab"); });
            folders_ = cab_ != nullptr;
        }
    }
    if (!cab_)
        if (ReadAt data = opened("data.cab")) cab_ = openMsCab(std::move(data));
    return true;
}

std::optional<std::vector<uint8_t>> PcDisc::read(const std::string& rel, const std::vector<uint32_t>& accept) const
{
    // the cabinet holds what gets installed; a loose file of the disc only when the cabinet has none of the name (the
    // Japanese disc's own Hod2.exe is not the installed one)
    const std::string base = rel.substr(rel.rfind('/') + 1);
    std::optional<std::vector<uint8_t>> found;
    bool two = false;
    for (size_t i = 0; cab_ && i < cab_->names().size(); ++i) {
        const std::string& n = cab_->names()[i];
        if (folders_) {
            if (n == rel || n.ends_with("/" + rel)) return cab_->read(i);
        } else if (plainName(n) == base) {
            std::optional<std::vector<uint8_t>> d = cab_->read(i);
            if (!d) return std::nullopt;
            if (std::find(accept.begin(), accept.end(), hotd::crc32(d->data(), d->size())) != accept.end()) return d;
            two = two || (found && *found != *d);
            found = std::move(d);
        }
    }
    if (two) return std::nullopt;
    if (found) return found;
    const auto it = files_.find(rel);
    if (it == files_.end() || it->second.size > kBiggestCabFile) return std::nullopt;
    std::vector<uint8_t> out(it->second.size);
    if (!volume_->read(it->second, 0, out.data(), out.size())) return std::nullopt;
    return out;
}

} // namespace hotd::hotd2
