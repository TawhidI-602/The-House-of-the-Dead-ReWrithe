// setupwindow: every page of the setup window, in every language, at window sizes from 960 x 600 to 4K and a tall one
// (game/launcher.h layout()): nothing outside the window or over something else, the clickable places where they are
// drawn, the text not under 7.4 pixels; and the sizes the window opens at (game/setup_window.h). No window, no game data.
#include "check.h"

#include "game/lang.h"
#include "game/launcher.h"
#include "game/setup_window.h"

#include <algorithm>
#include <set>

using namespace hotd;
using game::Launcher;
using Box = Launcher::LayoutBox;

namespace {

struct Size { int w, h; };
const Size kSizes[] = {{960, 600}, {960, 720}, {1280, 720}, {1366, 768}, {1920, 1009}, {1920, 1080},
                       {2560, 1440}, {3840, 2160}, {1080, 1920}};

struct Scene {
    const char* name;
    void (*setup)(Launcher&);
};

void zones(Launcher& m, int step, int stateA, const char* a, const char* a2, int stateP, const char* p, const char* p2)
{
    m.mode = Launcher::Mode::Setup;
    m.setPage(step);
    const std::string path = "C:/Users/Somebody With A Long Name/Downloads/The House of the Dead (1998) Music Fixed/game.zip";
    auto one = [&](int which, int state, const char* line, const char* more) {
        m.testZone(which, state ? path : std::string(), state, state ? lang::tr(line) : std::string(),
                   *more ? std::vector<std::string>{lang::tr(more)} : std::vector<std::string>{});
    };
    one(0, stateA, a, a2), one(1, stateP, p, p2), one(2, stateP, p, p2);
}

// the HOTD2 Add-on page in one of its states
void addon(Launcher& m, hotd2::JobPhase phase, hotd2::SourceProblem problem, hotd2::PackState pack, int question = 0, bool hotd1 = true,
           const char* beside = "", int pc = 0, bool pcInPack = false)   // pc: 1 complete, 2 changed, 3 missing, 4 a zipped CD image
{
    game::AddonPage::Shown s;
    s.phase = phase, s.pack = pack, s.hotd1 = hotd1, s.beside = beside;
    s.report.problem = problem;
    s.report.count = 3, s.report.files = {"mpr-21371.ic2", "mpr-21372.ic3", "mpr-21373.ic4", "mpr-21374.ic5"}, s.report.set = "hotd2p";
    if (phase != hotd2::JobPhase::Empty) s.source = "C:/Users/Somebody With A Long Name/Downloads/the house of the dead 2 arcade/hotd2.zip";
    s.step = "music-hotd2: a song with a long name", s.fraction = 0.46f;
    s.error = "Not enough disk space: 1200 MB needed, 312 MB free.";
    m.mode = Launcher::Mode::Repair, m.setPage(Launcher::kFiles);
    if (pc) s.pcSource = "D:/Games and Backups/THE HOUSE OF THE DEAD 2 (PC)";
    if (pc == 2) s.pc.changed = {"tex/scr_common.bin"};
    if (pc == 3) s.pc.missing = {"tex/scr_common.bin"};
    if (pc == 4) s.pcSource = "D:/Downloads/House of the Dead 2 (CD image).zip", s.pc.zippedImage = true, s.pc.missing = {"tex/scr_common.bin"};
    s.pcInPack = pcInPack;
    m.addon.testShow(s, question);
}

const Scene kScenes[] = {
    {"welcome", [](Launcher& m) { m.mode = Launcher::Mode::Setup; m.setPage(Launcher::kWelcome); }},
    {"files_empty", [](Launcher& m) { zones(m, Launcher::kFiles, 0, "", "", 0, "", ""); }},
    {"files_ok", [](Launcher& m) { zones(m, Launcher::kFiles, 2, "All 29 ROM files match (Revision A)", "", 2, "The 1998 PC game: all files match", ""); }},
    {"files_bad", [](Launcher& m) {
         zones(m, Launcher::kFiles, 4, "Not Revision A: MAME's \"hotd\" set is needed", "The original release (hotdo) and prototypes do not work.",
               4, "Only THOTD.EXE is here (a no-CD patch?)", "The whole PC game is needed: drop its folder, CD image or zip.");
     }},
    {"files_checking", [](Launcher& m) { zones(m, Launcher::kFiles, 1, "Checking ...", "", 1, "Checking ...", ""); }},
    {"files_repair", [](Launcher& m) { zones(m, Launcher::kFiles, 0, "", "", 0, "", ""); m.mode = Launcher::Mode::Repair; }},
    {"extras_empty", [](Launcher& m) { zones(m, Launcher::kExtras, 0, "", "", 0, "", ""); }},
    {"extras_full", [](Launcher& m) { zones(m, Launcher::kExtras, 0, "", "", 2, "The 1998 PC game: all files match", ""); }},
    {"options", [](Launcher& m) { m.mode = Launcher::Mode::Setup; m.setPage(Launcher::kOptions); }},
    {"install", [](Launcher& m) {
         m.mode = Launcher::Mode::Setup, m.setPage(Launcher::kInstall);
         m.cfg.arcade = m.cfg.pc = "C:/Users/Somebody With A Long Name/Downloads/The House of the Dead (1998) Music Fixed/game.zip";
         m.testInstallProgress(0, "");
         m.testInstallState(0, "");
     }},
    {"installing", [](Launcher& m) { m.mode = Launcher::Mode::Setup; m.setPage(Launcher::kInstall); m.testInstallProgress(0.46f, "Importing mpr-19715.17"); }},
    {"install_failed", [](Launcher& m) {
         m.mode = Launcher::Mode::Setup, m.setPage(Launcher::kInstall);
         m.testInstallState(3, "Not enough free space on that drive. Choose another folder or free some space, then try again.");
     }},
    {"done", [](Launcher& m) { m.mode = Launcher::Mode::Setup; m.testDone("C:/Users/Somebody/AppData/Local/Programs/HOTD ReWrithe"); }},
    {"imported", [](Launcher& m) { m.testDone("C:/Games/HOTD"); m.mode = Launcher::Mode::Repair; }},
    {"addon_empty", [](Launcher& m) { addon(m, hotd2::JobPhase::Empty, hotd2::SourceProblem::NotHotd2, hotd2::PackState::None); }},
    {"addon_beside", [](Launcher& m) {
         addon(m, hotd2::JobPhase::Empty, hotd2::SourceProblem::NotHotd2, hotd2::PackState::None, 0, true, "C:/Users/Somebody/Downloads/hotd2.zip");
     }},
    {"addon_built_no_hotd1", [](Launcher& m) { addon(m, hotd2::JobPhase::Built, hotd2::SourceProblem::None, hotd2::PackState::Current, 0, false); }},
    {"addon_outdated", [](Launcher& m) { addon(m, hotd2::JobPhase::Empty, hotd2::SourceProblem::NotHotd2, hotd2::PackState::Outdated); }},
    {"addon_foreign", [](Launcher& m) { addon(m, hotd2::JobPhase::Ready, hotd2::SourceProblem::None, hotd2::PackState::Foreign); }},
    {"addon_checking", [](Launcher& m) { addon(m, hotd2::JobPhase::Checking, hotd2::SourceProblem::None, hotd2::PackState::None); }},
    {"addon_ready", [](Launcher& m) { addon(m, hotd2::JobPhase::Ready, hotd2::SourceProblem::None, hotd2::PackState::None); }},
    {"addon_ready_no_hotd1", [](Launcher& m) { addon(m, hotd2::JobPhase::Ready, hotd2::SourceProblem::None, hotd2::PackState::Foreign, 0, false); }},
    {"addon_hotd1", [](Launcher& m) { addon(m, hotd2::JobPhase::Unusable, hotd2::SourceProblem::Hotd1, hotd2::PackState::None); }},
    {"addon_pc", [](Launcher& m) { addon(m, hotd2::JobPhase::Unusable, hotd2::SourceProblem::PcVersion, hotd2::PackState::None); }},
    {"addon_missing", [](Launcher& m) { addon(m, hotd2::JobPhase::Unusable, hotd2::SourceProblem::Missing, hotd2::PackState::None); }},
    {"addon_damaged", [](Launcher& m) { addon(m, hotd2::JobPhase::Unusable, hotd2::SourceProblem::Damaged, hotd2::PackState::None); }},
    {"addon_otherset", [](Launcher& m) { addon(m, hotd2::JobPhase::Unusable, hotd2::SourceProblem::OtherSet, hotd2::PackState::None); }},
    {"addon_zipinzip", [](Launcher& m) { addon(m, hotd2::JobPhase::Unusable, hotd2::SourceProblem::ZipInZip, hotd2::PackState::None); }},
    {"addon_building", [](Launcher& m) { addon(m, hotd2::JobPhase::Building, hotd2::SourceProblem::None, hotd2::PackState::None); }},
    {"addon_built", [](Launcher& m) { addon(m, hotd2::JobPhase::Built, hotd2::SourceProblem::None, hotd2::PackState::Current); }},
    {"addon_failed", [](Launcher& m) { addon(m, hotd2::JobPhase::Failed, hotd2::SourceProblem::None, hotd2::PackState::None); }},
    {"addon_cancelled", [](Launcher& m) { addon(m, hotd2::JobPhase::Cancelled, hotd2::SourceProblem::None, hotd2::PackState::Outdated); }},
    {"addon_ask_foreign", [](Launcher& m) { addon(m, hotd2::JobPhase::Ready, hotd2::SourceProblem::None, hotd2::PackState::Foreign, 1); }},
    {"addon_ask_remove", [](Launcher& m) { addon(m, hotd2::JobPhase::Ready, hotd2::SourceProblem::None, hotd2::PackState::Current, 2); }},
    {"addon_pc_ready", [](Launcher& m) { addon(m, hotd2::JobPhase::Ready, hotd2::SourceProblem::None, hotd2::PackState::None, 0, true, "", 1, false); }},
    {"addon_pc_changed", [](Launcher& m) { addon(m, hotd2::JobPhase::Ready, hotd2::SourceProblem::None, hotd2::PackState::None, 0, true, "", 2, false); }},
    {"addon_pc_missing", [](Launcher& m) { addon(m, hotd2::JobPhase::Ready, hotd2::SourceProblem::None, hotd2::PackState::None, 0, true, "", 3, false); }},
    {"addon_pc_zipped_image", [](Launcher& m) { addon(m, hotd2::JobPhase::Ready, hotd2::SourceProblem::None, hotd2::PackState::None, 0, true, "", 4, false); }},
    {"addon_pc_added", [](Launcher& m) { addon(m, hotd2::JobPhase::Ready, hotd2::SourceProblem::None, hotd2::PackState::Current, 0, true, "", 1, false); }},
    {"addon_pc_added_no_arcade", [](Launcher& m) { addon(m, hotd2::JobPhase::Empty, hotd2::SourceProblem::NotHotd2, hotd2::PackState::Current, 0, true, "", 1, false); }},
    {"addon_pc_built", [](Launcher& m) { addon(m, hotd2::JobPhase::Built, hotd2::SourceProblem::None, hotd2::PackState::Current, 0, true, "", 1, true); }},
    {"addon_entry", [](Launcher& m) { m.modsDir = "C:/Games/HOTD/mods"; zones(m, Launcher::kFiles, 0, "", "", 0, "", ""); m.mode = Launcher::Mode::Repair; }},
    {"update", [](Launcher& m) { m.testInstallState(0, ""); m.mode = Launcher::Mode::Update; }},
    {"whatsnew", [](Launcher& m) {
         m.mode = Launcher::Mode::WhatsNew;
         m.whatsNew = "## Changes\n";
         for (int i = 0; i < 30; ++i) m.whatsNew += "- A long line of the change list, long enough to wrap onto a second line of the text field, number " + std::to_string(i) + "\n";
     }},
};

bool inside(const Box& a, const Box& b) { return a.x0 >= b.x0 - 1 && a.y0 >= b.y0 - 1 && a.x1 <= b.x1 + 1 && a.y1 <= b.y1 + 1; }
bool apart(const Box& a, const Box& b) { return a.x1 <= b.x0 + 1 || b.x1 <= a.x0 + 1 || a.y1 <= b.y0 + 1 || b.y1 <= a.y0 + 1; }
std::string rect(const Box& b)
{
    return std::to_string(b.x0) + ',' + std::to_string(b.y0) + '-' + std::to_string(b.x1) + ',' + std::to_string(b.y1) +
           (b.text.empty() ? std::string() : " \"" + b.text + "\"");
}

// the first fault of a page ("" none)
std::string fault(Launcher& m, const std::vector<Box>& boxes, const Size& z)
{
    std::vector<Box> drawn, hits;
    bool page = false;
    for (const Box& b : boxes) {
        if (b.kind == Box::Page) page = b.x0 == 0 && b.y0 == 0 && b.x1 == z.w && b.y1 == z.h;
        else (b.kind == Box::Hit ? hits : drawn).push_back(b);
    }
    if (!page) return "the page does not fill the window";
    const Box window{Box::Page, 0, 0, z.w, z.h, 0, 0, {}};
    for (size_t i = 0; i < drawn.size(); ++i) {
        const Box& a = drawn[i];
        if (a.x0 < 0 || a.y0 < 0 || a.x1 > window.x1 || a.y1 > window.y1) return "outside the window: " + rect(a);
        if (a.kind == Box::Text && a.cap < 7.4f) return "text too small: " + rect(a);
        for (size_t j = i + 1; j < drawn.size(); ++j) {
            const Box& b = drawn[j];
            if (apart(a, b)) continue;
            const bool at = a.kind == Box::Text, bt = b.kind == Box::Text;
            if (at && bt) return "text over text: " + rect(a) + " / " + rect(b);
            if (at ? inside(a, b) : bt ? inside(b, a) : inside(a, b) || inside(b, a)) {
                if (a.kind == Box::Button && b.kind == Box::Button) return "button over button: " + rect(a) + " / " + rect(b);
                continue;
            }
            return "cut off / over: " + rect(a) + " / " + rect(b);
        }
    }
    for (const Box& b : drawn) {   // a button's whole label on it
        if (b.kind == Box::Button &&
            std::none_of(drawn.begin(), drawn.end(), [&](const Box& t) { return t.kind == Box::Text && t.text == b.text && inside(t, b); }))
            return "a button's label cut off: " + rect(b);
    }
    for (const Box& b : drawn) {   // every enabled button clickable exactly there
        if (b.kind != Box::Button || !b.action) continue;
        if (std::none_of(hits.begin(), hits.end(), [&](const Box& h) {
                return h.action == b.action && std::abs(h.x0 - b.x0) <= 1 && std::abs(h.y0 - b.y0) <= 1 &&
                       std::abs(h.x1 - b.x1) <= 1 && std::abs(h.y1 - b.y1) <= 1;
            }))
            return "a button's clickable place differs: " + rect(b);
    }
    for (size_t i = 0; i < hits.size(); ++i) {   // and the mouse (handle()) agrees, just inside and just outside
        const Box& h = hits[i];
        if (h.x0 < 0 || h.y0 < 0 || h.x1 > z.w || h.y1 > z.h) return "a clickable place outside the window: " + rect(h);
        auto covered = [&](int x, int y) {
            for (size_t j = i + 1; j < hits.size(); ++j)
                if (x >= hits[j].x0 && x < hits[j].x1 && y >= hits[j].y0 && y < hits[j].y1) return true;
            return false;
        };
        for (const auto& [x, y] : {std::pair{h.x0 + 1, h.y0 + 1}, std::pair{h.x1 - 2, h.y1 - 2}, std::pair{(h.x0 + h.x1) / 2, h.y0 + 1}})
            if (!covered(x, y) && m.actionAt(float(x), float(y)) != h.action) return "no click inside: " + rect(h);
        for (const auto& [x, y] : {std::pair{h.x0 - 2, h.y0 + 1}, std::pair{h.x1 + 1, h.y0 + 1}, std::pair{h.x0 + 1, h.y0 - 2}, std::pair{h.x0 + 1, h.y1 + 1}})
            if (m.actionAt(float(x), float(y)) == h.action) return "a click outside: " + rect(h);
    }
    return {};
}

} // namespace

