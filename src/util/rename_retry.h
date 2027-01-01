// A rename that waits for whoever has the file open for a moment. Windows' virus check and search index open files just
// written; a folder with such a file in it cannot be renamed until they are done ("Access is denied"), usually well
// under a second.
#pragma once

#include <chrono>
#include <filesystem>
#include <system_error>
#include <thread>

namespace hotd::util {

inline bool heldByAnother(const std::error_code& ec)
{
#ifdef _WIN32
    return ec.category() == std::system_category() && (ec.value() == 5 || ec.value() == 32 || ec.value() == 33);   // access denied, sharing / lock violation
#else
    (void)ec;
    return false;   // (an open file does not hold a rename there)
#endif
}

// as std::filesystem::rename, but tried again for up to `patience` while another program holds the file
inline void renameRetry(const std::filesystem::path& from, const std::filesystem::path& to, std::error_code& ec,
                        std::chrono::milliseconds patience = std::chrono::seconds(15))
{
    const auto end = std::chrono::steady_clock::now() + patience;
    for (;;) {
        ec.clear();
        std::filesystem::rename(from, to, ec);
        if (!ec || !heldByAnother(ec) || std::chrono::steady_clock::now() >= end)
            return;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
}

} // namespace hotd::util
