// modsfolder (2026-12-19): the game folder's mods\<category>\<mod>\ (the category gives the type when there is no mod.ini; a new
// mod is On, a turned-off one stays off, the shipped mods keep their defaults), the mods log (a good mod, a broken file, an
// unknown file, a conflict), the crash attribution, and languages\ (override, a new language, a malformed file)
#include "check.h"

#include "assets/mod_log.h"
#include "assets/mod_audio.h"
#include "assets/mods.h"
#include "game/lang.h"
#include "game/launcher.h"
#include "game/menu_pages.h"
#include "util/crash_log.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;
using namespace hotd;

namespace {
const ModPack* byId(const std::vector<ModPack>& v, const std::string& id)
{
    for (const ModPack& p : v)
        if (p.id == id) return &p;
    return nullptr;
}
void put(const fs::path& f, const std::string& text)
{
    fs::create_directories(f.parent_path());
    std::ofstream(f, std::ios::binary) << text;
}
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
} // namespace

TEST(modsfolder, category_gives_the_type_without_a_mod_ini)
{
    const fs::path root = test::tempDir("mf_categories");
    fs::create_directories(root / "textures" / "pics" / "textures");
    fs::create_directories(root / "sounds" / "boom" / "sounds");
    fs::create_directories(root / "maps" / "yard");
    fs::create_directories(root / "characters" / "crew");
    fs::create_directories(root / "gameplay" / "nothing");   // (no mod.ini: needs one)
    put(root / "gameplay" / "wild" / "mod.ini", "[mod]\nname = Wild\ntype = ragdoll\ndefault = off\n");
    put(root / "textures" / "named" / "mod.ini", "[mod]\nname = Has An Ini\ntype = textures\n");
    put(root / "Other" / "mod.ini", "[mod]\nname = Straight In\n");   // (a mod straight in mods\: its mod.ini says what it is)
    modlog::clear();
    const auto v = findModPacks({ModRoot{root.string(), true}});
    const ModPack* a = byId(v, "pics");
    if (CHECK(a)) {
        CHECK_EQ(a->type, std::string("textures"));
        CHECK_EQ(a->category, std::string("textures"));
        CHECK(a->defaultOn);
        CHECK_EQ(a->name, std::string("pics"));
        CHECK(!a->hasIni);
    }
    if (const ModPack* b = byId(v, "boom")) CHECK_EQ(b->type, std::string("textures"));
    else CHECK(false);
    if (const ModPack* c = byId(v, "yard")) CHECK_EQ(c->type, std::string("arena"));
    else CHECK(false);
    if (const ModPack* d = byId(v, "crew")) CHECK_EQ(d->type, std::string("character"));
    else CHECK(false);
    CHECK(!byId(v, "nothing"));   // (gameplay: needs a mod.ini)
    if (const ModPack* w = byId(v, "wild")) {
        CHECK_EQ(w->type, std::string("ragdoll"));
        CHECK(!w->defaultOn);
    } else CHECK(false);
    if (const ModPack* n = byId(v, "named")) CHECK_EQ(n->name, std::string("Has An Ini"));
    else CHECK(false);
    CHECK(byId(v, "Other"));
    bool said = false;
    for (const std::string& p : modlog::problems()) said |= has(p, "nothing") && has(p, "needs a mod.ini");
    CHECK_MSG(said, "a gameplay mod without a mod.ini is said in the problems");
}

TEST(modsfolder, new_mods_on_turned_off_stay_off_shipped_defaults)
{
    const fs::path root = test::tempDir("mf_state");
    fs::create_directories(root / "textures" / "fresh");
    fs::create_directories(root / "textures" / "old");
    const auto v = findModPacks({ModRoot{root.string(), true}});
    game::LaunchConfig c;
    auto on = [&](const std::string& id) {
        for (const auto& [p, o] : game::modOrder(c, v))
            if (p->id == id) return o;
        return false;
    };
    CHECK(on("fresh"));   // (a newly dropped mod is On)
    CHECK(on("old"));
    c.modsOff.push_back("old");   // (the player switched it off: launcher.ini modsoff=)
    CHECK(on("fresh"));
    CHECK(!on("old"));
    fs::create_directories(root / "textures" / "later");   // (dropped after that: On; the off one stays off)
    const auto v2 = findModPacks({ModRoot{root.string(), true}});
    bool later = false, old = true;
    for (const auto& [p, o] : game::modOrder(c, v2)) {
        if (p->id == "later") later = o;
        if (p->id == "old") old = o;
    }
    CHECK(later);
    CHECK(!old);
    // the shipped mods (mods\<category>\): every one keeps the default it had in data\mods (off), and the same ids are there
    const auto shipped = findMods({ModRoot{(fs::path(test::sourceDir()) / "mods").string(), true}});
    for (const char* id : {"big-head", "example", "example-arena", "example-audio", "example-character", "example-model",
                           "example-typewriter", "hermit-head", "ragdoll", "rainbow-blood"}) {
        const ModPack* p = byId(shipped, id);
        if (CHECK_MSG(p, id)) {
            CHECK_MSG(!p->defaultOn, std::string(id) + " is off by default");
            CHECK_MSG(!p->builtin, std::string(id) + " comes from its folder");
        }
    }
}

