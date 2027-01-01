// The second form a release of HOTD2's PC version may keep a file in (addon/hotd2/pc_source.h): made-up contents only.
#include "check.h"

#include "addon/hotd2/pc_source.h"
#include "assets/archive.h"

#include <algorithm>
#include <filesystem>
#include <fstream>

using namespace hotd::hotd2;
namespace fs = std::filesystem;

namespace {

using Bytes = std::vector<uint8_t>;

void put(const fs::path& p, const Bytes& d)
{
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size()));
}
std::string text(const fs::path& p)
{
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}
Bytes some(size_t n, int seed)
{
    Bytes b(n);
    for (size_t i = 0; i < n; ++i) b[i] = uint8_t((i * 37 + size_t(seed)) % 251);
    return b;
}

} // namespace

TEST(hotd2, pc_version_in_another_releases_form)
{
    const fs::path d(hotd::test::tempDir("h2form"));
    fs::remove_all(d);
    const Bytes wide = some(64, 6), narrow = some(16, 7);
    Bytes palette(32);
    for (size_t i = 0; i < palette.size(); ++i) palette[i] = uint8_t(i * 3 + 1);   // (not a stretch of some())
    Bytes program = some(400, 9);
    std::copy(palette.begin(), palette.end(), program.begin() + 122);
    const auto crc = [](const Bytes& b) { return hotd::crc32(b.data(), b.size()); };
    CHECK(findWindow(program, palette.size(), crc(palette)) == std::optional<size_t>(122));
    CHECK(!findWindow(palette, program.size(), crc(program)));
    const std::vector<PcNeed> needs{{"tex/a.bin", crc(wide), 0, 0,
                                     {{"tex/a.bin", crc(narrow), 0}, {"Hod2.exe", crc(palette), 0, 32}}}};
    auto report = [&](const char* name, const Bytes& a, const Bytes& exe) {
        put(d / name / "Hod2.exe", exe);
        put(d / name / "tex/a.bin", a);
        PcSource pc;
        std::string err;
        CHECK(pc.open(text(d / name), err));
        return checkPc(pc, needs);
    };
    CHECK(report("wide", wide, {1}).ok());                // the first form asks nothing of the program
    CHECK(report("narrow", narrow, program).ok());        // the second wherever the program holds the table
    const PcCheck noTable = report("patched", narrow, some(400, 9));
    CHECK(noTable.changed == std::vector<std::string>({"Hod2.exe"}) && noTable.missing.empty());
    const PcCheck neither = report("neither", program, program);
    CHECK(neither.changed == std::vector<std::string>({"tex/a.bin"}));
}
