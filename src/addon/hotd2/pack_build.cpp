// HOTD2 add-on: building the whole pack (pack_build.h). Our own code.
#include "addon/hotd2/pack_build.h"

#include "addon/hotd2/member_file.h"
#include "addon/hotd2/pack_ini.h"
#include "addon/hotd2/pack_state.h"
#include "util/rename_retry.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <set>

namespace hotd::hotd2 {

namespace {

namespace fs = std::filesystem;

struct Member {
    const char* name;
    const char* category;
    bool needsHotd1;
    const char* needsPc;   // null: built from the cartridge; else why it is left out without the PC version
    int weight;            // its share of the progress bar: about its build time in tenths of a second (2026-12-25)
};
constexpr const char* kRecapBody = "The HOTD1 recap's bodies are only in the PC version.";
constexpr Member kMembers[] = {
    {"name-entry-hotd2", "models", false, nullptr, 7},
    {"ranking-hud-hotd2", "hud", false, nullptr, 1},
    {"items-hotd2", "models", false, nullptr, 1},
    {"shot-hits-hotd2", "models", false, nullptr, 1},
    {"blood-spray-hotd2", "models", false, nullptr, 2},
    {"gun-flash-hotd2", "models", false, nullptr, 2},
    {"blood-pool-hotd2", "models", false, nullptr, 2},
    {"subtitle-font-hotd2", "textures", false, nullptr, 1},
    {"characters-hotd2", "models", false, nullptr, 27},
    {"creatures-hotd2", "models", true, nullptr, 6},
    {"slugs-hotd2", "models", true, nullptr, 6},
    {"magician-hotd2", "models", false, nullptr, 23},
    {"samson-strength", "models", false, nullptr, 1},
    {"zombies-hotd2", "models", false, nullptr, 35},
    {"hostages-hotd2", "models", false, nullptr, 4},
    {"curien-goldman", "models", false, nullptr, 1},
    {"curien-goldman-zombie", "models", false, nullptr, 1},
    {"sophie-amy", "models", false, nullptr, 1},
    {"corpses-hotd2", "models", true, nullptr, 4},
    {"gun-model-hotd2", "models", true, nullptr, 1},
    {"car-hotd2", "models", true, nullptr, 2},
    {"crosshairs-hotd2", "hud", false, nullptr, 1},
    {"hud-hotd2", "hud", false, nullptr, 9},
    {"game-over-hotd2", "hud", false, nullptr, 1},
    {"title-hotd2", "hud", false, nullptr, 4},
    {"cards-hotd2", "textures", false, nullptr, 12},
    {"gun-hotd2", "sounds", false, nullptr, 1},
    {"creature-voices-hotd2", "sounds", false, nullptr, 1},
    {"civ-voices-hotd2", "sounds", false, nullptr, 1},
    {"system-sounds-hotd2", "sounds", false, nullptr, 1},
    {"music-hotd2", "music", false, nullptr, 440},
    {"hotd1-recap", "maps", false, "The HOTD1 recap scene is only in the PC version.", 20},
    {"magician-recap", "models", true, kRecapBody, 90},
    {"hangedman-recap", "models", true, kRecapBody, 60},
    {"hermit-recap", "models", true, kRecapBody, 50},
    {"curien-recap", "models", false, "The recap's Dr. Curien is only in the PC version.", 1},
    {"samson-recap", "models", true, "The recap's chainsaw zombie is only in the PC version (the arcade's is a different model).", 4},
};

std::string utf8(const fs::path& p) { return utf8Path(p); }

// the row a member belongs to: its pack category (the recap's parts are a row of their own)
PackRow rowOf(const Member& m)
{
    if (m.needsPc) return PackRow::Recap;
    const std::string c = m.category;
    return c == "models" ? PackRow::Models : c == "sounds" ? PackRow::Sounds : c == "music" ? PackRow::Music : PackRow::Hud;
}

} // namespace

std::vector<PackPart> packParts()
{
    std::vector<PackPart> out;
    for (const Member& m : kMembers) out.push_back({m.name, rowOf(m), !m.needsPc, m.needsHotd1});
    return out;
}

std::string dumpFingerprint(const Cart& cart)
{
    char s[64];
    std::string out;
    if (const ProgramSpec* p = cart.program()) {
        std::snprintf(s, sizeof s, "%s %08x", p->id, unsigned(p->crc));
        out = s;
    }
    for (const ChipSpec& c : cart.layout().data) {
        std::snprintf(s, sizeof s, " %08x", unsigned(c.crc));
        out += s;
    }
    return out;
}

BuildResult buildPack(const Cart& cart, const std::string& packsDir, Hotd1Data* hotd1, const Progress& progress,
                      PackResult& result, std::string& err, uint64_t freeBytes, const std::string& keepForeignIn, const PcSource* pc)
{
    result = {};
    err.clear();
    if (!cart.ready()) {
        err = "The HOTD2 files have not passed the check.";
        return BuildResult::Failed;
    }
    const fs::path packs(std::u8string(packsDir.begin(), packsDir.end()));
    const fs::path dst = packs / kPackFolder, tmp = packs / (std::string(kPackFolder) + ".new"),
                   old = packs / (std::string(kPackFolder) + ".old");
    std::error_code ec;
    fs::create_directories(packs, ec);
    if (ec) {
        err = "Cannot make " + utf8(packs) + ": " + ec.message();
        return BuildResult::Failed;
    }
    if (!fs::exists(dst, ec) && fs::exists(old, ec)) util::renameRetry(old, dst, ec);   // (a swap that was killed half way)
    fs::remove_all(tmp, ec);
    fs::remove_all(old, ec);
    const bool foreign = packState(packsDir) == PackState::Foreign;
    if (foreign && keepForeignIn.empty()) {
        err = utf8(dst) + " was not made by the setup: it is left as it is.";
        return BuildResult::Failed;
    }
    uint64_t free = freeBytes;
    if (!free) {
        const fs::space_info space = fs::space(packs, ec);
        free = ec ? kPackSpaceNeeded : uint64_t(space.available);
    }
    if (free < kPackSpaceNeeded) {
        err = "Not enough disk space: " + std::to_string(kPackSpaceNeeded >> 20) + " MB needed, " + std::to_string(free >> 20) +
              " MB free.";
        return BuildResult::Failed;
    }

    int total = 0, done = 0;
    for (const Member& m : kMembers) total += (!m.needsPc || pc) && (hotd1 || !m.needsHotd1) ? m.weight : 0;
    std::set<std::string> built;
    BuildResult r = BuildResult::Ok;
    try {
        for (const Member& m : kMembers) {
            PackItem item{m.name, m.category, false, {}, {}, 0};
            if (m.needsPc && !pc) {
                item.why = m.needsPc;
            } else if (m.needsHotd1 && !hotd1) {
                item.why = "It is fitted to HOTD1's models, and HOTD1's files were not given.";
            } else {
                const auto start = std::chrono::steady_clock::now();
                const std::string name = m.name;
                int reached = done;   // (the bar moves with the member's own steps, and never back)
                const Progress inner = [&](int i, int n, const std::string& step) {
                    if (n > 0) reached = std::max(reached, done + m.weight * std::clamp(i, 0, n) / n);
                    return !progress || progress(reached, total, name + ": " + step);
                };
                if (progress && !progress(done, total, name)) {
                    r = BuildResult::Cancelled;
                    break;
                }
                r = buildMember(cart, name, utf8(tmp / m.category), inner, err, &item.notes, hotd1, pc);
                if (r != BuildResult::Ok) {
                    if (r == BuildResult::Failed) err = name + ": " + err;
                    break;
                }
                item.built = true;
                item.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
                built.insert(name);
                done += m.weight;
            }
            result.items.push_back(std::move(item));
        }
        if (r == BuildResult::Ok) {
            // the stamp: comment lines of pack.ini (the engine takes no other file at a pack's top)
            const std::string stamp = "; hotd2addon.importer = " + std::to_string(kImporterVersion) + "\n; hotd2addon.dump = " +
                                      dumpFingerprint(cart) + "\n; hotd2addon.hotd1 = " + (hotd1 ? "yes" : "no") + "\n" +
                                      (pc ? "; hotd2addon.pc = yes\n" : "");
            if (!writeText(tmp / "pack.ini", stamp + packIni(built), err)) r = BuildResult::Failed;
        }
        if (r == BuildResult::Ok && progress && !progress(total, total, "putting the pack in place")) r = BuildResult::Cancelled;
        if (r == BuildResult::Ok) {
            // where the pack in the way goes: ours aside (deleted after), another one kept for good
            fs::path aside = old;
            if (foreign) {
                const fs::path keep(std::u8string(keepForeignIn.begin(), keepForeignIn.end()));
                fs::create_directories(keep, ec);
                aside = keep / kPackFolder;
                for (int i = 2; fs::exists(aside, ec); ++i) aside = keep / (std::string(kPackFolder) + "-" + std::to_string(i));
                ec.clear();
            }
            if (fs::exists(dst, ec)) util::renameRetry(dst, aside, ec);
            if (!ec) util::renameRetry(tmp, dst, ec);
            if (ec) {
                err = "Cannot put the pack in place: " + ec.message();
                r = BuildResult::Failed;
                if (!fs::exists(dst, ec)) util::renameRetry(aside, dst, ec);
            } else {
                fs::remove_all(old, ec);
                result.dir = utf8(dst);
            }
        }
    } catch (const std::exception& e) {
        err = e.what();
        r = BuildResult::Failed;
    }
    if (r != BuildResult::Ok) fs::remove_all(tmp, ec);
    return r;
}

} // namespace hotd::hotd2
