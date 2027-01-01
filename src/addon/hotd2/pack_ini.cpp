// HOTD2 add-on: pack.ini (pack_ini.h). The shown names are translated by the game's language files. Our own code.
#include "addon/hotd2/pack_ini.h"

#include <string_view>
#include <vector>

namespace hotd::hotd2 {

namespace {

struct Option {
    const char* member;   // "none": HOTD1's own
    const char* label;
};
struct Choice {
    const char* id;
    const char* label;
    const char* preview;
    std::vector<Option> options;   // the first built one is the default
};
struct Part {
    const char* id;
    const char* label;
    const char* about;
    std::vector<const char*> choices;
    std::vector<const char*> members;   // "hotd2-effects" is the game's own, not a member
    const char* preview;
    bool blood;
};

// the load order (crosshairs-hotd2 and car-hotd2 need none)
const char* const kOrder[] = {
    "name-entry-hotd2", "ranking-hud-hotd2", "items-hotd2", "shot-hits-hotd2", "blood-spray-hotd2", "gun-flash-hotd2",
    "hotd1-recap", "subtitle-font-hotd2", "characters-hotd2", "creatures-hotd2", "slugs-hotd2",
    "magician-recap", "magician-hotd2", "hangedman-recap", "hermit-recap", "samson-strength",
    "samson-recap", "curien-recap", "curien-goldman", "curien-goldman-zombie", "sophie-amy",
    "zombies-hotd2", "hostages-hotd2", "corpses-hotd2", "gun-model-hotd2", "hud-hotd2", "game-over-hotd2", "cards-hotd2", "title-hotd2",
    "gun-hotd2", "creature-voices-hotd2", "civ-voices-hotd2", "system-sounds-hotd2", "music-hotd2", "blood-pool-hotd2"};

const std::vector<Choice>& choices()
{
    static const std::vector<Choice> all{
        {"magician", "The Magician", "t76",
         {{"magician-hotd2", "HOTD2"}, {"magician-recap", "Recap"}, {"none", "HOTD1"}}},
        {"hangedman", "The Hangedman", "t50",
         {{"hangedman-recap", "Recap"}, {"none", "HOTD1"}}},
        {"hermit", "The Hermit", "t64", {{"hermit-recap", "Recap"}, {"none", "HOTD1"}}},
        {"curien", "Dr. Curien", "t60", {{"curien-recap", "Recap"}, {"none", "HOTD1"}, {"curien-goldman", "Goldman"}, {"curien-goldman-zombie", "Goldman (Zombie)"}}},
        {"sophie", "Sophie", "t34", {{"none", "HOTD1"}, {"sophie-amy", "Amy"}}},
        {"samson", "Samson", "t30", {{"samson-strength", "Strength"}, {"samson-recap", "Recap"}, {"none", "HOTD1"}}}};
    return all;
}

const std::vector<Part>& parts()
{
    static const std::vector<Part> all{
        {"characters", "Characters", nullptr, {"curien", "sophie"}, {"characters-hotd2"}, "h2_player1", false},
        {"zombies", "Zombies", nullptr, {}, {"zombies-hotd2", "creatures-hotd2", "slugs-hotd2"}, "h2_znsam2", false},
        {"bosses", "Bosses", "Which model each boss uses.", {"magician", "hangedman", "hermit", "samson"}, {}, "t76", false},
        {"civilians", "Civilians", nullptr, {}, {"hostages-hotd2", "corpses-hotd2"}, "h2_hito_gal", false},
        {"civvoices", "Civilian Voices", nullptr, {}, {"civ-voices-hotd2"}, nullptr, false},
        {"cards", "Chapter Cards", nullptr, {}, {"cards-hotd2"}, nullptr, false},
        {"title", "Title Logo", nullptr, {}, {"title-hotd2"}, nullptr, false},
        {"hud", "HUD", nullptr, {}, {"hud-hotd2", "game-over-hotd2", "subtitle-font-hotd2"}, nullptr, false},
        {"crosshair", "Crosshair", nullptr, {}, {"crosshairs-hotd2"}, nullptr, false},
        {"gun", "Gun", nullptr, {}, {"gun-model-hotd2", "gun-hotd2"}, nullptr, false},
        {"gunflash", "Gun Flash", nullptr, {}, {"gun-flash-hotd2"}, nullptr, false},
        {"shothits", "Shot Hits", nullptr, {}, {"shot-hits-hotd2"}, nullptr, false},
        {"ranking", "Ranking", nullptr, {}, {"ranking-hud-hotd2", "name-entry-hotd2"}, nullptr, false},
        {"items", "Items", nullptr, {}, {"items-hotd2"}, nullptr, false},
        {"music", "Music", nullptr, {}, {"music-hotd2"}, nullptr, false},
        {"voices", "Voices and Sounds", nullptr, {}, {"creature-voices-hotd2", "system-sounds-hotd2"}, nullptr, false},
        {"blood", "Blood", nullptr, {}, {"blood-pool-hotd2", "hotd2-effects"}, "h2_znnick", true},
        {"bloodspray", "Blood Spray", nullptr, {}, {"blood-spray-hotd2"}, nullptr, false},
        {"car", "Car", nullptr, {}, {"car-hotd2"}, nullptr, false},
        {"recap", "HOTD1 Recap", nullptr, {}, {"hotd1-recap"}, nullptr, false}};
    return all;
}

void add(std::string& list, const std::string& item)
{
    if (!list.empty()) list += ", ";
    list += item;
}

} // namespace

std::string packIni(const std::set<std::string>& built)
{
    std::string order;
    for (const char* m : kOrder)
        if (built.count(m)) add(order, m);
    std::string ini = "; HOTD2 in HOTD1, built by ReWrithe from your own copy of HOTD2. Never share it; a rebuild replaces it whole.\n"
                      "[pack]\nname = HOTD2 Add-on\nauthor = ReWrithe\nversion = 2\n"
                      "description = HOTD2's people as playable characters, plus its zombies, civilians, bosses, HUD, gun, "
                      "sounds, music, blood and death effects in HOTD1\nformat = 1\n";
    if (built.count("characters-hotd2")) ini += "boss_players = James Taylor, Gary Stewart\n";
    ini += "order = " + order + "\n";

    std::set<std::string> kept;   // the choices with something to choose
    for (const Choice& c : choices()) {
        std::string options, labels, first;
        bool any = false;
        for (const Option& o : c.options) {
            if (std::string_view(o.member) != "none" && !built.count(o.member)) continue;
            if (first.empty()) first = o.member;
            any = any || std::string_view(o.member) != "none";
            add(options, o.member);
            add(labels, o.label);
        }
        if (!any) continue;
        kept.insert(c.id);
        ini += std::string("\n[choice.") + c.id + "]\nlabel = " + c.label + "\noptions = " + options + "\nlabels = " + labels +
               "\ndefault = " + first + "\n";
    }

    ini += "\n[uses]\nhotd2-effects = on\n; HOTD2's pools are about as wide as the body is long\n"
           "hotd2-effects.poolsize = Large\n; HOTD2's bodies sink whole, they never dissolve\nhotd2-effects.dissolve = Off\n"
           "\n; HOTD2 Default: its green blood (orange marks); HOTD2 Optional: red (dark red marks)\n"
           "[blood.creature]\ndefault = #00FF00\noptional = #FF0000\nlabels = HOTD2 Default, HOTD2 Optional\nstart = default\n"
           "\n[blood.player]\ndefault = #CC7711\noptional = #660000\nlabels = HOTD2 Default, HOTD2 Optional\nstart = default\n";

    for (const Part& p : parts()) {
        std::string members, chosen, preview;
        bool any = false;
        for (const char* m : p.members) {
            const bool effects = std::string_view(m) == "hotd2-effects";
            if (!effects && !built.count(m)) continue;
            any = any || !effects;
            add(members, m);
        }
        for (const char* c : p.choices)
            if (kept.count(c)) add(chosen, c), any = true;
        if (!any) continue;
        ini += std::string("\n[part.") + p.id + "]\nlabel = " + p.label + "\n";
        if (p.about) ini += std::string("about = ") + p.about + "\n";
        if (!chosen.empty()) ini += "choices = " + chosen + "\n";
        if (!members.empty()) ini += "members = " + members + "\n";
        if (p.blood) ini += "blood = yes\n";
        if (p.preview) ini += std::string("preview = ") + p.preview + "\n";
        if (p.blood) ini += std::string("\n[part.rainbow]\nlabel = Rainbow\nrainbow = yes\npreview = ") + p.preview + "\n";   // (its own line after Blood: game/pack_blood.h)
        for (const char* c : p.choices)
            for (const Choice& x : choices())
                if (kept.count(c) && std::string_view(x.id) == c) ini += std::string("preview.") + c + " = " + x.preview + "\n";
    }
    return ini;
}

} // namespace hotd::hotd2
