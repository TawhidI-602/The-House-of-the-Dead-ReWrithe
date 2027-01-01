// HOTD1 prototype add-on: the pack (pack.h).
#include "addon/hotdp/pack.h"

#include "addon/hotdp/models.h"

#include "util/png.h"
#include "util/rename_retry.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace hotd::hotdp {

namespace {

namespace fs = std::filesystem;

fs::path path(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string utf8(const fs::path& p)
{
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}

// `text` with "\n" line ends, written with CRLF
bool writeText(const fs::path& file, const std::string& text, std::string& err)
{
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::ofstream out(file, std::ios::binary);
    for (char c : text) {
        if (c == '\n') out << '\r';
        out << c;
    }
    out.flush();
    if (!out) err = "Cannot write " + utf8(file);
    return bool(out);
}

struct Member {
    const char* id;
    const char* category;
    const char* name;
    const char* description;
    const char* hudIni;   // x / y / hide lines; a "%<sprite>" line takes that piece's scale
};

// The places (arcade pixels, from each sprite's box as the game places it):
// - title: the prototype's logo (words over their shadow) stands in the shadow sprite s027's place, mid screen; the
//   words sprite s026 is hidden. With a second THE (not the prototype's): kChoices picks one of the two logos.
// - continue: the card's words left of the digit, which stays where the game puts it.
const Member kMembers[] = {
    {"title-prototype", "hud", "Title Logo", "The prototype's title logo, The House of Dead",
     "[s026]\nhide = yes\n\n[s027]\nx = -8\ny = 12\n%s027\n"},
    {"title-the-prototype", "hud", "Title Logo with a second The",
     "The prototype's title logo with its own The a second time, over Dead: The House of the Dead (not in the prototype)",
     "[s026]\nhide = yes\n\n[s027]\nx = -8\ny = 12\n%s027\n"},
    {"cards-prototype", "textures", "Chapter Cards", "The prototype's cards for the first and second chapter", ""},
    {"continue-prototype", "hud", "Continue Screen", "The prototype's Continue? and its digits",
     "[s108]\nx = -16\n%s108\n\n[s109]\n%s109\n\n[s10a]\n%s10a\n\n[s10b]\n%s10b\n\n[s10c]\n%s10c\n\n[s10d]\n%s10d\n\n"
     "[s10e]\n%s10e\n\n[s10f]\n%s10f\n\n[s110]\n%s110\n\n[s111]\n%s111\n\n[s112]\n%s112\n"},
    {"gameover-prototype", "hud", "Game Over", "The prototype's Game Over",
     "[s0a5]\nscale = 1.6\n"},
    {"bacchus-prototype", "hud", "Bacchus Picture", "The prototype's picture of the first boss, Bacchus", "[s0df]\n%s0df\n"},
    {"devilon-prototype", "hud", "Devilon Picture", "The prototype's picture of the second boss, Devilon", ""},
    {"axe-prototype", "models", "Cyril's axe", "The prototype's axe, held and thrown", ""},
    {"kenfis-prototype", "models", "Kenfis", "The prototype's dog, without wings", ""},
    {"kenfis-1", "models", "Kenfis Version 1", "Every Kenfis as the first of the prototype's three dogs", ""},
    {"kenfis-2", "models", "Kenfis Version 2", "Every Kenfis as the second of the prototype's three dogs", ""},
    {"kenfis-3", "models", "Kenfis Version 3", "Every Kenfis as the third of the prototype's three dogs", ""},
    {"kenfis-wings", "models", "Kenfis: Wings", "The final game's body, with wings, on every version of the dog", ""},
    {"kenfis-no-wings", "models", "Kenfis: No Wings", "The prototype's body, without wings, on every version of the dog", ""},
    {"kenfis-eyes", "models", "Kenfis: Red Eyes", "The prototype's head, with the red triangle eyes, on every version of the dog", ""},
    {"kenfis-no-eyes", "models", "Kenfis: No Red Eyes", "The final game's head, without eyes, on every version of the dog", ""},
};

// one title logo at a time: the prototype's own first (docs/modding/packs.md "Choices")
const char* const kChoices = "\n[choice.title]\nlabel = Title Logo\noptions = title-prototype, title-the-prototype, none\n"
                             "labels = The House of Dead, The House of the Dead, Off\ndefault = title-prototype\n"
                             "\n[part.title]\nlabel = Title Logo\nchoices = title\n"
                             "\n[choice.kenfis]\nlabel = Kenfis\noptions = kenfis-prototype, kenfis-1, kenfis-2, kenfis-3, none\n"
                             "labels = Automatic, Version 1, Version 2, Version 3, Off\ndefault = kenfis-prototype\n"
                             "\n[choice.kenfiswings]\nlabel = Kenfis's Wings\noptions = none, kenfis-wings, kenfis-no-wings\n"
                             "labels = As the Version, On, Off\ndefault = none\n"
                             "\n[choice.kenfiseyes]\nlabel = Kenfis's Red Eyes\noptions = none, kenfis-eyes, kenfis-no-eyes\n"
                             "labels = As the Version, On, Off\ndefault = none\n"
                             "\n[part.kenfis]\nlabel = Kenfis\nchoices = kenfis, kenfiswings, kenfiseyes\npreview = t0\n";

// the logo's THE (sprite 0x34, its shadow 0x35 alike): its box, and how far right the second one stands: over DEAD's D and
// E, left of its A, where the release has it. An even step: the shadow is a checkerboard
constexpr int kTheX = 4, kTheY = 11, kTheW = 86, kTheH = 58, kTheStep = 246;

// a second THE, laid under what is there already
void theAgain(Picture& p, int step)
{
    for (int y = kTheY; y < std::min(kTheY + kTheH, p.h); ++y)
        for (int x = kTheX; x < kTheX + kTheW && x + step < p.w; ++x) {
            const uint8_t* s = &p.rgba[4 * (size_t(y) * size_t(p.w) + size_t(x))];
            uint8_t* d = &p.rgba[4 * (size_t(y) * size_t(p.w) + size_t(x + step))];
            if (s[3] && !d[3]) std::copy_n(s, 4, d);
        }
}

} // namespace

const std::vector<Piece>& pieces()
{
    static const std::vector<Piece> p{
        {"title-prototype", "hud/title_s027.png", 0x34, 0x35, 496, 272, 0, 0, -1},
        {"title-prototype", "hud/pc/title_p0d4.png", 0x34, 0x35, 0, 0, 645, 340, -1},
        {"title-prototype", "hud/pc/title_p0d3.png", 0x34, 0x35, 0, 0, 640, 480, 8},
        {"title-the-prototype", "hud/title_s027.png", 0x34, 0x35, 496, 272, 0, 0, -1, kTheStep},
        {"title-the-prototype", "hud/pc/title_p0d4.png", 0x34, 0x35, 0, 0, 645, 340, -1, kTheStep},
        {"title-the-prototype", "hud/pc/title_p0d3.png", 0x34, 0x35, 0, 0, 640, 480, 8, kTheStep},
        {"cards-prototype", "cards/c1.png", 0x3C, 0, 496, 384, 0, 0, -1},
        {"cards-prototype", "cards/c2.png", 0x3D, 0, 496, 384, 0, 0, -1},
        {"continue-prototype", "hud/continue_s108.png", 0x63, 0, 280, 384, 0, 0, -1},
        // the big digits s109..s112 are 0..9 in order; the prototype's are grouped by their colors
        {"continue-prototype", "hud/digit0_s109.png", 0xE0, 0, 48, 120, 0, 0, -1},
        {"continue-prototype", "hud/digit1_s10a.png", 0xE5, 0, 48, 120, 0, 0, -1},
        {"continue-prototype", "hud/digit2_s10b.png", 0xE1, 0, 48, 120, 0, 0, -1},
        {"continue-prototype", "hud/digit3_s10c.png", 0xE2, 0, 48, 120, 0, 0, -1},
        {"continue-prototype", "hud/digit4_s10d.png", 0xE6, 0, 48, 120, 0, 0, -1},
        {"continue-prototype", "hud/digit5_s10e.png", 0xE3, 0, 48, 120, 0, 0, -1},
        {"continue-prototype", "hud/digit6_s10f.png", 0xE7, 0, 48, 120, 0, 0, -1},
        {"continue-prototype", "hud/digit7_s110.png", 0xE8, 0, 48, 120, 0, 0, -1},
        {"continue-prototype", "hud/digit8_s111.png", 0xE9, 0, 48, 120, 0, 0, -1},
        {"continue-prototype", "hud/digit9_s112.png", 0xE4, 0, 48, 120, 0, 0, -1},
        {"gameover-prototype", "hud/gameover_s106.png", 0xDF, 0, 496, 384, 0, 0, -1},
        {"gameover-prototype", "hud/gameover-small_s0a5.png", 0xA6, 0, 184, 40, 0, 0, -1},
        {"bacchus-prototype", "hud/bacchus_s0dc.png", 0xF6, 0, 208, 280, 0, 0, -1},
        {"bacchus-prototype", "hud/bacchus-name_s0df.png", 0xF7, 0, 152, 32, 0, 0, -1},
        {"devilon-prototype", "hud/devilon_s0dd.png", 0x135, 0, 272, 200, 0, 0, -1},
        {"devilon-prototype", "hud/devilon-name_s0e0.png", 0x136, 0, 200, 32, 0, 0, -1},
    };
    return p;
}

void canvasSize(const Piece& p, int w, int h, int& cw, int& ch, double& scale)
{
    scale = 1;
    if (!p.boxW) {
        cw = std::max(p.fixedW, w), ch = std::max(p.fixedH, h);
        return;
    }
    scale = std::max({1.0, double(w) / p.boxW, double(h) / p.boxH});
    cw = std::max(w, int(std::lround(p.boxW * scale))), ch = std::max(h, int(std::lround(p.boxH * scale)));
}

bool render(const Regions& r, const Piece& p, Picture& out, uint32_t table, uint32_t count)
{
    Picture pic;
    if (!decodeSprite(r, p.sprite, pic, table, count)) return false;
    if (p.theAgain) theAgain(pic, p.theAgain);
    if (p.under) {
        Picture under;
        if (!decodeSprite(r, p.under, under, table, count)) return false;
        if (p.theAgain) theAgain(under, p.theAgain);
        Picture both{std::max(pic.w, under.w), std::max(pic.h, under.h), {}};
        both.rgba.assign(size_t(both.w) * size_t(both.h) * 4, 0);
        for (const Picture* layer : {&under, &pic})
            for (int y = 0; y < layer->h; ++y)
                for (int x = 0; x < layer->w; ++x) {
                    const uint8_t* s = &layer->rgba[4 * (size_t(y) * size_t(layer->w) + size_t(x))];
                    if (s[3]) std::copy_n(s, 4, &both.rgba[4 * (size_t(y) * size_t(both.w) + size_t(x))]);
                }
        pic = std::move(both);
    }
    double scale = 1;
    canvasSize(p, pic.w, pic.h, out.w, out.h, scale);
    out.rgba.assign(size_t(out.w) * size_t(out.h) * 4, 0);
    const int left = (out.w - pic.w) / 2, top = p.top >= 0 ? p.top : (out.h - pic.h) / 2;
    for (int y = 0; y < pic.h && y + top < out.h; ++y)
        std::copy_n(&pic.rgba[4 * size_t(y) * size_t(pic.w)], size_t(pic.w) * 4,
                    &out.rgba[4 * (size_t(y + top) * size_t(out.w) + size_t(left))]);
    return true;
}

namespace {

std::string number(double v)
{
    char s[32];
    std::snprintf(s, sizeof s, "%.4f", v);
    return s;
}

// the member's hud.ini: each "%<id>" line becomes that piece's "scale = " (or nothing when it is 1)
std::string hudIni(const std::string& text, const std::vector<std::pair<std::string, double>>& scales)
{
    std::string out = text;
    for (const auto& [id, scale] : scales) {
        const std::string mark = "%" + id + "\n";
        if (const size_t at = out.find(mark); at != std::string::npos)
            out.replace(at, mark.size(), scale == 1 ? std::string() : "scale = " + number(scale) + "\n");
    }
    return out;
}

Result buildInto(const Regions& r, const fs::path& tmp, const Progress& progress, std::string& err, uint32_t table, uint32_t count)
{
    const int total = int(std::size(kMembers));
    std::string order;
    for (int i = 0; i < total; ++i) {
        const Member& m = kMembers[i];
        if (progress && !progress(i, total, m.id)) return Result::Cancelled;
        const fs::path dir = tmp / m.category / m.id;
        std::error_code ec;
        const bool models = std::string(m.category) == "models";
        if (models && !hasModels(r)) continue;
        std::vector<std::pair<std::string, double>> scales;
        std::string sections;
        if (models && !writeModels(r, m.id, dir, sections, err)) return Result::Failed;
        for (const Piece& p : pieces()) {
            if (std::string(p.member) != m.id) continue;
            Picture pic;
            if (!render(r, p, pic, table, count)) {
                err = std::string(m.name) + ": a picture cannot be read from the prototype's files.";
                return Result::Failed;
            }
            const fs::path file = dir / p.file;
            fs::create_directories(file.parent_path(), ec);
            if (!writePngRgba(utf8(file), pic.w, pic.h, pic.rgba)) {
                err = "Cannot write " + utf8(file);
                return Result::Failed;
            }
            if (p.boxW) {   // (the sprite id is the file name's last part)
                const std::string stem = file.stem().string();
                scales.emplace_back(stem.substr(stem.rfind('_') + 1),
                                    std::max(1.0, double(pic.w) / p.boxW));   // (the canvas is the box times this)
            }
        }
        std::string mod = std::string("; built from your own copy of the prototype\n[mod]\nname = ") + m.name +
                          "\nauthor = ReWrithe\nversion = 1\ndescription = " + m.description + "\ntype = " + (models ? "models\nmodels = arcade" : "textures") +
                          "\ndefault = on\n" + sections;
        if (!writeText(dir / "mod.ini", mod, err)) return Result::Failed;
        if (const std::string ini = hudIni(m.hudIni, scales); !ini.empty() && !writeText(dir / "hud" / "hud.ini", ini, err))
            return Result::Failed;
        if (std::string(m.id) == "cards-prototype") {
            // the cards stand still for the card's whole time (Chapters 3 and 4 have no section: the game's own)
            const char* cards = "; the prototype's chapter cards\n[cards]\nscreen = 496, 384\n\n[chapter.1]\nP = c1.png, 0, 0\n\n"
                                "[chapter.2]\nP = c2.png, 0, 0\n\n[motion]\nP = 0, 600, 248, 192, 1, 1, 1, 248, 192, 1, 1, 1\n";
            if (!writeText(dir / "cards" / "cards.ini", cards, err)) return Result::Failed;
        }
    }
    const std::string ini = "; hotdpaddon.importer = " + std::to_string(kImporterVersion) +
                            "\n[pack]\nname = HOTD1 Prototype\nauthor = ReWrithe\nversion = 1\ndescription = The looks of the "
                            "prototype of The House of the Dead, built from your own copy\nformat = 1\ndefault = on\n"
                            "; (a wing or eye choice over the dog's version)\norder = kenfis-wings, kenfis-no-wings, kenfis-eyes, kenfis-no-eyes\n" +
                            kChoices;
    return writeText(tmp / "pack.ini", ini, err) ? Result::Ok : Result::Failed;
}

int madeBy(const fs::path& dir)
{
    std::ifstream in(dir / "pack.ini", std::ios::binary);
    const std::string pre = "; hotdpaddon.importer = ";
    for (std::string l; std::getline(in, l);)
        if (l.rfind(pre, 0) == 0) return std::atoi(l.c_str() + pre.size());
    return 0;
}

} // namespace

PackState packState(const std::string& packsDir)
{
    std::error_code ec;
    const fs::path dir = path(packsDir) / kPackFolder;
    if (!fs::exists(dir, ec)) return PackState::None;
    const int made = madeBy(dir);
    return made <= 0 ? PackState::Foreign : made < kImporterVersion ? PackState::Outdated : PackState::Current;
}

bool removePack(const std::string& packsDir, std::string& err)
{
    const PackState state = packState(packsDir);
    if (state == PackState::None) return true;
    if (state == PackState::Foreign) {
        err = "This pack was not made by the setup: it is left as it is.";
        return false;
    }
    std::error_code ec;
    fs::remove_all(path(packsDir) / kPackFolder, ec);
    if (ec) err = "Cannot remove the pack: " + ec.message();
    return !ec;
}

Result buildPack(const Regions& r, const std::string& packsDir, const Progress& progress, std::string& err, uint32_t table,
                 uint32_t count)
{
    err.clear();
    const fs::path packs = path(packsDir);
    const fs::path dst = packs / kPackFolder, tmp = packs / (std::string(kPackFolder) + ".new"),
                   old = packs / (std::string(kPackFolder) + ".old");
    std::error_code ec;
    fs::create_directories(packs, ec);
    if (ec) {
        err = "Cannot make " + utf8(packs) + ": " + ec.message();
        return Result::Failed;
    }
    if (!fs::exists(dst, ec) && fs::exists(old, ec)) util::renameRetry(old, dst, ec);   // (a swap that was killed half way)
    if (packState(packsDir) == PackState::Foreign) {
        err = utf8(dst) + " was not made by the setup: it is left as it is.";
        return Result::Failed;
    }
    fs::remove_all(tmp, ec);
    fs::remove_all(old, ec);
    Result result = buildInto(r, tmp, progress, err, table, count);
    if (result == Result::Ok) {
        ec.clear();
        if (fs::exists(dst, ec)) util::renameRetry(dst, old, ec);
        if (!ec) util::renameRetry(tmp, dst, ec);
        if (ec) {
            err = "Cannot put the pack in place: " + ec.message();
            result = Result::Failed;
            if (!fs::exists(dst, ec)) util::renameRetry(old, dst, ec);
        }
        fs::remove_all(old, ec);
    }
    if (result != Result::Ok) fs::remove_all(tmp, ec);
    return result;
}

} // namespace hotd::hotdp
