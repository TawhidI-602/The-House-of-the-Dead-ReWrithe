// The HOTD2 add-on's setup side (src/addon/hotd2/source_probe, pack_state, pack_job) on made-up data only.
#include "check.h"

#include "addon/hotd2/pack_job.h"
#include "assets/archive.h"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>

using namespace hotd::hotd2;
namespace fs = std::filesystem;

namespace {

std::vector<uint8_t> zipOf(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files)
{
    std::vector<uint8_t> z, dir;
    auto le = [](std::vector<uint8_t>& o, uint32_t v, int n) {
        for (int i = 0; i < n; ++i) o.push_back(uint8_t(v >> (8 * i)));
    };
    for (const auto& [name, data] : files) {
        const uint32_t at = uint32_t(z.size()), crc = hotd::crc32(data.data(), data.size()), n = uint32_t(data.size());
        le(z, 0x04034b50, 4), le(z, 20, 2), le(z, 0, 2), le(z, 0, 2), le(z, 0, 4), le(z, crc, 4), le(z, n, 4), le(z, n, 4);
        le(z, uint32_t(name.size()), 2), le(z, 0, 2);
        z.insert(z.end(), name.begin(), name.end());
        z.insert(z.end(), data.begin(), data.end());
        le(dir, 0x02014b50, 4), le(dir, 20, 2), le(dir, 20, 2), le(dir, 0, 2), le(dir, 0, 2), le(dir, 0, 4), le(dir, crc, 4);
        le(dir, n, 4), le(dir, n, 4), le(dir, uint32_t(name.size()), 2), le(dir, 0, 2), le(dir, 0, 2), le(dir, 0, 2);
        le(dir, 0, 2), le(dir, 0, 4), le(dir, at, 4);
        dir.insert(dir.end(), name.begin(), name.end());
    }
    const uint32_t dirAt = uint32_t(z.size());
    z.insert(z.end(), dir.begin(), dir.end());
    le(z, 0x06054b50, 4), le(z, 0, 4), le(z, uint32_t(files.size()), 2), le(z, uint32_t(files.size()), 2);
    le(z, uint32_t(dir.size()), 4), le(z, dirAt, 4), le(z, 0, 2);
    return z;
}

void write(const fs::path& p, const std::vector<uint8_t>& d)
{
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size()));
}
void writeStr(const fs::path& p, const std::string& s) { write(p, std::vector<uint8_t>(s.begin(), s.end())); }

// a made-up cartridge: one program chip, two data chips, a second (unsupported) program, a first-game chip
struct Made {
    std::vector<uint8_t> prog = std::vector<uint8_t>(0x1000, 1), chip1 = std::vector<uint8_t>(0x2000, 2),
                         chip2 = std::vector<uint8_t>(0x2000, 4), japan = std::vector<uint8_t>(0x1000, 5),
                         hotd1 = std::vector<uint8_t>(0x800, 6);
    CartLayout l;
    Made()
    {
        l.programSize = 0x1000, l.chipSize = 0x2000, l.imageSize = 0x6000, l.programBase = 0x0C020000;
        l.data = {{"mpr-a.ic1", 1, hotd::crc32(chip1.data(), chip1.size())}, {"mpr-b.ic2", 2, hotd::crc32(chip2.data(), chip2.size())}};
        l.programs = {{CartSet::Hotd2, "hotd2", "epr-test.ic22", hotd::crc32(prog.data(), prog.size()), true, {}},
                      {CartSet::Hotd2p, "hotd2p", "epr-jp.ic22", hotd::crc32(japan.data(), japan.size()), false, {}}};
        l.hotd1 = {hotd::crc32(hotd1.data(), hotd1.size())};
    }
    SourceReport probe(const fs::path& p)
    {
        Cart c(l);
        const std::u8string u = p.u8string();
        return probeSource(std::string(u.begin(), u.end()), c);
    }
};

fs::path dir(const char* name)
{
    const fs::path d(hotd::test::tempDir(name));
    fs::remove_all(d);
    fs::create_directories(d);
    return d;
}
std::string str(const fs::path& p)
{
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}

} // namespace

