// Mod rules (2026-12-20; game/mod_rules.h): mod.ini / pack.ini game =, requires =, conflicts =, load_after =, a pack's [uses]
// (the game's own mods switched and set while the pack is on), preview.png, and the asset conflicts per pair (mod_log.h overlaps)
#include "check.h"

#include "assets/mod_log.h"
#include "assets/mods.h"
#include "game/launcher.h"
#include "game/menu_pages.h"
#include "game/mod_rules.h"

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
bool on(const std::vector<std::pair<const ModPack*, bool>>& l, const std::string& id)
{
    for (const auto& [p, o] : l)
        if (p->id == id) return o;
    return false;
}
bool hasIssue(const std::vector<game::ModIssue>& v, game::ModIssue::Kind k, const std::string& other)
{
    return std::any_of(v.begin(), v.end(), [&](const game::ModIssue& i) { return i.kind == k && i.other == other; });
}
} // namespace

TEST(modsfolder, versions_compare_number_by_number)
{
    CHECK_EQ(compareModVersions("1.5.0", "1.5"), 0);
    CHECK_EQ(compareModVersions("1.5.0", "1.6.0"), -1);
    CHECK_EQ(compareModVersions("1.10.0", "1.9.9"), 1);
    CHECK_EQ(compareModVersions("2", "1.99"), 1);
}

TEST(modsfolder, compat_keys_are_read_and_a_newer_game_keeps_the_mod_off)
{
    const fs::path root = test::tempDir("mr_compat");
    put(root / "textures" / "new" / "mod.ini", "[mod]\nname = New\ngame = 1.6.0\nrequires = base, other\nconflicts = rival\nload_after = base\n");
    put(root / "textures" / "old" / "mod.ini", "[mod]\nname = Old\ngame = 1.5\n");
    put(root / "textures" / "old" / "preview.png", "x");
    put(root / "packs" / "P" / "pack.ini", "[pack]\nname = P\ngame = 1.4.0\nconflicts = rival\n");
    put(root / "packs" / "P" / "sounds" / "s" / "sounds" / "cue30.wav", "x");
    modlog::clear();
    setModGameVersion("1.5.0");
    const auto v = findMods({ModRoot{root.string(), true}});
    setModGameVersion("");
    const ModPack* n = byId(v, "new");
    const ModPack* o = byId(v, "old");
    const ModPack* p = byId(v, "P");
    if (!CHECK(n && o && p)) return;
    CHECK_EQ(n->gameMin, std::string("1.6.0"));
    CHECK(n->needs == (std::vector<std::string>{"base", "other"}));
    CHECK(n->conflicts == std::vector<std::string>{"rival"});
    CHECK(n->loadAfter == std::vector<std::string>{"base"});
    CHECK(!n->incompatible.empty());
    CHECK(o->incompatible.empty());
    CHECK(p->incompatible.empty() && p->conflicts == std::vector<std::string>{"rival"});
    CHECK(fs::path(o->preview).filename() == "preview.png");
    CHECK(n->preview.empty());
    bool said = false, unknown = false;
    for (const std::string& l : modlog::problems()) {
        said |= l.find("new") != std::string::npos && l.find("game = 1.6.0") != std::string::npos;
        unknown |= l.find("not a key this game version knows") != std::string::npos;
    }
    CHECK(said);
    CHECK(!unknown);   // (the new keys are known ones)
    game::LaunchConfig c;   // (new is On by default but incompatible: off in effect, said on its page)
    const auto eff = game::modsInEffect(c, v);
    CHECK(!on(eff, "new") && on(eff, "old"));
    CHECK(hasIssue(game::modIssues(c, v, *n), game::ModIssue::kIncompatible, ""));
}