TEST(modsfolder, log_lists_changes_and_problems)
{
    const fs::path root = test::tempDir("mf_log");
    // a good mod: a texture and a model; a second mod changing the same texture (a conflict); a mod with problems
    put(root / "textures" / "alpha" / "textures" / "world_p0517.png", "not really a picture");
    put(root / "textures" / "beta" / "textures" / "world_p0517.png", "not really a picture");
    put(root / "textures" / "broken" / "mod.ini", "[mod]\nname = Broken\nbogus = 1\nformat = 9\n[strange]\nx = y\njust words\n");
    put(root / "textures" / "broken" / "textures" / "pic.jpg", "x");
    put(root / "textures" / "broken" / "notes.xyz", "x");
    put(root / "sounds" / "loud" / "sounds" / "cue30.wav", "x");
    fs::create_directories(root / "odd-category" / "thing");   // (unknown category, no mod.ini)
    put(root / "stray.dat", "x");
    modlog::clear();
    const auto v = findModPacks({ModRoot{root.string(), true}});
    std::vector<std::pair<const ModPack*, bool>> order;
    for (const ModPack& p : v) order.push_back({&p, true});
    const std::string log = modlog::buildLog(order, {"x.txt: language \"x\", 3 texts"});
    CHECK(has(log, "[alpha]  ON"));
    CHECK(has(log, "texture p0517"));
    CHECK(has(log, "CONFLICT: texture p0517"));
    CHECK(has(log, "wins (priority)"));
    CHECK(has(log, "sound cue30"));
    CHECK(has(log, "PROBLEM:  mod.ini line"));                       // the bogus key
    CHECK(has(log, "bogus"));
    CHECK(has(log, "format = 9"));                                    // newer than this game reads
    CHECK(has(log, "[strange]"));                                     // unknown section
    CHECK(has(log, "notes.xyz"));                                     // a file the game does not use
    CHECK(has(log, "pic.jpg"));                                       // not a texture file
    CHECK(has(log, "odd-category"));                                  // unknown category, in the general problems
    CHECK(has(log, "stray.dat"));                                     // a stray file
    CHECK(has(log, "Languages (languages\\)"));
    CHECK(has(log, "Summary: 4 mods"));
    CHECK(!has(log, "Summary: 4 mods, 0 problems"));
    // the writer: mods.log, the run before kept as mods.prev.log (once per run)
    const std::string dir = test::tempDir("mf_logdir") + "/";
    put(fs::path(dir) / "mods.log", "the last run");
    CHECK(modlog::writeLog(dir, log));
    CHECK(fs::exists(fs::path(dir) / "mods.prev.log"));
    std::ifstream in(fs::path(dir) / "mods.log");
    std::string first;
    std::getline(in, first);
    CHECK(has(first, "mods log"));
}

TEST(modsfolder, notes_are_info_lines_not_problems)
{
    ModPack p;
    p.id = "riggy";
    p.name = "Riggy";
    p.type = "character";
    modlog::clear();
    modlog::note("mods: riggy: rig: a.glb: 20 joints, 900 triangles (the match report)");
    modlog::note("mods: riggy: rig:   ; 12 rigidly skinned corners blended toward the chest / hips");
    modlog::note("mods: nobody-knows: a note no mod owns");
    modlog::warn("mods: riggy: rig: b.glb: the file has no clip of that name");
    std::vector<std::pair<const ModPack*, bool>> order{{&p, true}};
    const std::string log = modlog::buildLog(order, {});
    CHECK(has(log, "INFO:     rig: a.glb: 20 joints"));
    CHECK(has(log, "INFO:     rig:   ; 12 rigidly skinned"));
    CHECK(has(log, "Other notes:"));
    CHECK(has(log, "INFO:     nobody-knows: a note no mod owns"));
    CHECK(has(log, "PROBLEM:  rig: b.glb"));
    CHECK(!has(log, "PROBLEM:  rig: a.glb"));
    CHECK(has(log, "Summary: 1 mod, 1 problem, 3 notes"));
    CHECK_EQ(modlog::problemCount(), 1);
    CHECK_EQ(int(modlog::problemsFor(p).size()), 1);   // (the Mods page's flag counts problems only)
    CHECK_EQ(int(modlog::notesFor(p).size()), 2);
    modlog::clear();
    CHECK(modlog::notes().empty());
}

