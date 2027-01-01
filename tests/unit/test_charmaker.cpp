// charmaker (the Character Maker, game/charmaker.h): the preset file, the online bytes and the share codes go through
// one validator (user 2026-12-18: "be careful that this isn't abused or hacked"). Round trips, then malformed input of
// every kind (fuzz-style): nothing may crash, every result must be a valid preset or a rejection
#include "check.h"
#include "assets/assets.h"

#include "game/charmaker.h"
#include "game/charmaker_page.h"
#include "game/grid_pick.h"
#include "game/lang.h"

#include <cstring>
#include <filesystem>
#include <random>
#include <string>

using namespace hotd::game;
namespace cm = hotd::game::charmaker;
namespace lang = hotd::lang;

namespace {
// a preset is valid: a roster body, parts from its group, sizes in the limits, 24-bit colors, a printable short name
bool valid(const cm::Preset& p)
{
    if (!cm::bodyOf(p.body))
        return false;
    for (int s = cm::kSlotHead; s < cm::kSlots; ++s)
        if (cm::groupOf(p.part[s]) != cm::groupOf(p.body))
            return false;
    if (p.height < cm::kHeightMin || p.height > cm::kHeightMax || p.build < cm::kBuildMin || p.build > cm::kBuildMax ||
        p.head < cm::kHeadMin || p.head > cm::kHeadMax)
        return false;
    for (int t : p.tint)
        if (t < -1 || t > 0xFFFFFF)
            return false;
    if (p.hurt < 0 || p.hurt >= cm::kHurts)
        return false;
    if (p.name.empty() || p.name.size() > size_t(cm::kNameMax))
        return false;
    for (char c : p.name)
        if (c < 0x20 || c > 0x7E)
            return false;
    return true;
}

cm::Preset sample()
{
    cm::Preset p;
    p.name = "Night Shift";
    p.body = 23;
    p.part[cm::kSlotHead] = 34, p.part[cm::kSlotTop] = 25, p.part[cm::kSlotBottom] = 27;
    p.height = 108, p.build = 92, p.head = 110;
    p.tint[cm::kTintSkin] = 0xC08060, p.tint[cm::kTintHair] = 0x202020, p.tint[cm::kTintTop] = 0x3050A0;
    p.hurt = cm::kHurtZombieB;
    return p;
}
}   // namespace

TEST(charmaker, roster_groups)
{
    for (int g = 0; g < cm::kGroups; ++g)
        CHECK(!cm::bodiesOf(g).empty());
    CHECK_EQ(cm::groupOf(34), int(cm::kFemale));
    CHECK_EQ(cm::groupOf(2), int(cm::kMale));
    CHECK_EQ(cm::groupOf(76), -1);   // (the Magician: a special character of the Character Creator, whole: his body is in no group and lends no parts)
    CHECK_EQ(cm::groupOf(-5), -1);
    CHECK_EQ(cm::groupOf(100000), -1);
}

TEST(charmaker, ini_round_trip)
{
    const cm::Preset p = sample();
    cm::Preset q;
    CHECK(cm::parse(cm::write(p), q));
    CHECK(q == p);
    CHECK(valid(q));
}

TEST(charmaker, ini_rejects_and_clamps)
{
    cm::Preset q;
    CHECK(!cm::parse("", q));
    CHECK(!cm::parse("name = x\nbody = 2\n", q));   // (no [character] section)
    CHECK(!cm::parse(std::string(size_t(cm::kMaxFileBytes) + 1, 'a'), q));   // (too big)
    // out-of-range numbers, overflow, signs, junk, a part of another group, paths and includes: ignored / clamped
    CHECK(cm::parse("[character]\nbody = 23\nhead = 2\ntop = 99999999999999999999\nbottom = -3\nheight = 9999\nbuild = 0\n"
                    "hurt = 77\nhead_size = abc\nskin = #GGGGGG\nhair = #12345678\neye = own\ninclude = C:/Windows/win.ini\n"
                    "file = ../../etc/passwd\n[other]\nbody = 2\n",
                    q));
    CHECK(valid(q));
    CHECK_EQ(q.body, 23);
    CHECK_EQ(q.part[cm::kSlotHead], 23);   // (Rogan's head: another group, so her own)
    CHECK_EQ(q.part[cm::kSlotTop], 23);
    CHECK_EQ(q.height, cm::kHeightMax);
    CHECK(q.build >= cm::kBuildMin);
    CHECK_EQ(q.tint[cm::kTintSkin], -1);
    CHECK_EQ(q.tint[cm::kTintHair], -1);
    // names: format strings, control characters, bad UTF-8, very long
    CHECK(cm::parse("[character]\nname = %n%s%x%p\x01\x1b[31m\xff\xfe" + std::string(100, 'Z') + "\n", q));
    CHECK(valid(q));
    CHECK_EQ(q.name.substr(0, 8), std::string("%n%s%x%p"));   // (kept as text only: never a format)
    CHECK(cm::parse("[character]\nname = \xc3\xa9\xe2\x82\n", q));
    CHECK(valid(q));
    CHECK_EQ(q.name, std::string("Custom"));
    // a line over the limit is skipped
    CHECK(cm::parse("[character]\nbody = 34\nname = " + std::string(size_t(cm::kMaxLineBytes), 'Q') + "\n", q));
    CHECK_EQ(q.name, std::string("Custom"));
    CHECK_EQ(q.body, 34);
}

