#include "game/pack_page.h"

#include "game/menu_pages.h"
#include "game/mod_rules.h"
#include "game/mod_sights.h"
#include "game/pack_preview.h"
#include "game/pack_scene.h"
#include "game/blood_wounds.h"
#include "game/pack_blood.h"
#include "game/zombie_looks.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <map>

namespace hotd::game {

namespace {
bool same(const std::string& a, const std::string& b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return std::tolower(uint8_t(x)) == std::tolower(uint8_t(y)); });
}
const ModPack* find(const std::vector<ModPack>& mods, const std::string& id)
{
    for (const ModPack& m : mods)
        if (same(m.id, id)) return &m;
    return nullptr;
}
bool listed(const std::vector<std::string>& l, const std::string& id)
{
    return std::any_of(l.begin(), l.end(), [&](const std::string& s) { return same(s, id); });
}

// the page's lines: pack.ini's [part.*], then whatever they leave out; a pack without them: Models, Blood, one a member
std::vector<ModPack::PagePart> partsOf(const ModPack& pack, const std::vector<ModPack>& mods)
{
    std::vector<ModPack::PagePart> out = pack.pageParts;
    std::vector<std::string> in, choices;
    bool blood = false;
    for (const auto& p : out) {
        in.insert(in.end(), p.members.begin(), p.members.end());
        choices.insert(choices.end(), p.choices.begin(), p.choices.end());
        blood |= p.blood;
    }
    std::vector<std::string> loose;   // choice groups in no part
    for (const ModPack::Choice& ch : pack.choices)
        if (!listed(choices, ch.key)) loose.push_back(ch.key);
    auto line = [&](const std::string& label, const std::string& about) -> ModPack::PagePart& {
        ModPack::PagePart p;
        p.label = label, p.about = about;
        out.push_back(p);
        return out.back();
    };
    if (pack.type != "pack") {   // a mod by itself (Hermit Fly Head): its switch and what it does
        ModPack::PagePart& p = line(pack.name.empty() ? pack.id : pack.name, pack.description);
        p.members = {pack.id};
        p.rawLabel = true;
        if (pack.type == "hermithead") p.preview = "t64";
        return out;
    }
    if (!loose.empty()) line("Models", "Which model each one uses.").choices = loose;
    if (!blood && (pack.blood[0].have || pack.blood[1].have)) line("Blood", "").blood = true;
    std::vector<std::string> rest = pack.members;
    for (const std::string& u : packUsesMods(pack, mods)) rest.push_back(u);
    for (const std::string& id : rest) {
        bool chosen = false;
        for (const ModPack::Choice& ch : pack.choices) chosen |= listed(ch.optionIds, id);
        const ModPack* m = find(mods, id);
        if (!m || chosen || listed(in, id)) continue;
        ModPack::PagePart& p = line(m->name.empty() ? id : m->name, m->description);
        p.members = {id};
        p.rawLabel = true;
        if (same(id, "example")) p.preview = "t11", p.blood = true;   // (Example: Green Blood: a zombie, his blood under him)
    }
    return out;
}
// the example picture of a member without a model (game/pack_scene.h; "": it has none), on or off
std::string scenePicture(const ModPack& m, bool on)
{
    static std::map<std::string, packscene::Kind> known;   // (a look into its folder: once)
    const auto it = known.try_emplace(m.dir, packscene::kNone);
    if (it.second) it.first->second = packscene::kindOf(m);
    const packscene::Kind k = it.first->second;
    return packscene::name(k, !on ? std::string() : k == packscene::kSubtitle ? m.subtitleFont : m.dir);
}
// a choice's "none" option (pack.ini's word; read as an empty id: assets/mods.cpp)
bool noneOption(const std::string& id) { return id.empty() || same(id, "none"); }
}   // namespace