TEST(modsfolder, broken_picture_falls_back_and_is_logged)
{
    const fs::path root = test::tempDir("mf_png");
    put(root / "textures" / "bad" / "textures" / "world_p0517.png", "this is not a PNG");
    modlog::clear();
    auto v = findModPacks({ModRoot{root.string(), true}});
    if (!CHECK_EQ(v.size(), size_t(1))) return;
    modlog::setKnownMods(v);
    TexturePacks tp;
    tp.setActive(v);
    CHECK(!tp.loadImage(v[0].pngs.begin()->second));   // (no picture: the game's own is used)
    const auto probs = modlog::problemsFor(v[0]);
    bool said = false;
    for (const std::string& s : probs) said |= has(s, "world_p0517.png") && has(s, "own picture");
    CHECK_MSG(said, "the failed picture is a problem of its mod");
    // and the crash report names the mod whose file was loaded last
    const std::string note = util::crashAssetNote();
    CHECK(has(note, "bad"));
    CHECK(has(note, "world_p0517.png"));
    CHECK(has(note, "Try turning off the mod"));
}

TEST(modsfolder, crash_attribution_names_the_mod)
{
    const fs::path root = test::tempDir("mf_crash");
    put(root / "models" / "mesh" / "models" / "x_o0a23.obj", "v 0 0 0");
    const auto v = findModPacks({ModRoot{root.string(), true}});
    modlog::setKnownMods(v);
    util::setCrashAsset(nullptr, nullptr, false);
    {
        modlog::AssetScope scope((root / "models" / "mesh" / "models" / "x_o0a23.obj").string());
        const std::string during = util::crashAssetNote();
        CHECK(has(during, "was being loaded"));
        CHECK(has(during, "Mod: mesh"));
        CHECK(has(during, "turning off the mod \"mesh\""));
    }
    const std::string after = util::crashAssetNote();   // (the last one stays)
    CHECK(has(after, "Mod: mesh"));
    CHECK(has(after, "last mod file"));
    {
        modlog::AssetScope other("C:/somewhere/else/file.png");   // (not a mod's file: nothing changes)
        CHECK(has(util::crashAssetNote(), "Mod: mesh"));
    }
}

TEST(modsfolder, languages_folder_override_new_and_malformed)
{
    const fs::path root = test::tempDir("mf_lang");
    put(root / "languages" / "ko.txt", "lang.name = Korean fixed\nOptions = FIXED\n");              // a shipped code: replaces it
    put(root / "data" / "lang" / "ko.txt", "lang.name = Old\nOptions = OLD\n");                      // (the old place: after languages\)
    put(root / "languages" / "th.txt", "# a new language\nlang.name = Thai\nOptions = THAI\n");
    put(root / "languages" / "bad.txt", std::string("this line has no equals\n\xff\xfe\x01 = \nstill nothing\n=x\n"));
    put(root / "languages" / "empty.txt", "");
    put(root / "languages" / "ko.all.txt", "lang.name = export\n");
    put(root / "languages" / "README.md", "not a language");
    const std::vector<std::string> before = lang::dataDirs();
    const std::string was = lang::code();
    lang::setDataDirs({root.string()});
    bool ko = false, th = false, bad = false, empty = false, readme = false, dotted = false;
    for (const lang::Info& i : lang::available()) {
        if (i.code == "ko") ko = i.name == "Korean fixed";
        if (i.code == "th") th = i.name == "Thai";
        if (i.code == "bad") bad = true;
        if (i.code == "empty") empty = true;
        if (i.code == "README" || i.code == "readme") readme = true;
        if (i.code.find('.') != std::string::npos) dotted = true;
    }
    CHECK_MSG(ko, "a file with a shipped code replaces it (and wins over data\\lang)");
    CHECK_MSG(th, "a new code is a new language");
    CHECK(bad);
    CHECK(empty);
    CHECK(!readme);
    CHECK(!dotted);
    std::string err;
    CHECK(lang::set("th", &err));
    CHECK_EQ(lang::tr("Options"), std::string("THAI"));
    CHECK_EQ(lang::tr("Something not translated"), std::string("Something not translated"));   // (English)
    CHECK(lang::set("ko", &err));
    CHECK_EQ(lang::tr("Options"), std::string("FIXED"));
    CHECK(lang::set("bad", &err));      // (a malformed file: no crash, English where it has nothing)
    CHECK_EQ(lang::tr("Options"), std::string("Options"));
    CHECK(lang::set("empty", &err));
    CHECK_EQ(lang::tr("Options"), std::string("Options"));
    const std::vector<std::string> rep = lang::report();
    std::string all;
    for (const std::string& l : rep) all += l + "\n";
    CHECK(has(all, "bad.txt"));
    CHECK(has(all, "not key = text"));
    CHECK(has(all, "PROBLEM"));
    CHECK(has(all, "empty.txt"));
    lang::setDataDirs({root.string(), root.string()});   // (the same folder twice, e.g. the package as the root and as the exe's parent: no file is "taken")
    std::string twice;
    for (const std::string& l : lang::report()) twice += l + "\n";
    size_t taken = 0;   // (only the old data\lang\ko.txt is taken, by languages\ko.txt: not every file twice)
    for (size_t at = twice.find("is taken by"); at != std::string::npos; at = twice.find("is taken by", at + 1)) ++taken;
    CHECK_MSG(taken == 1, twice);
    lang::setDataDirs(before);
    lang::set(was);
}

