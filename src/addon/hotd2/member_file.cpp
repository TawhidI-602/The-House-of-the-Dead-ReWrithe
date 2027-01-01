// HOTD2 add-on: a member's files (member_file.h).
#include "addon/hotd2/member_file.h"

#include "addon/hotd2/png_pack.h"
#include "util/file64.h"

#include <cstdio>

namespace hotd::hotd2 {

bool writeBytes(const std::filesystem::path& path, const void* data, size_t n, std::string& err)
{
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::FILE* f = hotd::fopenLong(utf8Path(path), "wb");
    const bool ok = f && std::fwrite(data, 1, n, f) == n;
    if (!f || std::fclose(f) != 0 || !ok) {
        err = "cannot write " + utf8Path(path);
        return false;
    }
    return true;
}

std::string utf8Path(const std::filesystem::path& p)
{
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}

bool writeText(const std::filesystem::path& path, const std::string& text, std::string& err)
{
    std::string out;
    for (char c : text) {
        if (c == '\n') out += '\r';
        out += c;
    }
    return writeBytes(path, out.data(), out.size(), err);
}

bool writeWave(const std::filesystem::path& path, const std::vector<int16_t>& pcm, int rate, std::string& err)
{
    std::string out;
    auto le = [&](uint32_t v, int n) {
        for (int i = 0; i < n; ++i) out += char(v >> (8 * i) & 0xFF);
    };
    const uint32_t bytes = uint32_t(pcm.size() * 2);
    out += "RIFF", le(36 + bytes, 4), out += "WAVEfmt ", le(16, 4);
    le(1, 2), le(1, 2), le(uint32_t(rate), 4), le(uint32_t(rate) * 2, 4), le(2, 2), le(16, 2), out += "data", le(bytes, 4);
    for (int16_t v : pcm) le(uint16_t(v), 2);
    return writeBytes(path, out.data(), out.size(), err);
}

bool writePng(const std::filesystem::path& path, const Image& img, std::string& err)
{
    const std::vector<uint8_t> png = encodePng(img.w, img.h, img.rgba);
    return writeBytes(path, png.data(), png.size(), err);
}

} // namespace hotd::hotd2