TEST(hotd2, probe_says_what_was_given)
{
    Made m;
    const fs::path d = dir("h2probe");
    const std::vector<uint8_t> whole = zipOf({{"epr-test.ic22", m.prog}, {"mpr-a.ic1", m.chip1}, {"mpr-b.ic2", m.chip2}});
    write(d / "whole.zip", whole);
    CHECK(m.probe(d / "whole.zip").problem == SourceProblem::None);
    write(d / "folder/any name.bin", m.prog), write(d / "folder/x.bin", m.chip1), write(d / "folder/y.bin", m.chip2);
    CHECK(m.probe(d / "folder").problem == SourceProblem::None);
    CHECK(m.probe(d / "nothing.zip").problem == SourceProblem::NotFound);
    write(d / "first.zip", zipOf({{"epr-19696.15", m.hotd1}}));
    CHECK(m.probe(d / "first.zip").problem == SourceProblem::Hotd1);
    write(d / "pc/Hod2.exe", {1, 2, 3});
    CHECK(m.probe(d / "pc").problem == SourceProblem::PcVersion);
    write(d / "pc.zip", zipOf({{"game/Hod2.exe", {1, 2, 3}}}));
    CHECK(m.probe(d / "pc.zip").problem == SourceProblem::PcVersion);
    write(d / "nested.zip", zipOf({{"hotd2.zip", whole}}));
    CHECK(m.probe(d / "nested.zip").problem == SourceProblem::ZipInZip);
    write(d / "cut.zip", std::vector<uint8_t>(whole.begin(), whole.begin() + long(whole.size() / 2)));
    CHECK(m.probe(d / "cut.zip").problem == SourceProblem::DamagedZip);
    std::vector<uint8_t> bad = m.chip2;
    bad[5] ^= 1;
    write(d / "damaged.zip", zipOf({{"epr-test.ic22", m.prog}, {"mpr-a.ic1", m.chip1}, {"mpr-b.ic2", bad}}));
    SourceReport r = m.probe(d / "damaged.zip");
    CHECK(r.problem == SourceProblem::Damaged);
    CHECK_EQ(r.count, 1);
    write(d / "short/a.zip", zipOf({{"epr-test.ic22", m.prog}, {"mpr-a.ic1", m.chip1}}));
    r = m.probe(d / "short/a.zip");
    CHECK(r.problem == SourceProblem::Missing);
    CHECK_EQ(r.count, 1);
    CHECK(r.files.size() == 1 && r.files[0] == "mpr-b.ic2");
    write(d / "jp/jp.zip", zipOf({{"epr-jp.ic22", m.japan}, {"mpr-a.ic1", m.chip1}, {"mpr-b.ic2", m.chip2}}));
    r = m.probe(d / "jp/jp.zip");
    CHECK(r.problem == SourceProblem::OtherSet);
    CHECK_EQ(r.set, std::string("hotd2p"));
    writeStr(d / "readme.txt", "hello");
    CHECK(m.probe(d / "readme.txt").problem == SourceProblem::NotHotd2);
    // a program-only zip with the parent's zip beside it
    write(d / "split/clone.zip", zipOf({{"epr-test.ic22", m.prog}}));
    write(d / "split/hotd2.zip", zipOf({{"mpr-a.ic1", m.chip1}, {"mpr-b.ic2", m.chip2}}));
    CHECK(m.probe(d / "split/clone.zip").problem == SourceProblem::None);
    CHECK(!hotd2Beside(str(d / "split/hotd.zip")).empty());
    CHECK(hotd2Beside(str(d / "jp/hotd.zip")).empty());
}

TEST(hotd2, pack_stamp_and_remove)
{
    const fs::path d = dir("h2stamp"), pack = d / "packs" / kPackFolder;
    const std::string packs = str(d / "packs");
    std::string err;
    CHECK(packState(packs) == PackState::None);
    CHECK(removePack(packs, err));
    writeStr(pack / "pack.ini", "[pack]\nname = mine\n");
    CHECK(packState(packs) == PackState::Foreign);
    CHECK(!removePack(packs, err));
    CHECK(fs::exists(pack / "pack.ini"));
    writeStr(pack / "pack.ini", "; hotd2addon.importer = " + std::to_string(kImporterVersion) + "\r\n; hotd2addon.dump = abc\r\n; hotd2addon.hotd1 = yes\r\n[pack]\n");
    CHECK(packState(packs) == PackState::Current);
    CHECK_EQ(readStamp(str(pack)).dump, std::string("abc"));
    CHECK(readStamp(str(pack)).hotd1);
    writeStr(pack / "pack.ini", "; hotd2addon.importer = " + std::to_string(kImporterVersion + 1) + "\n");
    CHECK(packState(packs) == PackState::Current);   // (a newer setup's: left alone)
    err.clear();
    CHECK(removePack(packs, err));
    CHECK(!fs::exists(pack));
}