TEST(charmaker, wire_round_trip_and_fuzz)
{
    const cm::Preset p = sample();
    uint8_t b[cm::kWireBytes];
    cm::encode(p, b);
    cm::Preset q;
    CHECK(cm::decode(b, sizeof b, q));
    CHECK(q == p);
    CHECK(!cm::decode(nullptr, 0, q));
    CHECK(!cm::decode(b, sizeof b - 1, q));   // (length)
    uint8_t bad[cm::kWireBytes];
    std::memcpy(bad, b, sizeof b);
    bad[0] = 99;   // (version)
    CHECK(!cm::decode(bad, sizeof bad, q));
    std::memcpy(bad, b, sizeof b);
    bad[1] = 76;   // (the Magician: a special character, not a body for parts)
    CHECK(!cm::decode(bad, sizeof bad, q));
    // random bytes: every decode a valid preset or a rejection
    std::mt19937 rng(1234);
    int accepted = 0;
    for (int i = 0; i < 20000; ++i) {
        uint8_t r[cm::kWireBytes];
        for (uint8_t& x : r)
            x = uint8_t(rng());
        if (i % 2)
            r[0] = uint8_t(cm::kWireVersion), r[1] = uint8_t(cm::bodies()[size_t(rng() % cm::bodies().size())].type);
        cm::Preset z;
        if (cm::decode(r, sizeof r, z)) {
            ++accepted;
            CHECK(valid(z));
        }
    }
    CHECK(accepted > 0);
}

TEST(charmaker, share_code)
{
    const cm::Preset p = sample();
    const std::string c = cm::shareCode(p);
    CHECK_EQ(c.substr(0, 8), std::string("HOTD-C1-"));
    CHECK(int(c.size()) <= cm::kMaxCodeChars);
    cm::Preset q;
    CHECK(cm::fromShareCode(c, q));
    CHECK(q == p);
    CHECK(cm::fromShareCode("  " + c.substr(0, 20) + "\r\n" + c.substr(20) + " \n", q));   // (pasted with breaks)
    CHECK(!cm::fromShareCode("", q));
    CHECK(!cm::fromShareCode("HOTD-C1-", q));
    CHECK(!cm::fromShareCode("HOTD-C2-" + c.substr(8), q));
    CHECK(!cm::fromShareCode(c + "A", q));
    CHECK(!cm::fromShareCode(c.substr(0, c.size() - 1), q));
    CHECK(!cm::fromShareCode(std::string(100000, 'A'), q));
    CHECK(!cm::fromShareCode(c.substr(0, 20) + "%n" + c.substr(22), q));
    std::string flip = c;   // (one character changed: the checksum)
    flip[20] = flip[20] == 'A' ? 'B' : 'A';
    CHECK(!cm::fromShareCode(flip, q));
    std::string nul = c;
    nul[30] = '\0';
    CHECK(!cm::fromShareCode(nul, q));
    std::mt19937 rng(99);
    for (int i = 0; i < 20000; ++i) {
        std::string r = c;
        const int edits = 1 + int(rng() % 4);
        for (int e = 0; e < edits; ++e)
            r[8 + rng() % (r.size() - 8)] = char(rng() % 256);
        cm::Preset z;
        if (cm::fromShareCode(r, z))
            CHECK(valid(z));
    }
}

TEST(charmaker, remote_rate_limit)
{
    cm::clearRemote();
    uint8_t b[cm::kWireBytes];
    cm::encode(sample(), b);
    CHECK(cm::takeRemote(1, b, sizeof b, 10000));
    CHECK(cm::takeRemote(1, b, sizeof b, 10200));   // (the same again: kept)
    cm::Preset other = sample();
    other.height = 90;
    uint8_t b2[cm::kWireBytes];
    cm::encode(other, b2);
    CHECK(!cm::takeRemote(1, b2, sizeof b2, 10500));   // (a change too soon)
    CHECK(cm::library().remotePreset[1].height == sample().height);
    CHECK(cm::takeRemote(1, b2, sizeof b2, 10000 + cm::kRemoteGapMs));
    CHECK(cm::library().remotePreset[1].height == 90);
    CHECK(!cm::takeRemote(7, b, sizeof b, 50000));   // (no such seat)
    uint8_t junk[cm::kWireBytes] = {};
    CHECK(!cm::takeRemote(2, junk, sizeof junk, 50000));
    CHECK(!cm::library().remote[2]);   // (junk: the seat's normal character)
    cm::clearRemote();
}