TEST(modsfolder, mod_packs_members_switch_as_a_unit_and_conflicts_follow_the_order)
{
    const fs::path root = test::tempDir("mf_pack");
    put(root / "packs" / "MyPack" / "pack.ini", "[pack]\nname = HOTD 2 in HOTD 1\nauthor = me\norder = b, a\nformat = 1\n");
    put(root / "packs" / "MyPack" / "textures" / "a" / "textures" / "world_p0517.png", "x");
    put(root / "packs" / "MyPack" / "sounds" / "b" / "sounds" / "cue30.wav", "x");
    fs::create_directories(root / "packs" / "MyPack" / "gameplay" / "no-ini");   // (a member that needs a mod.ini)
    put(root / "textures" / "single" / "textures" / "world_p0517.png", "x");      // (the same texture as member a)
    modlog::clear();
    const auto v = findModPacks({ModRoot{root.string(), true}});
    const ModPack* pack = byId(v, "MyPack");
    if (!CHECK(pack)) return;
    CHECK_EQ(pack->type, std::string("pack"));
    CHECK_EQ(pack->name, std::string("HOTD 2 in HOTD 1"));
    CHECK_EQ(pack->members.size(), size_t(2));
    if (pack->members.size() == 2) {   // pack.ini's order: b, then a
        CHECK_EQ(pack->members[0], std::string("MyPack/b"));
        CHECK_EQ(pack->members[1], std::string("MyPack/a"));
    }
    const ModPack* a = byId(v, "MyPack/a");
    if (CHECK(a)) CHECK_EQ(a->parent, std::string("MyPack"));
    auto stateOf = [&](const game::LaunchConfig& c, const std::string& id) {
        for (const auto& [p, on] : game::modOrder(c, v))
            if (p->id == id) return on;
        return false;
    };
    game::LaunchConfig c;
    CHECK(stateOf(c, "MyPack") && stateOf(c, "MyPack/a") && stateOf(c, "MyPack/b") && stateOf(c, "single"));   // (new: all On)
    // the rows: one for the pack, none for its members
    for (const auto& [p, on] : game::modOrderTop(c, v)) CHECK_MSG(p->parent.empty(), p->id);
    // a member switched off inside the pack: only that one
    c.modsOff = {"MyPack/a"};
    CHECK(stateOf(c, "MyPack") && !stateOf(c, "MyPack/a") && stateOf(c, "MyPack/b"));
    // saving the top-level order keeps what is saved about the members
    game::modStoreOrder(c, game::modOrderTop(c, v));
    CHECK(std::find(c.modsOff.begin(), c.modsOff.end(), "MyPack/a") != c.modsOff.end());
    // the whole pack off: every member off, and on again: the member that was off stays off
    c.modsOn.erase(std::remove(c.modsOn.begin(), c.modsOn.end(), std::string("MyPack")), c.modsOn.end());   // (what the Mods page does: Off is saved in modsoff=)
    c.modsOff.push_back("MyPack");
    CHECK(!stateOf(c, "MyPack") && !stateOf(c, "MyPack/a") && !stateOf(c, "MyPack/b"));
    c.modsOff.erase(std::remove(c.modsOff.begin(), c.modsOff.end(), std::string("MyPack")), c.modsOff.end());
    CHECK(stateOf(c, "MyPack/b") && !stateOf(c, "MyPack/a"));
    // the conflict (texture p0517: member a and the single mod): the one first in the order wins; the log names pack > mod
    c.modsOff.clear();
    c.modsOn.clear();
    std::vector<std::pair<const ModPack*, bool>> order = game::modOrder(c, v);   // (pack, its members, then single)
    std::string log = modlog::buildLog(order, {});
    CHECK(has(log, "[HOTD 2 in HOTD 1 > a]"));
    CHECK(has(log, "members:  MyPack/b, MyPack/a"));
    CHECK(has(log, "CONFLICT: texture p0517: MyPack/a wins (priority), single is not used for it"));
    c.modsOn = {"single", "MyPack"};   // (the single mod above the pack)
    order = game::modOrder(c, v);
    log = modlog::buildLog(order, {});
    CHECK(has(log, "CONFLICT: texture p0517: single wins (priority), MyPack/a is not used for it"));
    bool noIni = false;   // (the gameplay member without a mod.ini is said, by pack and mod)
    for (const std::string& p : modlog::problems()) noIni |= has(p, "MyPack/no-ini") && has(p, "needs a mod.ini");
    CHECK(noIni);
    // a crash while a member's file loads names pack > mod
    modlog::setKnownMods(v);
    {
        modlog::AssetScope scope((root / "packs" / "MyPack" / "textures" / "a" / "textures" / "world_p0517.png").string());
        CHECK(has(util::crashAssetNote(), "Mod: MyPack > a"));
    }
}