// The state machine with a made-up build that stages a folder like buildPack and swaps it in.
TEST(hotd2, pack_job_states_cancel_and_failure)
{
    const fs::path d = dir("h2job");
    std::atomic<int> at{-1}, fail{0};
    PackJob::Setup s;
    s.packsDir = str(d / "packs");
    s.logFile = str(d / "log.txt");
    s.check = [](const std::string& p, Cart&) {
        SourceReport r;
        r.problem = p == "good" ? SourceProblem::None : SourceProblem::NotHotd2;
        return r;
    };
    s.build = [&](const Cart&, Hotd1Data*, const Progress& progress, PackResult& result, std::string& err) {
        const fs::path tmp = d / "packs/staging", dst = d / "packs" / kPackFolder;
        fs::create_directories(tmp);
        for (int i = 0; i < 4; ++i) {
            bool go = progress(i, 4, "member " + std::to_string(i));
            if (go && i == at) {   // held at this step for the test to cancel, asked again after
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                go = progress(i, 4, "member " + std::to_string(i));
            }
            if (!go) {
                fs::remove_all(tmp);
                return BuildResult::Cancelled;
            }
        }
        if (fail) {
            fs::remove_all(tmp);
            err = "Not enough disk space";
            return BuildResult::Failed;
        }
        writeStr(tmp / "pack.ini", "; hotd2addon.importer = " + std::to_string(kImporterVersion) + "\n");
        fs::remove_all(dst);
        fs::rename(tmp, dst);
        result.dir = str(dst);
        return BuildResult::Ok;
    };
    PackJob job(s);
    CHECK(job.phase() == JobPhase::Empty);
    CHECK(!job.start());
    job.choose("bad");
    job.wait();
    CHECK(job.phase() == JobPhase::Unusable);
    CHECK(!job.start());
    job.choose("good");
    job.wait();
    CHECK(job.phase() == JobPhase::Ready);
    // cancel while at each step: nothing left
    for (int step = 0; step < 4; ++step) {
        at = step;
        CHECK(job.start());
        while (job.phase() == JobPhase::Building && job.step() != "member " + std::to_string(step))
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        CHECK(!job.choose("good"));   // (refused while building)
        CHECK(!job.start());
        CHECK(!job.remove());
        job.cancel();
        job.wait();
        CHECK(job.phase() == JobPhase::Cancelled);
        CHECK(!fs::exists(d / "packs/staging"));
        CHECK(job.pack() == PackState::None);
        job.remove();
    }
    at = -1;
    fail = 1;
    CHECK(job.start());
    job.wait();
    CHECK(job.phase() == JobPhase::Failed);
    CHECK_EQ(job.error(), std::string("Not enough disk space"));
    CHECK(job.pack() == PackState::None);
    fail = 0;
    CHECK(job.start());   // try again
    job.wait();
    CHECK(job.phase() == JobPhase::Built);
    CHECK(job.pack() == PackState::Current);
    CHECK_EQ(job.fraction(), 0.75f);
    CHECK(job.start());   // a second build over the first
    job.wait();
    CHECK(job.phase() == JobPhase::Built);
    CHECK(job.remove());
    CHECK(job.pack() == PackState::None);
    CHECK(job.phase() == JobPhase::Ready);
    CHECK(fs::file_size(d / "log.txt") > 0);
}

TEST(hotd2, older_addon_is_told)
{
    const fs::path d = dir("h2older");
    writeStr(d / "pack.ini", "; hotd2addon.importer = 1\n[pack]\n");
    CHECK(packOlder(str(d), 2));
    CHECK(!packOlder(str(d), 1));
    CHECK(!packOlder(str(d)) || kImporterVersion > 1);
    writeStr(d / "pack.ini", "[pack]\nname = mine\n");   // (not the importer's: never told to rebuild)
    CHECK(!packOlder(str(d), 2));
}

TEST(hotd2, probe_names_an_archive_it_cannot_open)
{
    const fs::path d(hotd::test::tempDir("h2_7z"));
    for (const char* name : {"dump.7z", "DUMP.RAR"}) {
        writeStr(d / name, "made up");
        Cart cart;
        CHECK(probeSource((d / name).string(), cart).problem == SourceProblem::Archive);
    }
    writeStr(d / "dump.zip", "made up");
    Cart cart;
    CHECK(probeSource((d / "dump.zip").string(), cart).problem != SourceProblem::Archive);
}