TEST(charmaker, library_and_example_mod)
{
    namespace fs = std::filesystem;
    const std::string pref = hotd::test::tempDir("charmaker_pref");
    fs::remove_all(fs::path(pref) / "characters");
    const std::string mod = (fs::path(hotd::test::sourceDir()) / "mods" / "characters" / "example-character").string();
    cm::loadLibrary(pref, {{"Example", mod}});
    CHECK_EQ(cm::library().list.size(), size_t(1));   // (the example's one character; mod.ini is not one)
    if (!cm::library().list.empty()) {
        const cm::Entry& e = cm::library().list.front();
        CHECK(e.readOnly);
        CHECK_EQ(e.preset.name, std::string("Night Shift"));
        CHECK(valid(e.preset));
        CHECK_EQ(e.preset.part[cm::kSlotHead], 34);
        CHECK(!cm::saveEntry(0, e.preset));   // (a mod's: read-only)
        CHECK(!cm::deleteEntry(0));
    }
    // New / Copy / Rename / Delete on the player's own
    const int a = cm::newEntry(pref, sample());
    CHECK_EQ(a, 0);   // (before the mods')
    const int b = cm::copyEntry(pref, a);
    CHECK_EQ(b, 1);
    CHECK(cm::renameEntry(b, "Second%s"));
    cm::loadLibrary(pref, {{"Example", mod}});
    CHECK_EQ(cm::library().list.size(), size_t(3));
    CHECK_EQ(cm::library().list[1].preset.name, std::string("Second%s"));
    CHECK(cm::deleteEntry(1));
    CHECK(cm::deleteEntry(0));
    cm::loadLibrary(pref, {});
    CHECK(cm::library().list.empty());
}

TEST(charmaker, first_own_character_is_character_1)
{
    // v150fix (B5): with a mod's characters listed (the HOTD2 pack has 61), the first own character is "Character 1",
    // the second "Character 2"; a name already taken is skipped
    namespace fs = std::filesystem;
    const std::string pref = hotd::test::tempDir("charmaker_name");
    fs::remove_all(fs::path(pref) / "characters");
    const std::string mod = (fs::path(hotd::test::sourceDir()) / "mods" / "characters" / "example-character").string();
    cm::loadLibrary(pref, {{"Example", mod}});
    CHECK_EQ(cm::library().list.size(), size_t(1));
    CHECK_EQ(cm::newEntryName(), std::string("Character 1"));
    cm::Preset p = sample();
    p.name = cm::newEntryName();
    CHECK_EQ(cm::newEntry(pref, p), 0);
    CHECK_EQ(cm::newEntryName(), std::string("Character 2"));
    p.name = "Character 2";   // (taken by hand: the next one is 3)
    CHECK_EQ(cm::newEntry(pref, p), 1);
    CHECK_EQ(cm::newEntryName(), std::string("Character 3"));
    CHECK(cm::deleteEntry(1));
    CHECK(cm::deleteEntry(0));
    cm::loadLibrary(pref, {});
}

TEST(charmaker, rigged_mod_characters_not_in_the_maker)
{
    // makerpolish: a rig mod's character (the HOTD2 pack's) sits in the library with a placeholder preset (a researcher
    // or Sam, only its card's group). The maker must not open, preview, copy or list it as if it were that researcher
    namespace fs = std::filesystem;
    const std::string pref = hotd::test::tempDir("charmaker_rig");
    fs::remove_all(fs::path(pref) / "characters");
    cm::loadLibrary(pref, {});
    CHECK_EQ(cm::newEntry(pref, sample()), 0);
    cm::Entry rig;
    rig.file = "rig.glb", rig.mod = "HOTD2 Pack", rig.readOnly = true, rig.rigChar = 0;
    rig.preset.name = "James Taylor";
    cm::library().list.insert(cm::library().list.begin(), rig);   // (first: the preview must still skip it)
    CHECK_EQ(cm::copyEntry(pref, 0), -1);
    CHECK_EQ(cm::library().list.size(), size_t(2));
    CharMakerPage page;
    page.prefDir = pref;
    page.open();
    bool listed = false, info = false;
    for (const Frontend::Extra& e : page.rows()) {
        listed = listed || e.name == "James Taylor";
        info = info || (e.info && e.name == "Rigged characters from mods (1): pick them in Character Select");
    }
    CHECK(!listed);
    CHECK(info);
    CHECK(page.preview() != nullptr && page.preview()->name == "Night Shift");
    page.openEntry(0);
    CHECK(!page.onEditPage());
    page.openEntry(1);
    CHECK(page.onEditPage());
    cm::library().list.erase(cm::library().list.begin());
    CHECK(cm::deleteEntry(0));
    cm::loadLibrary(pref, {});
}

