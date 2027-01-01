// modsfolder (2026-12-19): the mod file the game loaded last, for the crash report (util/crash_log.h). Its own file: the engine
// library (assets/mod_log.cpp) sets it and the viewer links the engine without the crash handler.
#include "util/crash_log.h"

#include <cstdio>
#include <mutex>

namespace hotd::util {

namespace {
struct Asset {
    char mod[96] = {}, file[300] = {};
    bool loading = false;
};
Asset gLast;                 // the last one any thread loaded
std::mutex gLastMu;
thread_local Asset tAsset;   // this thread's: files load on several threads, and the crash report is written on the one that crashed
} // namespace

void setCrashAsset(const char* mod, const char* file, bool loading)
{
    std::snprintf(tAsset.mod, sizeof tAsset.mod, "%s", mod ? mod : "");
    std::snprintf(tAsset.file, sizeof tAsset.file, "%s", file ? file : "");
    tAsset.loading = loading;
    std::lock_guard<std::mutex> lk(gLastMu);
    gLast = tAsset;
}

std::string crashAssetNote()
{
    const Asset& a = tAsset.loading ? tAsset : gLast;   // (no lock: a crash may have come inside it)
    if (!a.mod[0]) return {};
    return std::string(tAsset.loading ? "A mod file was being loaded: " : "The last mod file the game loaded: ") + a.file +
           "\nMod: " + a.mod + "\nTry turning off the mod \"" + a.mod +
           "\" in Options > Mods (mods.log in the settings folder lists what it changes and its problems).\n";
}

} // namespace hotd::util