// bossopt (user 12-22: each boss: HOTD1's model or HOTD2's): the option "none" (no member on: the game's own model) and labels =
// (the shown names, translated by the language files); none is in several groups at once
TEST(modsfolder, pack_choice_none_option_and_labels)
{
    const fs::path root = test::tempDir("mf_choice_none");
    const fs::path pk = root / "packs" / "Bosses";
    put(pk / "pack.ini",
        "[pack]\nname = Bosses\n"
        "[choice.hermit]\nlabel = The Hermit\noptions = none, hermit-recap, hermit-rig\nlabels = HOTD1 Model, HOTD2 Recap Model, HOTD2 Recap Rig\n"
        "default = hermit-recap\n"
        "[choice.curien]\nlabel = Dr. Curien\noptions = none, curien-recap\nlabels = HOTD1 Model, HOTD2 Recap Model\ndefault = none\n");
    for (const char* m : {"hermit-recap", "hermit-rig", "curien-recap"}) put(pk / "models" / m / "models" / "x_o0a23.obj", "v 0 0 0");
    modlog::clear();
    const auto v = findModPacks({ModRoot{root.string(), true}});
    const ModPack* pack = byId(v, "Bosses");
    if (!CHECK(pack)) return;
    CHECK_EQ(pack->choices.size(), size_t(2));   // (none in both groups does not make the second a "member in two groups")
    if (pack->choices.size() != 2) return;
    const ModPack::Choice& h = pack->choices[0];
    CHECK_EQ(h.optionIds.size(), size_t(3));
    CHECK_EQ(h.optionNames.size(), size_t(3));
    if (h.optionNames.size() == 3) {
        CHECK_EQ(h.optionNames[0], std::string("HOTD1 Model"));
        CHECK_EQ(h.optionNames[1], std::string("HOTD2 Recap Model"));
        CHECK_EQ(h.optionNames[2], std::string("HOTD2 Recap Rig"));
        CHECK(h.optionIds[0].empty());
    }
    CHECK_EQ(h.defId, std::string("Bosses/hermit-recap"));
    CHECK(pack->choices[1].defId.empty());   // default = none
    for (const std::string& p : modlog::problems()) CHECK_MSG(!has(p, "Bosses"), p.c_str());
    game::LaunchConfig c;
    auto on = [&](const std::string& id) {
        for (const auto& [p, o] : game::modOrder(c, v))
            if (p->id == id) return o;
        return false;
    };
    // the defaults: the Hermit's recap model; Curien's none = no Curien member on
    CHECK(on("Bosses/hermit-recap") && !on("Bosses/hermit-rig") && !on("Bosses/curien-recap"));
    // HOTD1 Model chosen: every member of the group off; the other group as it was
    c.modSettings["Bosses.choice.hermit"] = "HOTD1 Model";
    CHECK(!on("Bosses/hermit-recap") && !on("Bosses/hermit-rig"));
    c.modSettings["Bosses.choice.curien"] = "HOTD2 Recap Model";
    CHECK(on("Bosses/curien-recap") && !on("Bosses/hermit-recap"));
    // the page's row: the label and the shown names, stepped by a click (HOTD1 Model -> HOTD2 Recap Model)
    const auto rows = game::menuModSettingRows(c, *pack, nullptr, &v);
    size_t row = rows.size();
    for (size_t i = 0; i < rows.size(); ++i)
        if (rows[i].name == "The Hermit") row = i;
    if (CHECK(row < rows.size())) {
        CHECK(!rows[row].raw);   // (the label goes through the language files)
        CHECK_EQ(rows[row].value(), std::string("HOTD1 Model"));
        rows[row].click();
        CHECK(on("Bosses/hermit-recap") && !on("Bosses/hermit-rig"));
    }
}

