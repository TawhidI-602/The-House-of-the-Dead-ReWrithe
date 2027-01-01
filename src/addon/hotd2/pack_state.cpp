// HOTD2 add-on: the pack's stamp (pack_state.h). Our own code.
#include "addon/hotd2/pack_state.h"

#include "addon/hotd2/pack_build.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace hotd::hotd2 {

namespace {

namespace fs = std::filesystem;

fs::path path(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }

} // namespace

PackStamp readStamp(const std::string& packDir)
{
    PackStamp s;
    std::ifstream in(path(packDir) / "pack.ini", std::ios::binary);
    for (std::string l; std::getline(in, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        auto value = [&](const char* key, std::string& out) {
            const std::string pre = std::string("; hotd2addon.") + key + " = ";
            if (l.rfind(pre, 0) != 0) return false;
            out = l.substr(pre.size());
            return true;
        };
        std::string v;
        if (value("importer", v)) s.importer = std::atoi(v.c_str());
        else if (value("dump", v)) s.dump = v;
        else if (value("hotd1", v)) s.hotd1 = v == "yes";
        else if (value("pc", v)) s.pc = v == "yes";
    }
    return s;
}

bool packOlder(const std::string& packDir, int current)
{
    const int made = readStamp(packDir).importer;
    return made > 0 && made < current;
}

bool packOlder(const std::string& packDir) { return packOlder(packDir, kImporterVersion); }

PackState packState(const std::string& packsDir)
{
    std::error_code ec;
    const fs::path dir = path(packsDir) / kPackFolder;
    if (!fs::exists(dir, ec)) return PackState::None;
    const std::u8string u = dir.u8string();
    const PackStamp s = readStamp(std::string(u.begin(), u.end()));
    if (s.importer <= 0) return PackState::Foreign;
    return packOlder(std::string(u.begin(), u.end())) ? PackState::Outdated : PackState::Current;
}

bool removePack(const std::string& packsDir, std::string& err)
{
    const PackState state = packState(packsDir);
    if (state == PackState::None) return true;
    if (state == PackState::Foreign) {
        err = "This pack was not made by the setup: it is left as it is.";
        return false;
    }
    // (a link in the pack's place is not followed: remove_all deletes the link only)
    std::error_code ec;
    fs::remove_all(path(packsDir) / kPackFolder, ec);
    if (ec) {
        err = "Cannot remove the pack: " + ec.message();
        return false;
    }
    return true;
}

} // namespace hotd::hotd2