TEST(charmaker, copy_names_are_new)
{
    // makerpolish: Copy named the copy name + " 2" cut to 20 characters: a 20-character name's copy had the very same
    // name, and copying a copy gave "Night Shift 2 2". Now: the next free number, the name shortened to fit
    namespace fs = std::filesystem;
    const std::string pref = hotd::test::tempDir("charmaker_copyname");
    fs::remove_all(fs::path(pref) / "characters");
    cm::loadLibrary(pref, {});
    cm::Preset p = sample();
    CHECK_EQ(cm::newEntry(pref, p), 0);
    const int b = cm::copyEntry(pref, 0);
    CHECK_EQ(b, 1);
    CHECK_EQ(cm::library().list[1].preset.name, std::string("Night Shift 2"));
    CHECK_EQ(cm::copyEntry(pref, b), 2);   // (a copy's copy: the next number, not "Night Shift 2 2")
    CHECK_EQ(cm::library().list[2].preset.name, std::string("Night Shift 3"));
    p.name = "Abcdefghijklmnopqrst";   // (kNameMax characters)
    CHECK_EQ(cm::newEntry(pref, p), 3);
    CHECK_EQ(cm::copyEntry(pref, 3), 4);
    const std::string c = cm::library().list[4].preset.name;
    CHECK_EQ(c, std::string("Abcdefghijklmnopqr 2"));
    CHECK(c != p.name && c.size() <= size_t(cm::kNameMax));
    CHECK_EQ(cm::copyName("Big Guy 9"), std::string("Big Guy 2"));   // (nobody is "Big Guy 2" yet)
    CHECK_EQ(cm::copyName("Night Shift"), std::string("Night Shift 4"));
    for (int i = 4; i >= 0; --i)
        CHECK(cm::deleteEntry(i));
    cm::loadLibrary(pref, {});
}

TEST(charmaker, names_trimmed_and_never_emptied)
{
    // makerpolish: a name's spaces in front were kept ("   Bob": a card's name off-center), and a name typed away to
    // nothing became "Custom" on Enter instead of keeping the old one
    cm::Preset p = sample();
    p.name = "   Bob  ";
    CHECK_EQ(cm::sanitized(p).name, std::string("Bob"));
    p.name = std::string(5, ' ') + "Abcdefghijklmnopqrstuvwxyz";   // (the spaces do not eat the 20 characters)
    CHECK_EQ(cm::sanitized(p).name, std::string("Abcdefghijklmnopqrst"));
    p.name = "    ";
    CHECK_EQ(cm::sanitized(p).name, std::string("Custom"));
    namespace fs = std::filesystem;
    const std::string pref = hotd::test::tempDir("charmaker_naming");
    fs::remove_all(fs::path(pref) / "characters");
    cm::loadLibrary(pref, {});
    CHECK_EQ(cm::newEntry(pref, sample()), 0);
    CharMakerPage page;
    page.prefDir = pref;
    page.openEntry(0);
    auto startNaming = [&]() {
        for (const Frontend::Extra& e : page.rows())
            if (e.name == "Name" && e.click) e.click();
    };
    startNaming();
    CHECK(page.editing());
    for (int k = 0; k < 30; ++k) page.backspace();
    page.typed("  ");
    page.endEdit(true);
    CHECK_EQ(cm::library().list[0].preset.name, std::string("Night Shift"));
    startNaming();
    page.typed(" Two");
    page.endEdit(true);
    CHECK_EQ(cm::library().list[0].preset.name, std::string("Night Shift Two"));
    startNaming();
    page.typed("XYZ");
    page.endEdit(false);   // (Escape: the name before)
    CHECK_EQ(cm::library().list[0].preset.name, std::string("Night Shift Two"));
    CHECK(cm::deleteEntry(0));
    cm::loadLibrary(pref, {});
}

TEST(charmaker, undo_changes)
{
    // makerpolish: every change is saved at once, and there was no way back. Undo Changes puts the character back as its
    // page opened (saved too); greyed out while nothing changed
    namespace fs = std::filesystem;
    const std::string pref = hotd::test::tempDir("charmaker_undo");
    fs::remove_all(fs::path(pref) / "characters");
    cm::loadLibrary(pref, {});
    CHECK_EQ(cm::newEntry(pref, sample()), 0);
    CharMakerPage page;
    page.prefDir = pref;
    page.openEntry(0);
    auto row = [&](const char* name) {   // (makerpolish: the rows are on the main part and its Colors / Size / More pages)
        for (int s = CharMakerPage::kSubMain; s <= CharMakerPage::kSubMore; ++s) {
            page.openSub(s);
            for (const Frontend::Extra& e : page.rows())
                if (e.name == name) return e;
        }
        return Frontend::Extra{};
    };
    CHECK(row("Undo Changes").off && !row("Undo Changes").off().empty());   // (nothing to undo yet)
    row("Height").click();
    row("Group").click();   // (Female -> Creature or Male: body and parts change)
    row("Skin Color").click();
    CHECK(!(cm::library().list[0].preset == sample()));
    CHECK(row("Undo Changes").off().empty());
    row("Undo Changes").click();
    CHECK(cm::library().list[0].preset == sample());   // (in the list and on disk)
    cm::loadLibrary(pref, {});
    CHECK(cm::library().list.size() == 1 && cm::library().list[0].preset == sample());
    CHECK(cm::deleteEntry(0));
    cm::loadLibrary(pref, {});
}

