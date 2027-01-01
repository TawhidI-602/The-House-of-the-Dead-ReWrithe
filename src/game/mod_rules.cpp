// Mod rules (2026-12-20; game/mod_rules.h): pack.ini [uses], and mod.ini / pack.ini game =, requires =, conflicts =, load_after =
#include "game/mod_rules.h"

#include "game/menu_pages.h"

#include <algorithm>
#include <cctype>

namespace hotd::game {

namespace {
bool same(const std::string& a, const std::string& b)
{
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return std::tolower(uint8_t(x)) == std::tolower(uint8_t(y)); });
}
bool has(const std::vector<std::string>& l, const std::string& id)
{
    return std::any_of(l.begin(), l.end(), [&](const std::string& s) { return same(s, id); });
}
void drop(std::vector<std::string>& l, const std::string& id)
{
    l.erase(std::remove_if(l.begin(), l.end(), [&](const std::string& s) { return same(s, id); }), l.end());
}
const ModPack* find(const std::vector<ModPack>& mods, const std::string& id)
{
    for (const ModPack& m : mods)
        if (same(m.id, id)) return &m;
    return nullptr;
}
// the mod a [uses] key names and its setting ("" the mod itself)
const ModPack* usesTarget(const std::vector<ModPack>& mods, const std::string& key, std::string& setting)
{
    setting.clear();
    if (const ModPack* m = find(mods, key)) return m;
    const size_t dot = key.rfind('.');
    if (dot == std::string::npos) return nullptr;
    setting = key.substr(dot + 1);
    return find(mods, key.substr(0, dot));
}
std::string partKey(const ModPack& pack, const std::string& modId) { return pack.id + "/" + modId; }
std::string allowKey(const std::string& lower, const std::string& higher) { return "allow/" + lower + "/" + higher; }
// the top-level entry a mod counts as (a member: its pack)
std::string topOf(const ModPack& p) { return p.parent.empty() ? p.id : p.parent; }
} // namespace

std::vector<std::string> packUsesMods(const ModPack& pack, const std::vector<ModPack>& mods)
{
    std::vector<std::string> out;
    for (const auto& [k, v] : pack.uses) {
        std::string setting;
        if (const ModPack* m = usesTarget(mods, k, setting); m && !has(out, m->id)) out.push_back(m->id);
    }
    return out;
}

bool packUsePartOn(const LaunchConfig& c, const ModPack& pack, const std::string& modId)
{
    return !has(c.modsOff, partKey(pack, modId));
}

void packUsePartToggle(LaunchConfig& c, const ModPack& pack, const std::string& modId)
{
    const std::string k = partKey(pack, modId);
    if (has(c.modsOff, k)) drop(c.modsOff, k);
    else c.modsOff.push_back(k);
}

LaunchConfig modsWithPackUses(const LaunchConfig& c, const std::vector<ModPack>& mods)
{
    LaunchConfig out = c;
    const auto order = modOrder(c, mods);
    for (auto it = order.rbegin(); it != order.rend(); ++it) {   // (the lowest first: a higher pack's [uses] wins)
        const ModPack& pk = *it->first;
        if (!it->second || pk.type != "pack" || pk.uses.empty()) continue;
        for (const auto& [k, v] : pk.uses) {
            std::string setting;
            const ModPack* m = usesTarget(mods, k, setting);
            if (!m || !packUsePartOn(c, pk, m->id)) continue;
            if (!setting.empty()) {
                for (const ModSetting& st : m->settings)
                    if (same(st.key, setting)) out.modSettings[m->id + "." + st.key] = v;
                continue;
            }
            drop(out.modsOn, m->id), drop(out.modsOff, m->id);
            (v == "on" ? out.modsOn : out.modsOff).push_back(m->id);
        }
    }
    return out;
}

LaunchConfig modsWithForcedPack(const LaunchConfig& c, const std::vector<ModPack>& mods, const std::string& packId)
{
    LaunchConfig f = c;
    drop(f.modsOff, packId);
    if (!has(f.modsOn, packId)) f.modsOn.push_back(packId);
    return modsWithPackUses(f, mods);
}

bool modConflictAllowed(const LaunchConfig& c, const std::string& lower, const std::string& higher)
{
    const auto it = c.modSettings.find(allowKey(lower, higher));
    return it != c.modSettings.end() && it->second == "on";
}

void modAllowConflict(LaunchConfig& c, const std::string& lower, const std::string& higher, bool allow)
{
    if (allow) c.modSettings[allowKey(lower, higher)] = "on";
    else c.modSettings.erase(allowKey(lower, higher));
}

bool modsConflict(const ModPack& a, const ModPack& b)
{
    if (same(topOf(a), topOf(b))) return false;   // (one pack's own members / a pack and its member: never)
    auto names = [](const ModPack& x, const ModPack& y) {
        for (const std::string& s : x.conflicts)
            if (same(s, y.id) || (!y.parent.empty() && same(s, y.parent))) return true;
        return false;
    };
    return names(a, b) || names(b, a);
}

