// Writing what the player keeps (settings, score tables, unlocks, characters): to "<file>.new" first and then put in
// place, so a full disk never leaves half a file or an emptied table. A write that fails is noted: hotd.log names the file
// and the reason (once a file), and the game shows one short notice a session (saveFailed(), main.cpp).
#pragma once

#include <SDL3/SDL_log.h>

#include <cerrno>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <system_error>
#include <thread>

namespace hotd::util {

inline bool gSaveFailed = false;
inline bool saveFailed() { return gSaveFailed; }

inline void noteSaveFailed(const std::string& file, const std::string& why)
{
    gSaveFailed = true;
    static std::set<std::string> told;
    if (told.insert(file).second)
        SDL_Log("not saved: %s (%s)", file.c_str(), why.c_str());
}

inline bool writeSaveFile(const std::string& file, const std::string& data, bool binary = false)
{
    const std::string tmp = file + ".new";
    std::error_code ec;
    errno = 0;
    std::ofstream f(tmp, binary ? std::ios::binary | std::ios::trunc : std::ios::out | std::ios::trunc);
    f.write(data.data(), std::streamsize(data.size()));
    f.close();   // (a full disk shows only here)
    if (!f) {
        const std::string why = errno ? std::strerror(errno) : "cannot write";
        std::filesystem::remove(tmp, ec);
        noteSaveFailed(file, why);
        return false;
    }
    for (int i = 0; i < 5; ++i) {   // (a virus scanner or a sync program may hold the old file for a moment)
        std::filesystem::rename(tmp, file, ec);
        if (!ec) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    if (ec) {
        const std::string why = ec.message();
        std::filesystem::remove(tmp, ec);
        noteSaveFailed(file, why);
        return false;
    }
    return true;
}

} // namespace hotd::util