TEST(charmaker, list_values_translated)
{
    // makerpolish: the list's rows are raw (the player's names are never translated), so their values ("Male,
    // Researcher (2)", "Mod: ...") stayed English in every language
    namespace fs = std::filesystem;
    const std::string pref = hotd::test::tempDir("charmaker_lang");
    fs::remove_all(fs::path(pref) / "characters");
    const std::string mod = (fs::path(hotd::test::sourceDir()) / "mods" / "characters" / "example-character").string();
    cm::loadLibrary(pref, {{"Example", mod}});
    cm::Preset p = sample();
    p.name = "Lang Test";
    p.body = 19, p.part[cm::kSlotHead] = p.part[cm::kSlotTop] = p.part[cm::kSlotBottom] = 19;   // (Male, Researcher (2))
    CHECK_EQ(cm::newEntry(pref, p), 0);
    lang::setDataDirs({hotd::test::sourceDir()});
    CHECK(lang::set("de"));
    CharMakerPage page;
    page.prefDir = pref;
    page.open();
    std::string own, modRow;
    for (const Frontend::Extra& e : page.rows()) {
        if (e.name == "Lang Test" && e.value) own = e.value();
        if (e.name == "Night Shift" && e.value) modRow = e.value();
    }
    CHECK_EQ(own, std::string("M\xC3\xA4nnlich"));   // (makerpolish: the group only since "list values: group or Locked")
    CHECK_EQ(modRow, std::string("Mod: Example"));   // (de: "Mod: {name}" -> "Mod: Example")
    CHECK(lang::set("fr"));
    page.open();
    for (const Frontend::Extra& e : page.rows())
        if (e.name == "Night Shift" && e.value) modRow = e.value();
    CHECK_EQ(modRow, lang::fmt("Mod: {name}", {{"name", "Example"}}));
    CHECK(modRow != "Mod: Example");   // (fr: "Mod : Example")
    CHECK(lang::set("en"));
    CHECK(cm::deleteEntry(0));
    cm::loadLibrary(pref, {});
}

TEST(charmaker, list_preview_follows_focus)
{
    // makerpolish: the list's turntable always showed the first character, whichever row the pointer / focus was on
    namespace fs = std::filesystem;
    const std::string pref = hotd::test::tempDir("charmaker_hover");
    fs::remove_all(fs::path(pref) / "characters");
    cm::loadLibrary(pref, {});
    cm::Preset a = sample(), b = sample();
    a.name = "First", b.name = "Second";
    CHECK_EQ(cm::newEntry(pref, a), 0);
    CHECK_EQ(cm::newEntry(pref, b), 1);
    CharMakerPage page;
    page.prefDir = pref;
    page.open();
    const auto rows = page.rows();
    int second = -1;
    for (size_t k = 0; k < rows.size(); ++k)
        if (rows[k].name == "Second") second = int(k);
    CHECK(second > 0);
    CHECK(page.preview() && page.preview()->name == "First");
    page.hover(second);
    CHECK(page.preview() && page.preview()->name == "Second");
    page.hover(0);    // (New Character: not a character, the turntable keeps "Second")
    page.hover(-1);   // (the pointer off the rows)
    CHECK(page.preview() && page.preview()->name == "Second");
    page.openEntry(0);
    page.open();      // (back from "First": the turntable shows it)
    CHECK(page.preview() && page.preview()->name == "First");
    CHECK(cm::deleteEntry(1));
    CHECK(cm::deleteEntry(0));
    cm::loadLibrary(pref, {});
}

TEST(charmaker, list_rows_short_and_locked_marked)
{
    // makerpolish: the list's values were "Male, Thomas Rogan" (cut to "Male, Thomas Ro..." in the Classic style) with a
    // dropdown arrow though a click opens the character; a locked Creature character looked like any other row. Now:
    // the group or "Locked", no arrow (info)
    namespace fs = std::filesystem;
    const std::string pref = hotd::test::tempDir("charmaker_rows");
    fs::remove_all(fs::path(pref) / "characters");
    cm::loadLibrary(pref, {});
    cm::Preset a = sample(), z = sample();
    a.name = "Plain";
    z.name = "Zed", z.body = 33, z.part[cm::kSlotHead] = z.part[cm::kSlotTop] = z.part[cm::kSlotBottom] = 33;   // (Creature)
    CHECK_EQ(cm::newEntry(pref, a), 0);
    CHECK_EQ(cm::newEntry(pref, z), 1);
    bool open = false;
    CharMakerPage page;
    page.prefDir = pref;
    page.creatureUnlocked = [&open]() { return open; };
    auto value = [&](const char* name) {
        page.open();
        for (const Frontend::Extra& e : page.rows())
            if (e.name == name) return std::string(e.info ? "info:" : "arrow:") + (e.value ? e.value() : "");
        return std::string();
    };
    CHECK_EQ(value("Plain"), std::string("info:Female"));
    CHECK_EQ(value("Zed"), std::string("info:Locked"));
    open = true;
    CHECK_EQ(value("Zed"), std::string("info:Creature"));
    CHECK(cm::deleteEntry(1));
    CHECK(cm::deleteEntry(0));
    cm::loadLibrary(pref, {});
}