std::vector<std::pair<const ModPack*, bool>> modsInEffect(const LaunchConfig& c, const std::vector<ModPack>& mods, std::vector<ModHold>* held)
{
    auto l = modOrder(modsWithPackUses(c, mods), mods);
    for (auto& [p, on] : l)
        if (on && !p->incompatible.empty()) {
            on = false;
            if (held) held->push_back({p, true, {}});
        }
    for (size_t i = 0; i < l.size(); ++i) {
        if (!l[i].second) continue;
        for (size_t j = i + 1; j < l.size(); ++j)
            if (l[j].second && modsConflict(*l[i].first, *l[j].first) && !modConflictAllowed(c, topOf(*l[j].first), topOf(*l[i].first))) {
                l[j].second = false;
                if (held) held->push_back({l[j].first, false, l[i].first->id});
            }
    }
    for (auto& [p, on] : l)   // (a pack held off: its members too)
        if (on && !p->parent.empty())
            for (const auto& [q, qon] : l)
                if (same(q->id, p->parent) && !qon) on = false;
    return l;
}

std::vector<ModIssue> modIssues(const LaunchConfig& c, const std::vector<ModPack>& mods, const ModPack& p)
{
    std::vector<ModIssue> out;
    if (!p.incompatible.empty()) out.push_back({ModIssue::kIncompatible, {}});
    std::vector<ModHold> held;
    const auto eff = modsInEffect(c, mods, &held);
    bool selfOn = false;
    for (const auto& [q, on] : eff)
        if (q == &p) selfOn = on;
    for (const ModHold& h : held)
        if (!h.incompatible && h.mod == &p) out.push_back({ModIssue::kHeld, h.by});
        else if (!h.incompatible && same(h.by, p.id)) out.push_back({ModIssue::kHolds, h.mod->id});
    // both on although they conflict (the player allowed it)
    const auto mine = modOrder(modsWithPackUses(c, mods), mods);
    for (const auto& [q, on] : mine) {
        if (q == &p || !on || !selfOn || !modsConflict(p, *q)) continue;
        bool qOn = false;
        for (const auto& [r, ron] : eff)
            if (r == q) qOn = ron;
        if (qOn) out.push_back({ModIssue::kAllowed, q->id});
    }
    if (selfOn || p.defaultOn || has(c.modsOn, p.id))
        for (const std::string& n : p.needs) {
            const ModPack* m = find(mods, n);
            bool on = false;
            for (const auto& [q, qon] : eff)
                if (q == m) on = qon;
            if (!m) out.push_back({ModIssue::kNeedsMissing, n});
            else if (!on) out.push_back({ModIssue::kNeedsOff, m->id});
        }
    return out;
}

std::vector<std::string> modRuleLines(const LaunchConfig& c, const std::vector<ModPack>& mods, const ModPack& p)
{
    std::vector<std::string> out;
    auto nameOf = [&](const std::string& id) {
        const ModPack* m = find(mods, id);
        return m && !m->name.empty() ? m->name + " (" + m->id + ")" : id;
    };
    for (const ModIssue& is : modIssues(c, mods, p))
        switch (is.kind) {
        case ModIssue::kIncompatible: out.push_back("not loaded: " + p.incompatible); break;
        case ModIssue::kNeedsMissing: out.push_back("requires " + is.other + ": not installed"); break;
        case ModIssue::kNeedsOff: out.push_back("requires " + nameOf(is.other) + ": it is off"); break;
        case ModIssue::kHeld: out.push_back("held off: conflicts with " + nameOf(is.other) + " (higher on the list); the Mods page can allow both"); break;
        case ModIssue::kHolds: out.push_back("conflicts with " + nameOf(is.other) + " (held off)"); break;
        case ModIssue::kAllowed: out.push_back("conflicts with " + nameOf(is.other) + " (both on: allowed by the player)"); break;
        }
    return out;
}

size_t modPlaceAfter(std::vector<std::pair<const ModPack*, bool>>& top, size_t k)
{
    if (k >= top.size()) return k;
    const ModPack& p = *top[k].first;
    size_t to = k;
    for (size_t i = 0; i < k; ++i) {
        if (!top[i].second) continue;
        for (const std::string& a : p.loadAfter) {
            const std::string t = a.find('/') != std::string::npos ? a.substr(0, a.find('/')) : a;
            if (same(top[i].first->id, t)) to = std::min(to, i);
        }
    }
    if (to < k) std::rotate(top.begin() + std::ptrdiff_t(to), top.begin() + std::ptrdiff_t(k), top.begin() + std::ptrdiff_t(k) + 1);
    return to;
}

bool modTurnOn(LaunchConfig& c, const std::vector<ModPack>& mods, const std::string& id)
{
    const ModPack* m = find(mods, id);
    if (!m) return false;
    auto l = modOrderTop(c, mods);
    for (size_t i = 0; i < l.size(); ++i)
        if (same(l[i].first->id, topOf(*m)) && !l[i].second) {
            l[i].second = true;
            modPlaceAfter(l, i);
        }
    modStoreOrder(c, l);
    if (!m->parent.empty()) {   // (a member: on inside its pack too)
        drop(c.modsOff, m->id);
        if (!m->defaultOn && !has(c.modsOn, m->id)) c.modsOn.push_back(m->id);
    }
    return true;
}

} // namespace hotd::game