TEST(setup_layout, every_page_language_size)
{
    const std::string root = test::sourceDir();
    lang::setDataDirs({root});
    std::vector<std::string> codes;
    for (const lang::Info& i : lang::available()) codes.push_back(i.code);
    CHECK_EQ(int(codes.size()), 33);
    int pages = 0, bad = 0;
    for (const std::string& code : codes) {
        lang::set(code);
        for (const Scene& s : kScenes) {
            std::set<std::string> said;
            for (const Size& z : kSizes) {
                Launcher m;
                m.cacheDir = test::tempDir("setup_layout") + "/";
                m.wordmarkFile = root + "/data/ui/rewrithe_wordmark.png";
                m.packageRoot = "C:/Games/HOTD package";
                m.version = "v9.9.9";
                s.setup(m);
                const std::string f = fault(m, m.layout(z.w, z.h), z);
                ++pages;
                if (f.empty()) continue;
                ++bad;
                if (said.empty()) CHECK_MSG(f.empty(), code + " " + s.name + " " + std::to_string(z.w) + "x" + std::to_string(z.h) + ": " + f);
                said.insert(f);
            }
        }
    }
    lang::set("en");
    std::printf("setup layout: %d pages drawn (%d languages x %d pages x %d sizes), %d with a fault\n", pages, int(codes.size()),
                int(std::size(kScenes)), int(std::size(kSizes)), bad);
    CHECK_EQ(bad, 0);
}