TEST(modsfolder, pack_choices_switch_the_others_off_and_survive_a_restart)
{
    const fs::path root = test::tempDir("mf_choice");
    const fs::path pk = root / "packs" / "Choose";
    put(pk / "pack.ini",
        "[pack]\nname = Choose\n"
        "[choice.players]\nlabel = Players\noptions = james, kate, rogan\ndefault = james\n"
        "[choice.magician]\nlabel = Magician\noptions = magician-remake, magician-hotd2\ndefault = magician-remake\n"
        "[choice.broken]\noptions = james, nothing-here\n");
    for (const char* m : {"james", "kate", "rogan"}) put(pk / "models" / m / "models" / "x_o0a23.obj", "v 0 0 0");
    for (const char* m : {"magician-remake", "magician-hotd2"}) put(pk / "models" / m / "models" / "y_o0b23.obj", "v 0 0 0");
    put(pk / "sounds" / "extra" / "sounds" / "cue30.wav", "x");   // (in no group: plain on / off)
    modlog::clear();
    const auto v = findModPacks({ModRoot{root.string(), true}});
    const ModPack* pack = byId(v, "Choose");
    if (!CHECK(pack)) return;
    CHECK_EQ(pack->choices.size(), size_t(2));   // (the broken group, with one real option, is not used and is said)
    CHECK_EQ(pack->settings.size(), size_t(2));
    bool said = false;
    for (const std::string& p : modlog::problems()) said |= has(p, "choice.broken");
    CHECK(said);
    game::LaunchConfig c;
    auto on = [&](const game::LaunchConfig& cc, const std::string& id) {
        for (const auto& [p, o] : game::modOrder(cc, v))
            if (p->id == id) return o;
        return false;
    };
    // the defaults: James and the remake's Magician, and the plain member
    CHECK(on(c, "Choose/james") && !on(c, "Choose/kate") && !on(c, "Choose/rogan"));
    CHECK(on(c, "Choose/magician-remake") && !on(c, "Choose/magician-hotd2") && on(c, "Choose/extra"));
    // choosing Kate (the setting the pack's page changes) turns the others of that group off, the other group alone
    c.modSettings["Choose.choice.players"] = "kate";
    CHECK(!on(c, "Choose/james") && on(c, "Choose/kate") && !on(c, "Choose/rogan"));
    CHECK(on(c, "Choose/magician-remake"));
    // a member's own modsoff= does not matter inside a group; the pack off: every member off
    c.modsOff.push_back("Choose/kate");
    CHECK(on(c, "Choose/kate"));
    c.modsOff.clear();
    c.modsOff.push_back("Choose");
    CHECK(!on(c, "Choose/kate") && !on(c, "Choose/extra"));
    c.modsOff.clear();
    // a restart: launcher.ini saved and read again keeps the choice
    const std::string ini = test::tempDir("mf_choice_ini") + "/launcher.ini";
    c.save(ini);
    game::LaunchConfig again;
    CHECK(again.load(ini));
    CHECK(on(again, "Choose/kate") && !on(again, "Choose/james"));
    // an unknown value falls back to the default
    again.modSettings["Choose.choice.players"] = "someone who left";
    CHECK(on(again, "Choose/james"));
    // the log: the choice, the others
    const std::vector<std::string> lines = game::packChoiceLines(c, *pack);
    bool kate = false;
    for (const std::string& l : lines) kate |= has(l, "Players: kate") || has(l, "Players: Kate");
    CHECK(kate);
    // the pack's page rows: the group at the top (a row "Players"), its members not listed again
    const auto rows = game::menuModSettingRows(c, *pack, nullptr, &v);
    size_t players = rows.size(), jamesRow = rows.size();
    for (size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].name == "Players") players = i;
        if (rows[i].name.rfind("james", 0) == 0) jamesRow = i;
    }
    CHECK(players < rows.size() && players <= 2);
    CHECK_MSG(jamesRow == rows.size(), "a member of a choice group has no row of its own");
    if (players < rows.size()) {
        CHECK_EQ(rows[players].value(), std::string("kate"));
        rows[players].click();   // (the next option)
        CHECK(on(c, "Choose/rogan") && !on(c, "Choose/kate"));
    }
}