TEST(modsfolder, conflicts_hold_the_lower_mod_off_until_allowed)
{
    const fs::path root = test::tempDir("mr_conflicts");
    put(root / "textures" / "a" / "mod.ini", "[mod]\nname = A\nconflicts = b\n");
    put(root / "textures" / "b" / "mod.ini", "[mod]\nname = B\n");
    put(root / "packs" / "P" / "textures" / "m1" / "mod.ini", "[mod]\nconflicts = m2\n");   // (one pack's own members: never)
    put(root / "packs" / "P" / "textures" / "m2" / "mod.ini", "[mod]\n");
    put(root / "packs" / "P" / "textures" / "m3" / "mod.ini", "[mod]\nconflicts = b\n");    // (a member vs an outside mod: as any)
    modlog::clear();
    const auto v = findModPacks({ModRoot{root.string(), true}});
    game::LaunchConfig c;
    c.modsOn = {"a", "b", "P"};
    std::vector<game::ModHold> held;
    auto eff = game::modsInEffect(c, v, &held);
    CHECK(on(eff, "a") && !on(eff, "b"));
    CHECK(on(eff, "P/m1") && on(eff, "P/m2") && on(eff, "P/m3"));
    CHECK(held.size() == 1 && held[0].mod->id == "b" && held[0].by == "a");
    CHECK(hasIssue(game::modIssues(c, v, *byId(v, "b")), game::ModIssue::kHeld, "a"));
    CHECK(hasIssue(game::modIssues(c, v, *byId(v, "a")), game::ModIssue::kHolds, "b"));
    // b above the pack: the member m3 (it names b) is held, the pack's other members stay on; a is held below b
    c.modsOn = {"b", "P", "a"};
    eff = game::modsInEffect(c, v);
    CHECK(on(eff, "b") && !on(eff, "P/m3") && on(eff, "P/m1") && !on(eff, "a"));
    // allowed: both on, said as allowed; held again when taken back
    c.modsOn = {"a", "b"};
    game::modAllowConflict(c, "b", "a", true);
    eff = game::modsInEffect(c, v);
    CHECK(on(eff, "a") && on(eff, "b"));
    CHECK(hasIssue(game::modIssues(c, v, *byId(v, "b")), game::ModIssue::kAllowed, "a"));
    game::LaunchConfig saved;   // (kept over a restart: launcher.ini modset.)
    const std::string ini = test::tempDir("mr_conflicts_ini") + "/launcher.ini";
    c.save(ini);
    CHECK(saved.load(ini));
    CHECK(on(game::modsInEffect(saved, v), "b"));
    game::modAllowConflict(c, "b", "a", false);
    CHECK(!on(game::modsInEffect(c, v), "b"));
}

TEST(modsfolder, requires_is_said_and_turned_on_and_load_after_places_the_mod)
{
    const fs::path root = test::tempDir("mr_requires");
    put(root / "textures" / "needy" / "mod.ini", "[mod]\nname = Needy\nrequires = base, ghost\nload_after = base\n");
    put(root / "textures" / "base" / "mod.ini", "[mod]\nname = Base\ndefault = off\n");
    put(root / "textures" / "x" / "mod.ini", "[mod]\nname = X\n");
    modlog::clear();
    const auto v = findModPacks({ModRoot{root.string(), true}});
    game::LaunchConfig c;
    auto is = game::modIssues(c, v, *byId(v, "needy"));
    CHECK(hasIssue(is, game::ModIssue::kNeedsOff, "base"));
    CHECK(hasIssue(is, game::ModIssue::kNeedsMissing, "ghost"));
    CHECK(game::modTurnOn(c, v, "base"));
    CHECK(!game::modTurnOn(c, v, "ghost"));
    CHECK(on(game::modsInEffect(c, v), "base"));
    is = game::modIssues(c, v, *byId(v, "needy"));
    CHECK(!hasIssue(is, game::ModIssue::kNeedsOff, "base"));
    // load_after: needy turned on below base: placed above it (it wins where both change the same thing)
    c.modsOn = {"x", "base"};
    c.modsOff = {"needy"};
    auto top = game::modOrderTop(c, v);
    size_t k = 0;
    for (size_t i = 0; i < top.size(); ++i)
        if (top[i].first->id == "needy") k = i;
    CHECK_EQ(k, size_t(2));
    top[k].second = true;
    CHECK_EQ(game::modPlaceAfter(top, k), size_t(1));
    CHECK(top[0].first->id == "x" && top[1].first->id == "needy" && top[2].first->id == "base");
}