TEST(charmaker, player_name_never_translated)
{
    // makerpolish: the Name row's value (the player's name) went through the language like any value (a character
    // named "Back" read "Retour" in French), and the page's title "Character Creator - <name>" was looked up whole, so
    // its words stayed English
    namespace fs = std::filesystem;
    const std::string pref = hotd::test::tempDir("charmaker_rawname");
    fs::remove_all(fs::path(pref) / "characters");
    cm::loadLibrary(pref, {});
    cm::Preset p = sample();
    p.name = "Back";
    CHECK_EQ(cm::newEntry(pref, p), 0);
    lang::setDataDirs({hotd::test::sourceDir()});
    CHECK(lang::set("fr"));
    CharMakerPage page;
    page.prefDir = pref;
    page.openEntry(0);
    bool found = false;
    for (const Frontend::Extra& e : page.rows())
        if (e.name == "Nom") {   // (the label translated here, the row raw: the frontend leaves the value alone)
            found = true;
            CHECK(e.raw);
            CHECK_EQ(e.value(), std::string("Back"));
        }
    CHECK(found);
    CHECK_EQ(page.title(), lang::tr("Character Creator") + " - Back");
    CHECK(page.title() != "Character Creator - Back");
    CHECK(lang::set("en"));
    CHECK(cm::deleteEntry(0));
    cm::loadLibrary(pref, {});
}

TEST(charmaker, notes_under_their_row)
{
    // makerpolish: a note ("Not a character code", "Code copied") went after the last row: past a long list, and on a
    // character's page (Copy Code is row 16 of 20) scrolled off, so the player never saw it. Now under the row that
    // made it
    namespace fs = std::filesystem;
    const std::string pref = hotd::test::tempDir("charmaker_notes");
    fs::remove_all(fs::path(pref) / "characters");
    cm::loadLibrary(pref, {});
    for (int k = 0; k < 12; ++k) {
        cm::Preset p = sample();
        p.name = "C" + std::to_string(k);
        CHECK_EQ(cm::newEntry(pref, p), k);
    }
    std::string clip = "not a code";
    CharMakerPage page;
    page.prefDir = pref;
    page.paste = [&clip]() { return clip; };
    page.copy = [&clip](const std::string& s) { clip = s; };
    page.open();
    auto at = [&](const std::string& name) {
        const auto rows = page.rows();
        for (size_t k = 0; k < rows.size(); ++k)
            if (rows[k].name == name) return int(k);
        return -1;
    };
    for (const Frontend::Extra& e : page.rows())
        if (e.name == "Paste Code") e.click();
    CHECK_EQ(at("Not a character code"), at("Paste Code") + 1);
    page.hover(at("C5"));   // (the rows' characters still right with the note among them)
    CHECK(page.preview() && page.preview()->name == "C5");
    page.openEntry(3);
    page.openSub(CharMakerPage::kSubMore);   // (makerpolish: Copy Code is on the More page)
    for (const Frontend::Extra& e : page.rows())
        if (e.name == "Copy Code") e.click();
    std::string copied;   // (Copy Code: "Copied" on its own row, which has the focus; no note row that the scroll hides)
    for (const Frontend::Extra& e : page.rows())
        if (e.name == "Copy Code") copied = e.value();
    CHECK_EQ(copied, std::string("Copied"));
    CHECK_EQ(at("Code copied: paste it to a friend"), -1);
    page.openSub(CharMakerPage::kSubSize);
    for (const Frontend::Extra& e : page.rows())
        if (e.name == "Height") e.click();   // (a change: the copied code is old)
    page.openSub(CharMakerPage::kSubMore);
    for (const Frontend::Extra& e : page.rows())
        if (e.name == "Copy Code") copied = e.value();
    CHECK_EQ(copied, std::string());
    cm::Preset back;
    CHECK(cm::fromShareCode(clip, back) && back.name == "C3");
    for (int k = 11; k >= 0; --k)
        CHECK(cm::deleteEntry(k));
    cm::loadLibrary(pref, {});
}