bool packMemberOn(const LaunchConfig& c, const std::vector<ModPack>& mods, const std::string& id)
{
    const ModPack* m = find(mods, id);
    return listed(c.modsOn, id) || (!listed(c.modsOff, id) && m && m->defaultOn);
}

void packMemberSet(LaunchConfig& c, const std::string& id, bool on)
{
    for (std::vector<std::string>* l : {&c.modsOn, &c.modsOff})
        l->erase(std::remove_if(l->begin(), l->end(), [&](const std::string& s) { return same(s, id); }), l->end());
    (on ? c.modsOn : c.modsOff).push_back(id);
}

PackView packPageView(LaunchConfig& c, const std::vector<ModPack>& mods, PackPageState& s, std::function<void()> changed)
{
    PackView v;
    const ModPack* pack = find(mods, s.pack);
    if (!pack) return v;
    const std::string id = pack->id;
    auto done = [changed]() {
        if (changed) changed();
    };
    v.key = id;
    v.title = pack->name.empty() ? id : pack->name;
    const auto top = modOrderTop(c, mods);
    for (const auto& [p, on] : top)
        if (p->id == id) v.packOn = on;
    v.toggle = [&c, &mods, id, done]() {
        auto l = modOrderTop(c, mods);
        for (auto& [p, on] : l)
            if (p->id == id) on = !on;
        modStoreOrder(c, l);
        done();
    };
    v.reset = [&c, id, done]() {
        const std::string dot = id + ".", slash = id + "/";
        for (auto it = c.modSettings.begin(); it != c.modSettings.end();)
            it = it->first.rfind(dot, 0) == 0 ? c.modSettings.erase(it) : std::next(it);
        for (std::vector<std::string>* l : {&c.modsOn, &c.modsOff})
            l->erase(std::remove_if(l->begin(), l->end(), [&](const std::string& m) { return m.rfind(slash, 0) == 0; }), l->end());
        done();
    };
    const std::vector<std::string> uses = packUsesMods(*pack, mods);
    auto isOn = [&c, &mods, pack, uses](const std::string& m) { return listed(uses, m) ? packUsePartOn(c, *pack, m) : packMemberOn(c, mods, m); };
    auto choiceOf = [&](const std::string& key) -> const ModPack::Choice* {
        for (const ModPack::Choice& ch : pack->choices)
            if (ch.key == key) return &ch;
        return nullptr;
    };
    const std::vector<ModPack::PagePart> parts = partsOf(*pack, mods);
    // All On / All Off (user 12-27): every part's members (and the [uses] mods) switched; All Off also picks a choice's
    // "none" (the game's own), All On puts a choice left on "none" back on the pack's
    auto setAll = [&c, pack, id, parts, uses, isOn, done](bool on) {
        for (const ModPack::PagePart& p : parts)
            for (const std::string& m : p.members) {
                if (isOn(m) == on) continue;
                if (listed(uses, m)) packUsePartToggle(c, *pack, m);
                else packMemberSet(c, m, on);
            }
        for (const ModPack::Choice& ch : pack->choices) {
            const bool none = noneOption(packChoiceId(c, *pack, ch));
            for (size_t i = 0; i < ch.optionIds.size() && i < ch.optionNames.size(); ++i)
                if (!on && noneOption(ch.optionIds[i])) c.modSettings[id + "." + ch.key] = ch.optionNames[i];
            if (on && none) c.modSettings.erase(id + "." + ch.key);
        }
        if (const auto it = c.modSettings.find(id + ".zombies"); on && it != c.modSettings.end() && zombielooks::parseLook(it->second) == zombielooks::Look::Hotd1)
            c.modSettings.erase(it);
        done();
    };
    v.allOn = [setAll]() { setAll(true); };
    v.allOff = [setAll]() { setAll(false); };
    for (const ModPack::PagePart& p : parts) {
        int on = 0, all = 0;
        bool custom = false;
        for (const std::string& m : p.members)
            if (const ModPack* mp = find(mods, m); mp && (mp->defaultOn || isOn(m))) ++all, on += isOn(m);   // (a member off as shipped counts when on)
        if (const auto it = c.modSettings.find(id + ".zombies"); it != c.modSettings.end() && zombielooks::parseLook(it->second) != zombielooks::Look::Hotd2)
            for (const std::string& m : p.members)
                if (const ModPack* mp = find(mods, m); mp && mp->mixLooks) custom = true;
        for (const std::string& key : p.choices)
            if (const ModPack::Choice* ch = choiceOf(key)) custom |= packChoiceId(c, *pack, *ch) != ch->defId;
        if (p.blood)
            for (int b = 0; b < 2; ++b) custom |= pack->blood[b].have && packblood::pickOf(c, *pack, b).choice != pack->blood[b].start;
        // (only members that ship off, all still off: the part is off)
        // (.. and so is a part of choices only, each on its "none")
        const bool allNone = p.members.empty() && !p.blood && !p.choices.empty() && std::all_of(p.choices.begin(), p.choices.end(), [&](const std::string& key) {
            const ModPack::Choice* ch = choiceOf(key);
            return ch && noneOption(packChoiceId(c, *pack, *ch));
        });
        if (p.rainbow) {
            int lit = 0;
            for (const char* k : {"blood", "afterimages", "hud", "sights"}) lit += packblood::rainbowValue(c, id, k) != "Off";
            v.parts.push_back({p.label, !lit ? "Off" : lit == 4 ? "On" : "Custom", p.rawLabel});
            continue;
        }
        const bool none = allNone || (on == 0 && (all > 0 || (!p.members.empty() && p.choices.empty() && !p.blood)));
        v.parts.push_back({p.label, none ? "Off" : (on != all || custom) ? "Custom" : "On", p.rawLabel});
    }
    if (parts.empty()) return v;
    s.part = std::clamp(s.part, 0, int(parts.size()) - 1);
    v.part = s.part;
    v.select = [&s](int i) { s.part = i, s.row = -1; };
    v.focusRow = [&s](int r) { s.row = r; };
    const ModPack::PagePart& part = parts[size_t(s.part)];
    v.heading = part.label;
    v.about = part.about;
    auto named = [&](const std::string& k) {
        const auto it = part.choicePreview.find(k);
        return it != part.choicePreview.end() ? it->second : std::string();
    };

    // the part's members: one switch each (a single member: "This part")
    for (const std::string& m : part.members) {
        const ModPack* mp = find(mods, m);
        if (!mp) continue;
        PackView::Row r;
        r.label = part.members.size() == 1 && part.choices.empty() && !part.blood ? std::string(pack->type == "pack" ? "This part" : "This mod") : mp->name.empty() ? m : mp->name;
        r.rawLabel = r.label != "This part" && r.label != "This mod";
        r.help = mp->description;
        // its picture: preview.<mod> of pack.ini; else the part's for its first member; else the member's own models, or
        // (without any) its own picture while it is on
        r.preview = named(m);
        if (r.preview.empty() && m == part.members.front()) r.preview = part.preview;
        if (r.preview.empty() && packMemberHasModel(*mp)) r.preview = "member:" + m;
        if (r.preview.empty() && !listed(uses, m))
            if (const std::string scene = scenePicture(*mp, isOn(m)); !scene.empty()) r.image = scene;
            else if (const std::string pic = packMemberPicture(*mp); !pic.empty()) r.image = isOn(m) ? pic : hotd1Picture(pic), r.blank = r.image.empty();
        if (r.preview.empty() && r.image.empty() && part.blood) r.preview = part.preview;   // (the Blood part: one picture shows every row's)
        if (mp->mixLooks) {   // zombielook (game/zombie_looks.h): whose zombies; the mod itself stays on for all three
            const std::string k = id + ".zombies";
            const auto it = c.modSettings.find(k);
            const zombielooks::Look look = zombielooks::parseLook(it != c.modSettings.end() ? it->second : std::string());
            r.label = "Zombies";
            r.rawLabel = false;
            r.help = "Which game's zombies appear, each with its own voice. Mixed: some of each.";
            r.options = {"HOTD1", "HOTD2", "Mixed"};
            r.now = !isOn(m) || look == zombielooks::Look::Hotd1 ? 0 : look == zombielooks::Look::Mixed ? 2 : 1;
            r.pick = [&c, k, m, names = r.options, done](int i) {
                c.modSettings[k] = names[size_t(i)];
                packMemberSet(c, m, true);
                done();
            };
            v.rows.push_back(std::move(r));
            continue;
        }
        r.options = {"Off", "On"};
        r.now = isOn(m) ? 1 : 0;
        const bool used = listed(uses, m);
        r.pick = [&c, pack, m, used, isOn, done, now = r.now](int k) {
            if (k == now) return;
            if (used) packUsePartToggle(c, *pack, m);
            else packMemberSet(c, m, k == 1);
            if (k == 1 && pack->dir.empty()) packMemberSet(c, pack->id, true);   // (Example Mods: an example turned on is on)
            done();
        };
        const std::string image = r.image;
        const bool on = r.now == 1;
        v.rows.push_back(std::move(r));
        // a mod's crosshairs: which one each player has (the picks of Options > Video > Crosshairs, game/mod_sights.h)
        std::error_code ec;
        const std::filesystem::path sightDir = std::filesystem::path(mp->dir) / "crosshairs";
        if (!on || !std::filesystem::is_directory(sightDir, ec)) continue;
        const std::vector<CustomSight> sets = findCustomSights({sightDir.string()});
        std::string common = sets.empty() ? std::string() : sets.front().name.substr(0, sets.front().name.find(' ') + 1);
        for (const CustomSight& set : sets)
            if (set.name.rfind(common, 0) != 0) common.clear();   // ("HOTD2 Scope", "HOTD2 Cross": the word they share is left out)
        for (int p = 0; p < 4 && sets.size() > 1; ++p) {
            PackView::Row s1;
            s1.label = "Player " + std::to_string(p + 1);
            s1.now = -1;   // (a crosshair of another kind: none of these is lit)
            for (size_t i = 0; i < sets.size(); ++i) {
                s1.options.push_back(sets[i].name.substr(common.size()));
                if (c.sights[p].style == kSightCustom && c.sights[p].custom == sets[i].name) s1.now = int(i);
            }
            s1.image = image;
            s1.pick = [&c, p, sets, done](int i) {
                c.sights[p].style = kSightCustom, c.sights[p].custom = sets[size_t(i)].name;
                done();
            };
            v.rows.push_back(std::move(s1));
        }
    }
    for (const std::string& key : part.choices) {
        const ModPack::Choice* ch = choiceOf(key);
        if (!ch) continue;
        PackView::Row r;
        r.label = ch->label;
        r.options = ch->optionNames;
        const std::string cur = packChoiceId(c, *pack, *ch);
        for (size_t i = 0; i < ch->optionIds.size(); ++i)
            if (ch->optionIds[i] == cur) r.now = int(i);
        const std::string k = id + "." + ch->key;
        r.pick = [&c, k, names = ch->optionNames, done](int i) {
            c.modSettings[k] = names[size_t(i)];
            done();
        };
        r.preview = named(key);
        if (r.preview.empty()) r.preview = part.preview;
        // options that are picture mods (the prototype's title logos): the chosen one's own picture; "none": no picture
        if (r.preview.empty() && r.now < int(ch->optionIds.size())) {
            const ModPack* mp = find(mods, ch->optionIds[size_t(r.now)]);
            if (mp && !packMemberHasModel(*mp) && (r.image = scenePicture(*mp, true)).empty()) r.image = packMemberPicture(*mp);
            for (size_t i = 0; !mp && r.image.empty() && i < ch->optionIds.size(); ++i)   // (none: what the others stand for)
                if (const ModPack* o = find(mods, ch->optionIds[i]); o && !packMemberHasModel(*o) && (r.image = scenePicture(*o, false)).empty()) r.image = hotd1Picture(packMemberPicture(*o));
            r.blank = r.image.empty();
        }
        v.rows.push_back(std::move(r));
    }
    if (part.rainbow) {   // the Rainbow Blood mod's own settings (its names and words)
        v.showBlood = true;
        struct Line { const char *key, *label; std::vector<std::string> options; };
        const std::vector<std::string> offOn = {"Off", "On"};
        for (const Line& l : {Line{"blood", "Blood", {"Off", "Each Splash", "Together"}},
                              Line{"creature", "Creature Blood", {"Off", "Rainbow Cycle", "Own Color Each"}},
                              Line{"speed", "Speed", {"Still", "Slow", "Normal", "Fast"}},
                              Line{"afterimages", "Magician Afterimages", offOn}, Line{"hud", "HUD", offOn}, Line{"sights", "Crosshairs", offOn}}) {
            PackView::Row r;
            r.label = l.label;
            r.options = l.options;
            const std::string now = packblood::rainbowValue(c, id, l.key);
            r.now = std::max(0, int(std::find(l.options.begin(), l.options.end(), now) - l.options.begin())) % int(l.options.size());
            r.preview = part.preview;
            r.pick = [&c, k = id + ".rainbow." + l.key, names = l.options, done](int i) {
                c.modSettings[k] = names[size_t(i)];
                done();
            };
            v.rows.push_back(std::move(r));
        }
        const packblood::Pick player = packblood::pickOf(c, *pack, packblood::kPlayer);
        v.playerRgb = player.rgb, v.playerChoice = player.choice, v.playerRainbow = player.rainbow;
        v.creatureRgb = packblood::pickOf(c, *pack, packblood::kCreature).rgb;
    }
    if (part.blood) {
        v.showBlood = true;
        packblood::Pick picks[2];
        for (int b = 0; b < 2; ++b) {
            if (!pack->blood[b].have) continue;
            picks[b] = packblood::pickOf(c, *pack, b);
            PackView::Row r;
            r.label = b == packblood::kCreature ? "Creature Blood" : "Player Blood";
            r.help = b == packblood::kCreature ? "The blood of this pack's creatures: the splashes, the wounds and the pools"
                                               : "The marks on the screen when a player is hurt";
            r.options = {pack->blood[b].label[0], pack->blood[b].label[1], "Custom"};
            r.now = picks[b].choice;
            r.preview = part.preview;
            const packblood::Pick p = picks[b];
            r.pick = [&c, &s, id, b, p, done](int k) {
                packblood::Pick q = p;
                q.choice = k;
                s.colorBlood = b;
                c.modSettings[id + ".rainbow.blood"] = "Off";   // (a color of its own again)
                packblood::store(c, id, b, q);
                done();
            };
            v.rows.push_back(std::move(r));
        }
        // HOTD1's own creatures (the cut ones, a HOTD1 look), beside a pack with creatures of its own: as Options > Gameplay
        if (pack->blood[packblood::kCreature].have && std::any_of(mods.begin(), mods.end(), [&](const ModPack& m) { return m.parent == pack->id && !m.rigs.empty(); })) {
            PackView::Row r;
            r.label = "HOTD1 Creatures' Blood";
            r.help = "The blood of HOTD1's own creatures while this pack is on (also in Options > Gameplay)";
            r.options = {"Red", "Green", "Blue", "Purple", "Yellow", "Custom"};
            r.now = std::clamp(c.blood, 0, 5);
            r.preview = part.preview;
            r.pick = [&c, done](int k) { c.blood = k, done(); };
            v.rows.push_back(r);
            r.label = "HOTD1 Creatures' Wounds";
            r.help = "Their open wounds and gore: red as painted, or in their blood color. Skin and clothes keep their own colors";
            r.options = {"Stay Red", "Blood Color"};
            r.now = bloodwounds::on(c) ? 1 : 0;
            r.pick = [&c, done](int k) { c.bloodWounds = k, done(); };
            v.rows.push_back(std::move(r));
        }
        v.creatureRgb = picks[0].rgb;
        v.playerRgb = picks[1].rgb;
        v.playerChoice = picks[1].choice;
        v.playerRainbow = picks[1].rainbow;
        int b = s.colorBlood;
        if (!(pack->blood[b].have && picks[b].choice == packblood::kCustom)) b = 1 - b;
        if (pack->blood[b].have && picks[b].choice == packblood::kCustom) {
            v.color = true;
            v.colorLabel = b == packblood::kCreature ? "Creature Blood" : "Player Blood";
            v.rgb = picks[b].rgb;
            v.rainbow = picks[b].rainbow;
            const packblood::Pick p = picks[b];
            v.setRgb = [&c, id, b, p, done](uint32_t rgb) {
                packblood::Pick q = p;
                q.choice = packblood::kCustom, q.rgb = rgb, q.rainbow = false;
                c.modSettings[id + ".rainbow.blood"] = "Off";
                packblood::store(c, id, b, q);
                done();
            };
            v.setRainbow = [&c, id, b, p, done](bool on) {
                packblood::Pick q = p;
                q.choice = packblood::kCustom, q.rainbow = on;
                c.modSettings[id + ".rainbow.blood"] = "Off";
                packblood::store(c, id, b, q);
                done();
            };
        }
    }
    if (v.showBlood) {
        const packblood::Rainbow r = packblood::rainbowOf(c, id);
        if (r.blood) v.rainbowBlood = rainbowBloodOf(true, r.values), v.playerRainbow = true;
    }
    // a pick keeps its own row's picture; the part's own: pack.ini's, else its first row with one
    for (size_t i = 0; i < v.rows.size(); ++i) {
        const auto pick = v.rows[i].pick;
        v.rows[i].pick = [&s, pick, i](int k) {
            s.row = int(i);
            pick(k);
        };
    }
    // a switch with no picture of its own beside rows that have one (a sound, a font): picked or focused, it shows none,
    // never another row's (user 12-27)
    if (std::any_of(v.rows.begin(), v.rows.end(), [](const PackView::Row& r) { return !r.preview.empty() || !r.image.empty(); }))
        for (size_t i = 0; i < v.rows.size(); ++i)
            if (PackView::Row& r = v.rows[i]; r.preview.empty() && r.image.empty()) r.blank = true;
    const PackView::Row* shown = s.row >= 0 && s.row < int(v.rows.size()) ? &v.rows[size_t(s.row)] : nullptr;
    if (!shown || (shown->preview.empty() && shown->image.empty() && !shown->blank)) {
        shown = nullptr;
        v.preview = part.preview;
        for (const PackView::Row& r : v.rows)
            if (!shown && v.preview.empty() && (!r.preview.empty() || !r.image.empty())) shown = &r;
    }
    if (shown) v.preview = shown->preview, v.image = shown->image;
    return v;
}

std::string hotd1Picture(const std::string& file)
{
    std::string name = std::filesystem::path(file).stem().string(), dir = std::filesystem::path(file).parent_path().filename().string();
    if (dir == "cards") return "hotd1:card";
    if (file.find("crosshairs") != std::string::npos) return "hotd1:sight";
    const size_t at = name.rfind("_s");
    if (at == std::string::npos || at + 2 >= name.size() || name.find_first_not_of("0123456789abcdef", at + 2) != std::string::npos) return {};
    return "hotd1:" + name.substr(at + 2);
}

} // namespace hotd::game