TEST(modsfolder, languages_custom_overrides_the_shipped_file_and_is_made_by_the_game)
{
    const fs::path root = test::tempDir("mf_custom");
    put(root / "languages" / "th.txt", "lang.name = Thai\nOptions = SHIPPED\n");
    put(root / "languages" / "custom" / "th.txt", "lang.name = Thai (mine)\nOptions = CUSTOM\n");   // (the player's copy, fixed)
    put(root / "languages" / "custom" / "mine.txt", "lang.name = Mine\nOptions = MINE\n");
    const std::vector<std::string> before = lang::dataDirs();
    const std::string was = lang::code();
    lang::setDataDirs({root.string()});
    std::string err;
    CHECK(lang::set("th", &err));
    CHECK_EQ(lang::tr("Options"), std::string("CUSTOM"));   // (custom\th.txt, not the shipped one)
    CHECK_EQ(lang::displayName("th"), std::string("Thai (mine)"));
    CHECK(lang::set("mine", &err));
    CHECK_EQ(lang::tr("Options"), std::string("MINE"));
    int th = 0;
    for (const lang::Info& i : lang::available()) th += i.code == "th";
    CHECK_EQ(th, 1);   // (listed once)
    // the shipped file is untouched (an update may replace it; custom\ it never does), custom\ made with its README
    fs::remove_all(root / "languages" / "custom");
    lang::ensureCustomFolder();
    CHECK(fs::exists(root / "languages" / "custom" / "README.md"));
    CHECK(lang::set("th", &err));
    CHECK_EQ(lang::tr("Options"), std::string("SHIPPED"));
    lang::setDataDirs(before);
    lang::set(was);
}

// files a mod.ini key names are not "unknown": a [character]'s cries (no cue / code ID in their names) and a rig's attach folder
TEST(modsfolder, files_a_mod_ini_key_names_are_not_problems)
{
    const fs::path root = test::tempDir("mf_named");
    const fs::path m = root / "characters" / "wings";
    put(m / "mod.ini", "[character]\nname = Wings\nrig = wings.glb\nhurt_sound = james_hurt1.wav, james_hurt2.wav\ndeath_sound = james_die.wav\nattach.head = parts\\halo.glb\n");
    put(m / "wings.glb", "x");
    put(m / "parts" / "halo.glb", "x");
    put(m / "sounds" / "james_hurt1.wav", "x");
    put(m / "sounds" / "james_hurt2.wav", "x");
    put(m / "sounds" / "james_die.wav", "x");
    put(m / "sounds" / "stray.wav", "x");   // (named by nothing: still said)
    put(m / "extra" / "other.glb", "x");    // (a folder nothing names: still said)
    modlog::clear();
    const auto v = findModPacks({ModRoot{root.string(), true}});
    CHECK_EQ(int(v.size()), 1);
    CHECK_EQ(int(v[0].chars.size()), 1);
    std::vector<std::string> ref;
    for (const auto& c : v[0].chars) {
        ref.insert(ref.end(), c.hurt.begin(), c.hurt.end());
        ref.push_back(c.death);
    }
    CHECK_EQ(int(ref.size()), 3);
    setModAudioDirs({m.string()}, ref);
    bool hurt = false, die = false, stray = false, parts = false, extra = false;
    for (const std::string& l : modlog::problems()) {
        hurt |= has(l, "james_hurt");
        die |= has(l, "james_die");
        stray |= has(l, "stray.wav");
        parts |= has(l, "parts");
        extra |= has(l, "extra");
    }
    CHECK(!hurt && !die && !parts);
    CHECK(stray && extra);
    setModAudioDirs({});
}