TEST(charmaker, picker_grid_arithmetic)
{
    // maker2 (user 12-22: "want visual pickers"): the picker grid's cells, arrows and scrolling (game/grid_pick.h)
    namespace gp = hotd::game::gridpick;
    CHECK_EQ(gp::fit(300, 60, 6), 4);    // (4 * 60 + 3 * 6 = 258 <= 300; 5 cells: 324)
    CHECK_EQ(gp::fit(324, 60, 6), 5);    // (exactly five)
    CHECK_EQ(gp::fit(20, 60, 6), 1);     // (never none)
    // 11 choices, 4 a row: rows [0..3] [4..7] [8..10]
    CHECK_EQ(gp::step(5, 1, 0, 11, 4), 6);
    CHECK_EQ(gp::step(7, 1, 0, 11, 4), 8);     // (Right at a row's end: the next row's first)
    CHECK_EQ(gp::step(10, 1, 0, 11, 4), 10);   // (the last stays)
    CHECK_EQ(gp::step(0, -1, 0, 11, 4), 0);
    CHECK_EQ(gp::step(1, 0, 1, 11, 4), 5);     // (Down: a row)
    CHECK_EQ(gp::step(7, 0, 1, 11, 4), 10);    // (Down into the shorter last row: its last choice)
    CHECK_EQ(gp::step(9, 0, 1, 11, 4), 9);     // (on the last row: stays)
    CHECK_EQ(gp::step(2, 0, -1, 11, 4), 2);    // (on the first row: stays)
    CHECK_EQ(gp::step(9, 0, -1, 11, 4), 5);
    CHECK_EQ(gp::step(0, 0, 0, 0, 4), -1);     // (no choices)
    // 6 rows, 4 shown
    CHECK_EQ(gp::scrollTo(0, 2, 4, 6), 0);     // (shown: unchanged)
    CHECK_EQ(gp::scrollTo(0, 5, 4, 6), 2);     // (the last row: at the bottom)
    CHECK_EQ(gp::scrollTo(2, 0, 4, 6), 0);
    CHECK_EQ(gp::scrollTo(9, 3, 4, 6), 2);     // (never past the end)
}

TEST(charmaker, pickers_are_grids)
{
    // maker2: Body / Head / Top / Bottom open a grid of the group's bodies' pictures (asked of the host for that slot and
    // body); the four colors a grid of the palette's squares (Own: -1)
    namespace fs = std::filesystem;
    const std::string pref = hotd::test::tempDir("charmaker_grids");
    fs::remove_all(fs::path(pref) / "characters");
    cm::loadLibrary(pref, {});
    CHECK_EQ(cm::newEntry(pref, sample()), 0);
    CharMakerPage page;
    page.prefDir = pref;
    std::vector<std::pair<int, int>> asked;
    const std::vector<uint8_t> pic(4 * 3 * 4, 200);
    page.thumb = [&](int slot, int type, int& w, int& h) -> const std::vector<uint8_t>* {
        asked.push_back({slot, type});
        w = 4, h = 3;
        return type == cm::bodiesOf(cm::kFemale)[1].type ? &pic : nullptr;
    };
    page.openEntry(0);
    const auto female = cm::bodiesOf(cm::kFemale);
    const std::pair<const char*, int> parts[] = {{"Body", cm::kSlotBody}, {"Head (Hair / Hat)", cm::kSlotHead}, {"Top", cm::kSlotTop},
                                                 {"Bottom", cm::kSlotBottom}};
    for (const auto& [name, slot] : parts) {
        bool seen = false;
        for (const Frontend::Extra& e : page.rows()) {
            if (e.name != name) continue;
            seen = true;
            CHECK(e.gridThumb && !e.gridColor);
            CHECK_EQ(e.choices.size(), female.size());
            asked.clear();
            int w = 0, h = 0;
            CHECK(e.gridThumb(1, w, h) == &pic);
            CHECK(w == 4 && h == 3);
            CHECK(e.gridThumb(0, w, h) == nullptr);
            CHECK(e.gridThumb(int(female.size()), w, h) == nullptr);   // (past the end: not asked)
            CHECK_EQ(asked.size(), size_t(2));
            CHECK(asked[0] == std::make_pair(slot, female[1].type));
            CHECK(asked[1] == std::make_pair(slot, female[0].type));
        }
        CHECK(seen);
    }
    page.openSub(CharMakerPage::kSubMain);
    for (const Frontend::Extra& e : page.rows())   // (Group, Hurt Sound: short text lists still)
        if (e.name == "Group" || e.name == "Hurt Sound") CHECK(!e.grid());
    CHECK(cm::deleteEntry(0));
    cm::loadLibrary(pref, {});
}

TEST(charmaker, colors_are_swatches)
{
    // maker2 (user 12-22: "want visual pickers"): the four colors open a grid of the palette's squares (Own: -1)
    namespace fs = std::filesystem;
    const std::string pref = hotd::test::tempDir("charmaker_swatches");
    fs::remove_all(fs::path(pref) / "characters");
    cm::loadLibrary(pref, {});
    CHECK_EQ(cm::newEntry(pref, sample()), 0);
    CharMakerPage page;
    page.prefDir = pref;
    page.openEntry(0);
    page.openSub(CharMakerPage::kSubColors);
    int colorRows = 0;
    for (const Frontend::Extra& e : page.rows()) {
        if (!e.gridColor) continue;
        ++colorRows;
        CHECK(!e.gridThumb);
        CHECK_EQ(e.choices.size(), CharMakerPage::colors().size());
        for (size_t k = 0; k < CharMakerPage::colors().size(); ++k)
            CHECK_EQ(e.gridColor(int(k)), CharMakerPage::colors()[k].second);
        CHECK_EQ(e.gridColor(0), -1);   // (Own)
    }
    CHECK_EQ(colorRows, 4);
    CHECK(cm::deleteEntry(0));
    cm::loadLibrary(pref, {});
}

