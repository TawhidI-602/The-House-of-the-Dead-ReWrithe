// util/rename_retry.h: a folder whose file another program still has open is renamed once that program lets go
#include "check.h"

#include "util/rename_retry.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace {
fs::path fresh(const char* name)
{
    const fs::path d = fs::temp_directory_path() / "hotd_rename_retry" / name;
    std::error_code ec;
    fs::remove_all(d, ec);
    fs::create_directories(d / "a");
    std::ofstream(d / "a" / "file.txt") << "x";
    return d;
}
} // namespace

TEST(rename_retry, a_free_folder_at_once_and_a_missing_one_not_at_all)
{
    const fs::path d = fresh("free");
    std::error_code ec;
    hotd::util::renameRetry(d / "a", d / "b", ec);
    CHECK(!ec && fs::exists(d / "b" / "file.txt"));
    const auto t = std::chrono::steady_clock::now();
    hotd::util::renameRetry(d / "none", d / "c", ec);
    CHECK(ec && std::chrono::steady_clock::now() - t < 1s);   // (no wait for what waiting cannot mend)
}

#ifdef _WIN32
TEST(rename_retry, a_held_file_is_waited_for)
{
    const fs::path d = fresh("held");
    const HANDLE h = CreateFileW((d / "a" / "file.txt").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(h != INVALID_HANDLE_VALUE);
    std::error_code ec;
    hotd::util::renameRetry(d / "a", d / "b", ec, 100ms);
    CHECK(hotd::util::heldByAnother(ec));   // (held all the time: the error, as before)
    std::thread other([h] { std::this_thread::sleep_for(400ms); CloseHandle(h); });
    hotd::util::renameRetry(d / "a", d / "b", ec, 10s);
    other.join();
    CHECK(!ec && fs::exists(d / "b" / "file.txt"));
}
#endif