TEST(setup_layout, window_sizes)
{
    // the usable areas of 720p, 768p, 1080p, 1440p, 4K and a tall screen at 100 / 150 / 200 %
    const Size areas[] = {{1280, 672}, {1366, 720}, {1920, 1032}, {2560, 1392}, {3840, 2112}, {1080, 1872}};
    for (const Size& a : areas)
        for (float sc : {1.0f, 1.5f, 2.0f}) {
            const game::SetupSize least = game::setupWindowMinimum(a.w, a.h, sc), open = game::setupWindowSize(a.w, a.h, sc, 0, 0);
            const std::string at = std::to_string(a.w) + "x" + std::to_string(a.h) + " at " + std::to_string(int(sc * 100));
            CHECK_MSG(open.w <= a.w && open.h + 32 * sc <= a.h + 1, at);
            CHECK_MSG(open.w >= least.w && open.h >= least.h, at);
            CHECK_MSG(least.w <= a.w && least.h <= a.h, at);
            CHECK_MSG(std::abs(open.w * 600 - open.h * 960) <= 960, at);
            // at the display's scale wherever the screen takes it
            if (600 * sc + 32 * sc <= a.h && 960 * sc <= a.w) CHECK_MSG(least.h == int(600 * sc) && open.h >= least.h, at);
            // a remembered size is used while it fits, not else
            const game::SetupSize kept = game::setupWindowSize(a.w, a.h, sc, least.w + 1, least.h);
            if (least.w + 1 <= a.w) CHECK_MSG(kept.w == least.w + 1 && kept.h == least.h, at);
            const game::SetupSize gone = game::setupWindowSize(a.w, a.h, sc, 5000, 3000);
            CHECK_MSG(gone.w == open.w && gone.h == open.h, at);
        }
}