// launchqa (QA 12-22 #L4, the ready copy's mods.log: 38 x "<NAME>.wav: no ID in the name", 1 x "jukebox: not something this game
// version uses"): a pack whose music member has a jukebox\ folder (the Jukebox's own songs, songs.ini) next to its music\ tracks.
// The audio folders are the members' own, never the pack's (the pack's music\ is the members' category folder); the jukebox\
// songs are no track and no problem; an Off member's songs are not used
TEST(modsfolder, pack_music_member_jukebox_folder_is_no_problem)
{
    const fs::path root = test::tempDir("mf_jukebox");
    const fs::path pk = root / "packs" / "P2";
    put(pk / "pack.ini", "[pack]\nname = P2\nformat = 1\n");
    put(pk / "music" / "songs" / "mod.ini", "[mod]\nname = Songs\ntype = music\n");
    put(pk / "music" / "songs" / "music" / "track03_Chapter_1.wav", "x");
    put(pk / "music" / "songs" / "jukebox" / "songs.ini", "[songs]\nBOSS = Boss\n");
    put(pk / "music" / "songs" / "jukebox" / "BOSS.wav", "x");
    put(pk / "music" / "songs" / "jukebox" / "ADV_AR.wav", "x");
    modlog::clear();
    const auto v = findModPacks({ModRoot{root.string(), true}});
    const ModPack* pack = byId(v, "P2");
    const ModPack* songs = byId(v, "P2/songs");
    if (!CHECK(pack && songs)) return;
    const std::vector<std::string> dirs = modAudioDirsOf(v);
    CHECK(std::find(dirs.begin(), dirs.end(), pack->dir) == dirs.end());
    CHECK(std::find(dirs.begin(), dirs.end(), songs->dir) != dirs.end());
    setModAudioDirs(dirs);
    CHECK_EQ(fs::path(modMusicFile(3)).filename().string(), std::string("track03_Chapter_1.wav"));
    for (const std::string& l : modlog::problems())
        CHECK_MSG(!has(l, "BOSS.wav") && !has(l, "ADV_AR.wav") && !has(l, "jukebox"), l);
    CHECK_EQ(modlog::problemCount(), 0);
    // the member Off (only the pack itself On): no song from it
    std::vector<ModPack> onlyPack;
    for (const ModPack& p : v) if (p.id == "P2") onlyPack.push_back(p);
    setModAudioDirs(modAudioDirsOf(onlyPack));
    CHECK(modMusicFile(3).empty());
    setModAudioDirs({});
}

TEST(modsfolder, hud_layouts_clash_by_piece)
{
    // two On mods with a hud.ini each: their pieces are laid together, so only a piece both change is a conflict (12-23: HOTD2's
    // HUD and its title logo were said to be one)
    namespace fs = std::filesystem;
    const fs::path root = test::tempDir("mods_hudini");
    auto mod = [&](const char* id, const char* ini) {
        fs::create_directories(root / id / "hud");
        std::ofstream(root / id / "mod.ini") << "[mod]\nname = " << id << "\ntype = textures\n";
        std::ofstream(root / id / "hud" / "hud.ini") << ini;
    };
    mod("layout", "[s036]\nscale = 2\n");
    mod("logo", "[s027]\nx = -8\n");
    auto log = [&]() {
        const std::vector<ModPack> v = findMods({root.string()});
        std::vector<std::pair<const ModPack*, bool>> order;
        for (const ModPack& p : v)
            if (p.id == "layout" || p.id == "logo") order.push_back({&p, true});
        CHECK_EQ(order.size(), size_t(2));
        return modlog::buildLog(order, {});
    };
    CHECK(log().find("CONFLICT") == std::string::npos);
    mod("logo", "[s027]\nx = -8\n[s036]\nscale = 3\n");
    const std::string both = log();
    CHECK(both.find("CONFLICT: hud.ini [s036]") != std::string::npos);
    CHECK(both.find("CONFLICT: hud.ini [s027]") == std::string::npos);
}

// the example mods are one entry of the Mods page (user 2026-12-28); each keeps its id, its folder and its own switch
TEST(modsfolder, examples_are_one_pack)
{
    const auto shipped = findMods({ModRoot{(fs::path(test::sourceDir()) / "mods").string(), true}});
    const ModPack* pk = byId(shipped, "example-mods");
    CHECK(pk != nullptr);
    if (!pk) return;
    CHECK_EQ(pk->members.size(), size_t(8));
    game::LaunchConfig c;
    int rows = 0;
    for (const auto& [p, on] : game::modOrderTop(c, shipped)) rows += p->id.rfind("example", 0) == 0;
    CHECK_EQ(rows, 1);
    auto on = [&](const char* id) {
        for (const auto& [p, o] : game::modOrder(c, shipped))
            if (p->id == id) return o;
        return false;
    };
    CHECK(!on("example") && !on("example-model"));
    c.modsOn = {"example-model"};   // (switched on, as before the pack: kept)
    CHECK(on("example-model") && !on("example"));
    CHECK(on("example-mods"));
    game::modStoreOrder(c, game::modOrderTop(c, shipped));   // (the page saving its order keeps it)
    CHECK(on("example-model") && !on("example"));
}