TEST(modsfolder, pack_uses_switches_the_games_own_mods_and_gives_them_back)
{
    const fs::path root = test::tempDir("mr_uses");
    put(root / "packs" / "Kit" / "pack.ini",
        "[pack]\nname = Kit\n[uses]\nhotd2-effects = on\nhotd2-effects.sink = off\nHOTD2-Effects.PoolSize = large\n"
        "big-head = maybe\nnobody = on\nhotd2-effects.nothing = on\nhotd2-effects.time = forever\n");
    put(root / "packs" / "Kit" / "sounds" / "s" / "sounds" / "cue30.wav", "x");
    modlog::clear();
    const auto v = findMods({ModRoot{root.string(), true}});
    const ModPack* kit = byId(v, "Kit");
    if (!CHECK(kit)) return;
    CHECK_EQ(kit->uses.size(), size_t(3));   // (the four bad lines left out and said)
    int said = 0;
    for (const std::string& l : modlog::problems()) said += l.find("[uses]") != std::string::npos;
    CHECK_EQ(said, 4);
    CHECK(game::packUsesMods(*kit, v) == std::vector<std::string>{"hotd2-effects"});
    game::LaunchConfig c;   // (the player's own: HOTD2 Effects off, its Death Sink On)
    c.modSettings["hotd2-effects.sink"] = "On";
    game::LaunchConfig e = game::modsWithPackUses(c, v);
    CHECK(on(game::modsInEffect(c, v), "hotd2-effects"));
    CHECK_EQ(e.modSettings["hotd2-effects.sink"], std::string("Off"));
    CHECK_EQ(e.modSettings["hotd2-effects.poolsize"], std::string("Large"));
    // the pack off: the player's own again
    c.modsOff = {"Kit"};
    e = game::modsWithPackUses(c, v);
    CHECK(!on(game::modsInEffect(c, v), "hotd2-effects"));
    CHECK_EQ(e.modSettings["hotd2-effects.sink"], std::string("On"));
    CHECK(e.modSettings.find("hotd2-effects.poolsize") == e.modSettings.end());
    // the pack on, its HOTD2 Effects part switched off: left alone
    c.modsOff.clear();
    game::packUsePartToggle(c, *kit, "hotd2-effects");
    CHECK(!game::packUsePartOn(c, *kit, "hotd2-effects"));
    CHECK(!on(game::modsInEffect(c, v), "hotd2-effects"));
    CHECK_EQ(game::modsWithPackUses(c, v).modSettings["hotd2-effects.sink"], std::string("On"));
    game::packUsePartToggle(c, *kit, "hotd2-effects");
    CHECK(on(game::modsInEffect(c, v), "hotd2-effects"));
}

TEST(modsfolder, mod_option_pack_applies_its_uses)
{
    const fs::path root = test::tempDir("mr_uses_opt");
    put(root / "packs" / "Kit" / "pack.ini", "[pack]\nname = Kit\n[uses]\nhotd2-effects = on\nhotd2-effects.sink = off\n");
    put(root / "packs" / "Kit" / "sounds" / "s" / "sounds" / "cue30.wav", "x");
    const auto v = findMods({ModRoot{root.string(), true}});
    const ModPack* kit = byId(v, "Kit");
    if (!CHECK(kit)) return;
    game::LaunchConfig c;   // (the pack is off in the player's list; its own sink setting On)
    c.modsOff = {"Kit"};
    c.modSettings["hotd2-effects.sink"] = "On";
    CHECK(!on(game::modsInEffect(game::modsWithPackUses(c, v), v), "hotd2-effects"));
    game::LaunchConfig e = game::modsWithForcedPack(c, v, "Kit");
    CHECK(on(game::modsInEffect(e, v), "hotd2-effects"));
    CHECK_EQ(e.modSettings["hotd2-effects.sink"], std::string("Off"));
}

TEST(modsfolder, asset_conflicts_are_counted_per_pair)
{
    const fs::path root = test::tempDir("mr_overlaps");
    for (const char* m : {"hi", "lo"}) {
        put(root / "textures" / m / "textures" / "world_p0517.png", "x");
        put(root / "textures" / m / "textures" / "world_p0518.png", "x");
    }
    put(root / "textures" / "lo" / "textures" / "world_p0519.png", "x");
    put(root / "packs" / "P" / "textures" / "m1" / "textures" / "w_p0600.png", "x");   // (one pack's members: not counted)
    put(root / "packs" / "P" / "textures" / "m2" / "textures" / "w_p0600.png", "x");
    modlog::clear();
    const auto v = findModPacks({ModRoot{root.string(), true}});
    game::LaunchConfig c;
    c.modsOn = {"hi", "lo", "P"};
    const auto ov = modlog::overlaps(game::modOrder(c, v));
    if (CHECK_EQ(ov.size(), size_t(1))) {
        CHECK_EQ(ov[0].winner, std::string("hi"));
        CHECK_EQ(ov[0].loser, std::string("lo"));
        CHECK_EQ(ov[0].items, 2);
    }
}
