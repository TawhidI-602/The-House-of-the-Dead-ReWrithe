#include "game/effects_page.h"

#include "game/menu_pages.h"
#include "game/mod_rules.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <iterator>

namespace hotd::game {

namespace {
constexpr const char* kTypes[5] = {"rainbowblood", "bighead", "ragdoll", "hotd2effects", "bodiesstay"};   // (the page's order)

// a setting whose options are colors: squares instead of words (Rainbow Blood's afterimages); empty: words
std::vector<int> colorsOf(const ModSetting& st)
{
    struct Named { const char* name; int color; };
    static constexpr Named kNamed[] = {{"Rainbow", CreatorView::kRainbow}, {"Original", CreatorView::kOwn}, {"Red", 0xE02020}, {"Orange", 0xF08020},
                                       {"Yellow", 0xF0E020}, {"Green", 0x20C040}, {"Cyan", 0x20D0E0}, {"Blue", 0x2050E0}, {"Purple", 0x9030D0},
                                       {"Pink", 0xF070B0}, {"White", 0xF0F0F0}};
    if (st.choices.size() < 5) return {};
    std::vector<int> out;
    for (const std::string& c : st.choices) {
        const auto it = std::find_if(std::begin(kNamed), std::end(kNamed), [&](const Named& n) { return c == n.name; });
        if (it == std::end(kNamed)) return {};
        out.push_back(it->color);
    }
    return out;
}
} // namespace

bool isEffectMod(const ModPack& p)
{
    return p.parent.empty() && std::any_of(std::begin(kTypes), std::end(kTypes), [&](const char* t) { return p.type == t; });
}

PackView effectsPageView(LaunchConfig& c, const std::vector<ModPack>& mods, PackPageState& s, std::function<void()> changed)
{
    PackView v;
    v.key = "effects";
    v.title = "Effects";
    v.resetLabel = "Reset to Defaults";
    std::vector<const ModPack*> list;
    for (const char* t : kTypes)
        for (const ModPack& m : mods)
            if (m.type == t && m.parent.empty()) { list.push_back(&m); break; }
    if (list.empty()) return v;
    auto done = [changed]() { if (changed) changed(); };
    auto isOn = [&c, &mods](const std::string& id) {
        for (const auto& [p, on] : modOrderTop(c, mods))
            if (p->id == id) return on;
        return false;
    };
    auto turn = [&c, &mods](const std::string& id, bool on) {   // (as the Mods page's switch)
        auto l = modOrderTop(c, mods);
        for (size_t i = 0; i < l.size(); ++i)
            if (l[i].first->id == id && l[i].second != on) {
                l[i].second = on;
                if (on) modPlaceAfter(l, i);
                break;
            }
        modStoreOrder(c, l);
    };
    s.part = std::clamp(s.part, 0, int(list.size()) - 1);
    v.part = s.part;
    for (const ModPack* m : list) v.parts.push_back({m->name, isOn(m->id) ? "On" : "Off"});
    v.select = [&s](int i) { s.part = i, s.row = -1; };
    v.focusRow = [&s](int r) { s.row = r; };
    std::vector<std::string> ids;
    for (const ModPack* m : list) ids.push_back(m->id);
    auto all = [turn, ids, done](bool on) {
        for (const std::string& id : ids) turn(id, on);
        done();
    };
    v.allOn = [all]() { all(true); };
    v.allOff = [all]() { all(false); };
    v.reset = [&c, turn, ids, done]() {
        for (const std::string& id : ids) {
            turn(id, false);
            const std::string dot = id + ".";
            for (auto it = c.modSettings.begin(); it != c.modSettings.end();)
                it = it->first.rfind(dot, 0) == 0 ? c.modSettings.erase(it) : std::next(it);
        }
        done();
    };
    const ModPack& m = *list[size_t(s.part)];
    v.heading = m.name;
    v.about = m.description;
    PackView::Row sw;
    sw.label = m.name;
    sw.options = {"Off", "On"};
    sw.now = isOn(m.id) ? 1 : 0;
    sw.pick = [turn, id = m.id, done](int k) { turn(id, k == 1), done(); };
    v.rows.push_back(std::move(sw));
    for (const ModSetting& st : m.settings) {
        PackView::Row r;
        r.label = st.label;
        r.help = st.help;
        std::vector<std::string> names = st.choices;
        if (names.size() == 2 && names[0] == "On" && names[1] == "Off") std::swap(names[0], names[1]);   // (Off | On, as every switch)
        r.options = names;
        r.colors = colorsOf(st);
        const std::string key = m.id + "." + st.key;
        const auto it = c.modSettings.find(key);
        const std::string now = it != c.modSettings.end() ? it->second : st.def;
        for (size_t i = 0; i < names.size(); ++i)
            if (names[i] == now) r.now = int(i);
        r.pick = [&c, key, names, done](int k) {
            c.modSettings[key] = names[size_t(k)];
            done();
        };
        if (!r.colors.empty()) {   // (user 2027-01-01: "where is the custom color picker?": a square more, and its bars)
            uint32_t own = s.custom.count(key) ? s.custom[key] : 0xFF00FF;
            const bool picked = now.size() == 7 && now[0] == '#';
            if (picked) own = s.custom[key] = uint32_t(std::strtoul(now.c_str() + 1, nullptr, 16)) & 0xFFFFFF;
            r.options.push_back("Custom"), r.colors.push_back(int(own));
            const int last = int(names.size());
            if (picked) r.now = last;
            auto store = [&c, &s, key, done](uint32_t rgb) {
                char t[8];
                std::snprintf(t, sizeof t, "#%06X", unsigned(rgb & 0xFFFFFF));
                s.custom[key] = rgb & 0xFFFFFF;
                c.modSettings[key] = t;
                done();
            };
            r.pick = [pick = r.pick, store, own, last](int k) { k == last ? store(own) : pick(k); };
            const int at = int(v.rows.size());
            if (picked && (!v.color || s.row == at)) {   // (two of them custom: the one picked last)
                v.color = v.barsOnly = true;
                v.rgb = own;
                v.setRgb = [&s, store, at](uint32_t rgb) { s.row = at, store(rgb); };
            }
        }
        v.rows.push_back(std::move(r));
    }
    for (size_t i = 0; i < v.rows.size(); ++i)
        v.rows[i].pick = [&s, pick = v.rows[i].pick, i](int k) { s.row = int(i), pick(k); };
    // the example's look: HOTD1 as it is, or the HOTD2 add-on's when it is on (user 2026-12-28: both)
    const auto top = modOrderTop(c, mods);
    if (std::any_of(top.begin(), top.end(), [&](const auto& q) { return q.second && q.first->type == "pack" && std::any_of(q.first->members.begin(), q.first->members.end(), [&](const std::string& id) {
            return std::any_of(mods.begin(), mods.end(), [&](const ModPack& p) { return p.id == id && modIsHotd2(p, mods); }); }); })) {
        v.corner = {"Models", {"HOTD1", "HOTD2"}, s.look, [&s](int k) { s.look = k; }};
        v.demoBase = s.look == 0;
        for (const ModPack* p : list)
            if (p->type == "hotd2effects") v.demoHotd2Fx = isOn(p->id);
    }
    // the example: the creatures in the courtyard; the Magician for his afterimages
    v.demo = s.row > 0 && s.row <= int(m.settings.size()) && m.settings[size_t(s.row) - 1].key.rfind("afterimage", 0) == 0 ? 1 : 0;
    return v;
}

} // namespace hotd::game