// a suite of its own (the page suite above takes most of its time limit): the add-on page's message for a .7z / .rar
TEST(setup_layout_archive, every_language_size)
{
    const std::string root = test::sourceDir();
    lang::setDataDirs({root});
    for (const lang::Info& i : lang::available()) {
        lang::set(i.code);
        for (const Size& z : kSizes) {
            Launcher m;
            m.cacheDir = test::tempDir("setup_layout_archive") + "/";
            m.wordmarkFile = root + "/data/ui/rewrithe_wordmark.png";
            m.packageRoot = "C:/Games/HOTD package";
            m.version = "v9.9.9";
            addon(m, hotd2::JobPhase::Unusable, hotd2::SourceProblem::Archive, hotd2::PackState::None);
            const std::string f = fault(m, m.layout(z.w, z.h), z);
            CHECK_MSG(f.empty(), i.code + " " + std::to_string(z.w) + "x" + std::to_string(z.h) + ": " + f);
        }
    }
    lang::set("en");
}

// (the pictures, when asked: HOTD_ADDON_SHOTS=<folder>: the add-on page's states in four languages at the window the
// setup opens on a 1080p screen and at its smallest)
TEST(setup_layout, addon_pictures)
{
    const char* dir = std::getenv("HOTD_ADDON_SHOTS");
    if (!dir) return;
    const std::string root = test::sourceDir();
    lang::setDataDirs({root});
    const game::SetupSize open = game::setupWindowSize(1920, 1032, 1.0f, 0, 0), least = game::setupWindowMinimum(1920, 1032, 1.0f);
    for (const char* code : {"en", "de", "ja", "ar"}) {
        lang::set(code);
        for (const Scene& s : kScenes) {
            if (std::string(s.name).rfind("addon", 0) != 0) continue;
            for (const game::SetupSize z : {open, least}) {
                Launcher m;
                m.cacheDir = test::tempDir("setup_layout") + "/";
                m.wordmarkFile = root + "/data/ui/rewrithe_wordmark.png";
                m.packageRoot = "C:/Games/HOTD package";
                m.version = "v9.9.9";
                s.setup(m);
                m.layout(z.w, z.h, std::string(dir) + "/" + code + "_" + s.name + "_" + std::to_string(z.w) + ".png");
            }
        }
    }
    lang::set("en");
}