TEST(charmaker, sizes_are_bars)
{
    // maker2 (user 12-22: "too many rows / text"): Height, Build and Head Size are bars to drag (as the volumes), in their
    // steps and limits, saved at once
    namespace fs = std::filesystem;
    const std::string pref = hotd::test::tempDir("charmaker_bars");
    fs::remove_all(fs::path(pref) / "characters");
    cm::loadLibrary(pref, {});
    CHECK_EQ(cm::newEntry(pref, sample()), 0);
    CharMakerPage page;
    page.prefDir = pref;
    page.openEntry(0);
    page.openSub(CharMakerPage::kSubSize);
    auto row = [&](const char* name) {
        for (const Frontend::Extra& e : page.rows())
            if (e.name == name) return e;
        return Frontend::Extra{};
    };
    const Frontend::Extra h = row("Height");
    CHECK(h.barGet && h.barSet);
    CHECK_EQ(h.barMax, cm::kHeightMax - cm::kHeightMin);
    CHECK_EQ(h.barStep, 5);
    CHECK_EQ(h.barGet(), 108 - cm::kHeightMin);   // (sample(): 108)
    h.barSet(0);
    CHECK_EQ(cm::library().list[0].preset.height, cm::kHeightMin);
    h.barSet(12);   // (between steps: the nearest, 10)
    CHECK_EQ(cm::library().list[0].preset.height, cm::kHeightMin + 10);
    h.barSet(100000);   // (past the end: the most)
    CHECK_EQ(cm::library().list[0].preset.height, cm::kHeightMax);
    const Frontend::Extra hd = row("Head Size");
    CHECK(hd.barGet && hd.barSet && hd.barStep == 10 && hd.barMax == cm::kHeadMax - cm::kHeadMin);
    CHECK(row("Build").barGet && row("Build").barSet);
    CHECK(cm::deleteEntry(0));
    cm::loadLibrary(pref, {});
}

// user 2027-01-01 ("sophie shoes doesnt change color with her bottoms color"): her red shoes take the Bottom color, her
// stockings and the men's shoes do not
TEST(charmaker, sophies_shoes_take_the_bottom_color)
{
    auto bottom = [](int type, int cls) {
        hotd::DrawItem d;
        d.charMode = 3;
        cm::partColors(type, cls, false, d);
        return (d.charMode & 2) != 0;
    };
    for (int type : {34, 67}) {
        CHECK(bottom(type, 14) && bottom(type, 15) && bottom(type, 10));
        CHECK(!bottom(type, 12) && !bottom(type, 13));
    }
    for (int type : {2, 13, 60}) CHECK(!bottom(type, 14) && !bottom(type, 15));
}

TEST(charmaker, skin_only_where_it_shows)
{
    // maker2 (colors landed patchy: Dr. Curien's beige coat, Rogan's grey suit, Sophie's stockings and the lab coats' waist
    // took the skin color or none): the skin test on a person's head, hands and Sophie's open collar only; the waist (class
    // 0) takes the top's color; the Creature group keeps the test everywhere
    for (const cm::Body& b : cm::bodies()) {
        const bool creature = b.group == cm::kCreature;
        for (int cls = 0; cls <= 16; ++cls) {
            const bool want = creature || cls == 1 || cls == 6 || cls == 7 || (cls == 8 && (b.type == 34 || b.type == 67));
            CHECK_EQ(cm::partShowsSkin(b.type, cls), want);
        }
    }
    CHECK(!cm::partShowsSkin(60, 8) && !cm::partShowsSkin(60, 2));   // (Dr. Curien's coat: chest, arms)
    CHECK(!cm::partShowsSkin(2, 0) && !cm::partShowsSkin(2, 10));    // (Rogan's suit: the waist, the legs)
    CHECK(!cm::partShowsSkin(34, 10) && !cm::partShowsSkin(34, 12)); // (Sophie's stockings)
    CHECK_EQ(cm::otherTint(0), int(cm::kTintTop));   // (the waist)
    CHECK_EQ(cm::otherTint(1), int(cm::kTintHair));
    CHECK_EQ(cm::otherTint(8), int(cm::kTintTop));
    CHECK_EQ(cm::otherTint(6), int(cm::kTintTop));
    CHECK_EQ(cm::otherTint(10), int(cm::kTintBottom));
    CHECK_EQ(cm::otherTint(14), int(cm::kTintBottom));
}
