// The Character Maker's pages (charmaker_page.h)
#include "game/charmaker_page.h"
#include "game/lang.h"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace hotd::game {

namespace cm = charmaker;

namespace {
std::string percent(int v) { return std::to_string(v) + "%"; }

// a size row: its values from lo to hi in steps
Frontend::Extra sizeRow(const char* name, const char* help, int* v, int lo, int hi, int step, bool ro, std::function<void()> commit)
{
    Frontend::Extra e;
    e.name = name;
    e.help = help;
    e.value = [v]() { return percent(*v); };
    for (int k = lo; k <= hi; k += step)
        e.choices.push_back(percent(k));
    if (!ro) {
        e.click = [v, lo, hi, step, commit]() { *v = *v + step > hi ? lo : *v + step, commit(); };
        e.clickBack = [v, lo, hi, step, commit]() { *v = *v - step < lo ? hi : *v - step, commit(); };
        e.pickAt = [v, lo, step, commit](int k) { *v = lo + k * step, commit(); };
    }
    e.choiceNow = [v, lo, step]() { return (*v - lo) / step; };
    // maker2 (user 12-22: "too many rows / text"): a bar to drag as the volumes have (0 .. its range in its steps)
    e.barGet = [v, lo]() { return *v - lo; };
    e.barMax = hi - lo, e.barStep = step;
    if (!ro)
        e.barSet = [v, lo, hi, step, commit](int b) {
            const int nv = std::clamp(lo + (b + step / 2) / step * step, lo, hi);
            if (nv != *v) *v = nv, commit();
        };
    return e;
}
}   // namespace

const std::vector<std::pair<const char*, int>>& CharMakerPage::colors()
{
    static const std::vector<std::pair<const char*, int>> c = {
        {"Own", -1},          {"Pale", 0xF2D3C0},    {"Light", 0xE0B494},  {"Tan", 0xC68E64},    {"Brown", 0x8D5A3B},
        {"Dark Brown", 0x5A3825}, {"Zombie Green", 0x8FA070}, {"Ash Grey", 0xA8A8A0}, {"Black", 0x1C1C1C}, {"White", 0xF0F0F0},
        {"Grey", 0x808080},   {"Blond", 0xD8B860},   {"Red", 0xB02020},    {"Orange", 0xD87020}, {"Yellow", 0xE0C030},
        {"Green", 0x308040},  {"Teal", 0x208080},    {"Blue", 0x2848A8},   {"Navy", 0x182850},   {"Purple", 0x704090},
        {"Pink", 0xE080A0},
    };
    return c;
}

void CharMakerPage::open()
{
    listFocus_ = index_;   // (makerpolish: back from a character: the turntable keeps it)
    index_ = -1;
    naming_ = confirmDelete_ = codeCopied_ = false;
    sub_ = kSubMain;
    note_.clear();
    if (show) show();
}

std::string CharMakerPage::title() const
{
    // (makerpolish: the name never translated, the words before it are: the whole line was looked up, so it stayed English)
    if (index_ < 0)
        return "Character Creator";
    return lang::tr("Character Creator") + " - " + draft_.name;
}

const charmaker::Preset* CharMakerPage::preview() const
{
    if (index_ >= 0)
        return &draft_;
    const auto& l = cm::library().list;
    if (listFocus_ >= 0 && size_t(listFocus_) < l.size() && l[size_t(listFocus_)].rigChar < 0)
        return &l[size_t(listFocus_)].preset;   // (makerpolish: the character the pointer / focus was last on)
    for (const cm::Entry& e : l)   // (makerpolish: a rigged mod character's preset is only its card's
        if (e.rigChar < 0)                          // placeholder, never what it looks like: not shown)
            return &e.preset;
    return nullptr;
}

void CharMakerPage::hover(int row)
{
    if (index_ < 0 && row >= 0 && size_t(row) < rowEntry_.size() && rowEntry_[size_t(row)] >= 0)
        listFocus_ = rowEntry_[size_t(row)];
}

bool CharMakerPage::readOnly() const
{
    const auto& l = cm::library().list;
    return index_ < 0 || index_ >= int(l.size()) || l[size_t(index_)].readOnly;
}

void CharMakerPage::edit(int index)
{
    const auto& l = cm::library().list;
    if (index < 0 || index >= int(l.size()) || l[size_t(index)].rigChar >= 0)   // (makerpolish: a rigged character: not the maker's)
        return;
    index_ = index;
    draft_ = l[size_t(index)].preset;
    opened_ = draft_;
    fresh();
    naming_ = confirmDelete_ = codeCopied_ = false;
    sub_ = kSubMain;
    note_.clear();
    if (show) show();
}

void CharMakerPage::fresh()
{
    last_ = saved_ = draft_;
    undo_.clear();
    undoTag_.clear();
    asking_ = false;
}

void CharMakerPage::commit(const char* tag)
{
    draft_ = cm::sanitized(draft_);
    confirmDelete_ = codeCopied_ = asking_ = false;   // (a change: the code copied before is not this character any more)
    if (!(draft_ == last_)) {
        if (!*tag || undoTag_ != tag)
            undo_.push_back(last_);
        if (undo_.size() > 200)
            undo_.erase(undo_.begin());
        last_ = draft_;
        note_.clear();
    }
    undoTag_ = tag;
    if (!saveAtOnce)
        return;
    saved_ = draft_;
    if (!readOnly() && !cm::saveEntry(index_, draft_))
        note_ = "Could not save the character file", noteAt_.clear();
    if (changed) changed();
}

void CharMakerPage::placeNote(std::vector<Frontend::Extra>& r)
{
    // (makerpolish: the note went after the last row, so with a long list or on a character's page (Copy Code: row 16
    // of 20) it was scrolled off: the player never saw "Code copied" / "Not a character code". Now right under the row
    // that made it, or at the page's top)
    if (note_.empty())
        return;
    size_t at = 0;
    for (size_t k = 0; k < r.size() && !noteAt_.empty(); ++k)
        if (r[k].name == noteAt_) {
            at = k + 1;
            break;
        }
    Frontend::Extra m;
    m.name = note_;
    m.info = true;
    r.insert(r.begin() + std::ptrdiff_t(at), m);
    if (index_ < 0 && at <= rowEntry_.size())
        rowEntry_.insert(rowEntry_.begin() + std::ptrdiff_t(at), -1);   // (the list's rows -> characters: shifted too)
}

std::vector<Frontend::Extra> CharMakerPage::rows()
{
    const bool unlocked = creatureUnlocked ? creatureUnlocked() : false;
    std::vector<Frontend::Extra> r;
    auto& lib = cm::library();
    if (index_ < 0) {
        Frontend::Extra n;
        n.name = "New Character";
        n.help = "A new character from the game's own bodies and parts, saved in your settings folder's characters folder";
        n.click = [this]() {
            cm::Preset p;
            p.name = cm::newEntryName();   // (v150fix B5: the player's own count, not the whole list's)
            const int i = cm::newEntry(prefDir, p);
            if (changed) changed();
            if (i >= 0)
                return edit(i);
            note_ = "Could not make the character file", noteAt_ = "New Character";   // (makerpolish: shown under the row)
            if (show) show();
        };
        r.push_back(n);
        Frontend::Extra pc;
        pc.name = "Paste Code";
        pc.help = kShareHelpText;
        pc.click = [this]() {
            cm::Preset p;
            const std::string code = paste ? paste() : std::string();
            if (!cm::fromShareCode(code, p)) {
                note_ = "Not a character code", noteAt_ = "Paste Code";   // (makerpolish: under the row, not past the list)
                if (show) show();
                return;
            }
            if (p.group() == cm::kCreature && !(creatureUnlocked && creatureUnlocked()))
                note_ = "Imported: Creature characters unlock after you clear the game once", noteAt_.clear();   // (the page's top)
            const int i = cm::newEntry(prefDir, p);
            if (changed) changed();
            if (i >= 0) {
                const std::string keep = note_;
                edit(i);
                note_ = keep;
                if (show) show();
            } else {
                note_ = "Could not make the character file", noteAt_ = "Paste Code";
                if (show) show();
            }
        };
        r.push_back(pc);
        int rigged = 0;
        rowEntry_.assign(r.size(), -1);
        for (size_t i = 0; i < lib.list.size(); ++i) {
            const cm::Entry& e = lib.list[i];
            if (e.rigChar >= 0) {   // (makerpolish: a rig mod's character (the HOTD2 pack's): its own model, nothing the
                ++rigged;           // maker can change, copy or share; its preset is only a placeholder: one line for them all)
                continue;
            }
            Frontend::Extra c;
            c.name = e.preset.name;
            c.raw = true;   // (a player's name: never translated)
            // (makerpolish: the row is raw for the player's name, so its value is translated here: it stayed English. Only
            // the group, or Locked: "Male, Thomas Rogan" was cut to "Male, Thomas Ro..." in the Classic style, and the
            // turntable shows the body of the row under the pointer)
            const bool locked = e.preset.group() == cm::kCreature && !unlocked;
            const std::string v = locked ? lang::tr("Locked") : e.readOnly ? lang::fmt("Mod: {name}", {{"name", e.mod}})
                                                                         : lang::tr(cm::groupName(e.preset.group()));
            c.value = [v]() { return v; };
            c.info = true;   // (makerpolish: opens the character, not a list: no dropdown arrow)
            c.help = e.readOnly ? "A mod's character (read-only): open it to copy it to your own" : "Open this character";
            if (locked)
                c.help = "Creature characters unlock after you clear the game once (any Chapter 4 finish)";
            c.click = [this, i]() { edit(int(i)); };
            rowEntry_.resize(r.size() + 1, -1), rowEntry_[r.size()] = int(i);   // (makerpolish: hover())
            r.push_back(c);
        }
        if (rigged > 0) {
            Frontend::Extra m;
            m.name = lang::fmt("Rigged characters from mods ({n}): pick them in Character Select", {{"n", std::to_string(rigged)}});
            m.raw = true;
            m.info = true;
            r.push_back(m);
        }
        placeNote(r);
        Frontend::Extra bk;
        bk.name = "Back";
        bk.help = "Back to the previous page (Escape)";
        bk.click = [this]() { if (back) back(); };
        r.push_back(bk);
        return r;
    }

    rowEntry_.clear();
    std::vector<Frontend::Extra> all = editRows(unlocked);
    return splitRows(std::move(all));
}

// a character's page: every row (rows() shows them in parts; view() takes its choices from them)
std::vector<Frontend::Extra> CharMakerPage::editRows(bool unlocked)
{
    std::vector<Frontend::Extra> r;
    auto groupOn = [unlocked](int g) { return !cm::bodiesOf(g).empty() && (g != cm::kCreature || unlocked); };
    const bool ro = readOnly() || (draft_.group() == cm::kCreature && !unlocked);   // (a locked Creature character: shown, not changed)
    auto commitFn = [this]() { commit("size"); };
    auto names = [](int group) {
        std::vector<std::string> v;
        for (const cm::Body& b : cm::bodiesOf(group))
            v.push_back(b.name);
        return v;
    };
    // a choice of a body of the group for a slot (kSlotBody: the body itself)
    // (creator2: the Magician after the creatures' bodies: a body only, none of his parts for others)
    auto typesOf = [this](int slot) {
        std::vector<int> t;
        for (const cm::Body& b : cm::bodiesOf(draft_.group())) t.push_back(b.type);
        if (slot == cm::kSlotBody && draft_.group() == cm::kCreature) t.push_back(cm::kMagicianType);
        return t;
    };
    auto bodyRow = [&](const char* name, const char* help, int slot) {
        Frontend::Extra e;
        e.name = name;
        e.help = help;
        e.choices = names(draft_.group());
        if (typesOf(slot).size() > e.choices.size()) e.choices.push_back("The Magician");
        auto get = [this, slot]() { return slot == cm::kSlotBody ? draft_.bodyType() : draft_.part[slot]; };
        e.value = [get]() { const cm::Body* b = cm::bodyOf(get()); return std::string(b ? b->name : get() == cm::kMagicianType ? "The Magician" : "-"); };
        e.choiceNow = [typesOf, slot, get]() {
            const auto v = typesOf(slot);
            for (size_t k = 0; k < v.size(); ++k)
                if (v[k] == get()) return int(k);
            return -1;
        };
        // maker2: the list as a grid of the bodies' / parts' pictures
        e.gridThumb = [this, typesOf, slot](int k, int& w, int& h) -> const std::vector<uint8_t>* {
            const auto v = typesOf(slot);
            if (!thumb || k < 0 || size_t(k) >= v.size())
                return nullptr;
            return thumb(slot, v[size_t(k)], w, h);
        };
        if (!ro) {
            auto set = [this, typesOf, slot](int k) {
                const auto v = typesOf(slot);
                if (v.empty()) return;
                k = (k % int(v.size()) + int(v.size())) % int(v.size());
                const int type = v[size_t(k)];
                if (slot != cm::kSlotBody) draft_.part[slot] = type;
                else if (type == cm::kMagicianType) draft_.special = cm::kMagician;
                else draft_.special = cm::kNoSpecial, draft_.body = type;
                if (slot == cm::kSlotBody)   // (creator: a body is the whole figure its picture shows; before, only the
                    for (int s = cm::kSlotHead; s < cm::kSlots; ++s)   // parts that were the old body's followed it: with none, nothing changed)
                        draft_.part[s] = draft_.body;
                commit();
                if (show) show();
            };
            e.pickAt = set;
            e.click = [set, now = e.choiceNow]() { set(now() + 1); };
            e.clickBack = [set, now = e.choiceNow]() { set(now() - 1); };
        }
        return e;
    };
    auto colorRow = [&](const char* name, const char* help, int tint) {
        Frontend::Extra e;
        e.name = name;
        e.help = help;
        if (draft_.tint[tint] >= 0) e.swatch = [this, tint]() { return uint32_t(std::max(draft_.tint[tint], 0)); };   // (makerpolish: the color itself)
        for (const auto& c : colors())
            e.choices.push_back(c.first);
        e.gridColor = [](int k) { return k >= 0 && size_t(k) < colors().size() ? colors()[size_t(k)].second : -1; };   // (maker2: swatches)
        e.choiceNow = [this, tint]() {
            for (size_t k = 0; k < colors().size(); ++k)
                if (colors()[k].second == draft_.tint[tint]) return int(k);
            return -1;
        };
        e.value = [this, tint, now = e.choiceNow]() {
            const int k = now();
            if (k >= 0) return std::string(colors()[size_t(k)].first);
            char b[16];
            std::snprintf(b, sizeof b, "#%06X", unsigned(draft_.tint[tint]) & 0xFFFFFFu);
            return std::string(b);
        };
        if (!ro) {
            auto set = [this, tint](int k) {
                const int n = int(colors().size());
                draft_.tint[tint] = colors()[size_t((k % n + n) % n)].second;
                commit();
                if (show) show();   // (makerpolish: the swatch follows)
            };
            e.pickAt = set;
            e.click = [set, now = e.choiceNow]() { set(now() + 1); };
            e.clickBack = [set, now = e.choiceNow]() { set(now() - 1); };
        }
        return e;
    };

    Frontend::Extra nm;
    nm.name = lang::tr("Name");   // (makerpolish: raw, so the player's name (the value) is never translated: "Back" stays "Back")
    nm.raw = true;
    nm.info = true;              // (makerpolish: typed, not a list: no dropdown arrow)
    nm.help = ro ? "A mod's character (read-only)" : "Click, then type the name (Enter keeps it, Escape cancels)";
    nm.value = [this]() { return draft_.name + (naming_ ? "_" : ""); };
    if (!ro)
        nm.click = [this]() {
            naming_ = true;
            nameBackup_ = draft_.name;
            if (show) show();
        };
    r.push_back(nm);

    Frontend::Extra gr;
    gr.name = "Group";
    gr.help = unlocked ? "Male, Female or Creature: the bodies and parts offered are the group's (they fit its skeleton)"
                       : "Male or Female: the bodies and parts offered are the group's. Creature: after you clear the game once";
    for (int g = 0; g < cm::kGroups; ++g)
        if (groupOn(g)) gr.choices.push_back(cm::groupName(g));
    gr.value = [this]() { return std::string(cm::groupName(draft_.group())); };
    gr.choiceNow = [this, groupOn]() {
        int k = 0;
        for (int g = 0; g < cm::kGroups; ++g)
            if (groupOn(g)) {
                if (g == draft_.group()) return k;
                ++k;
            }
        return -1;
    };
    if (!ro) {
        auto set = [this, groupOn](int k) {
            std::vector<int> gs;
            for (int g = 0; g < cm::kGroups; ++g)
                if (groupOn(g)) gs.push_back(g);
            const int g = gs[size_t((k % int(gs.size()) + int(gs.size())) % int(gs.size()))];
            if (g == draft_.group()) return;
            draft_.body = cm::bodiesOf(g).front().type, draft_.special = cm::kNoSpecial;
            for (int s = cm::kSlotHead; s < cm::kSlots; ++s)
                draft_.part[s] = draft_.body;
            commit();
            if (show) show();
        };
        gr.pickAt = set;
        gr.click = [set, now = gr.choiceNow]() { set(now() + 1); };
        gr.clickBack = [set, now = gr.choiceNow]() { set(now() - 1); };
    }
    r.push_back(gr);
    r.push_back(bodyRow("Body", "The base body (its motions: the women's for the Female group)", cm::kSlotBody));
    r.push_back(bodyRow("Head (Hair / Hat)", "The head, with its hair or hat, from another body of the group", cm::kSlotHead));
    r.push_back(bodyRow("Top", "The chest, arms and hands from another body of the group", cm::kSlotTop));
    r.push_back(bodyRow("Bottom", "The hips and legs from another body of the group", cm::kSlotBottom));
    r.push_back(sizeRow("Height", "The whole body taller or shorter", &draft_.height, cm::kHeightMin, cm::kHeightMax, 5, ro, commitFn));
    r.push_back(sizeRow("Build", "Every part wider and deeper, or slimmer", &draft_.build, cm::kBuildMin, cm::kBuildMax, 5, ro, commitFn));
    r.push_back(sizeRow("Head Size", "The head larger or smaller", &draft_.head, cm::kHeadMin, cm::kHeadMax, 10, ro, commitFn));
    r.push_back(colorRow("Skin Color", "The skin's color (the pixels of skin tone on every part)", cm::kTintSkin));
    r.push_back(colorRow("Hair Color", "The head's other pixels: hair, hat", cm::kTintHair));
    r.push_back(colorRow("Top Color", "The top's other pixels: the clothes", cm::kTintTop));
    r.push_back(colorRow("Bottom Color", "The bottom's other pixels: the clothes", cm::kTintBottom));
    {
        Frontend::Extra h;
        h.name = "Hurt Sound";
        h.help = "The cry when this character is hurt in play (Auto: by the body). Cut-scenes keep their own voices";
        for (int k = 0; k < cm::kHurts; ++k)
            h.choices.push_back(cm::hurtName(k));
        h.value = [this]() { return std::string(cm::hurtName(draft_.hurt)); };
        h.choiceNow = [this]() { return draft_.hurt; };
        if (!ro) {
            auto set = [this](int k) { draft_.hurt = (k % cm::kHurts + cm::kHurts) % cm::kHurts, commit(); };
            h.pickAt = set;
            h.click = [set, this]() { set(draft_.hurt + 1); };
            h.clickBack = [set, this]() { set(draft_.hurt - 1); };
        }
        r.push_back(h);
    }
    if (!ro) {   // makerpolish: every change is saved at once, so a way back: the character as its page opened
        Frontend::Extra u;
        u.name = "Undo Changes";
        u.help = "Puts this character back as it was when you opened it";
        u.off = [this]() { return draft_ == opened_ ? std::string("Nothing changed since you opened this character") : std::string(); };
        u.click = [this]() {
            draft_ = opened_;
            commit();
            if (show) show();
        };
        r.push_back(u);
    }
    Frontend::Extra cc;
    cc.name = "Copy Code";
    cc.help = kShareHelpText;
    cc.value = [this]() { return codeCopied_ ? std::string("Copied") : std::string(); };
    cc.info = true;
    cc.click = [this]() {
        if (copy) copy(cm::shareCode(draft_));
        codeCopied_ = true;   // (makerpolish: said on the row itself: a note under it was still scrolled off in the Remake style)
        if (show) show();
    };
    r.push_back(cc);
    Frontend::Extra cp;
    cp.name = ro ? "Copy to My Characters" : "Copy";
    cp.help = "A copy of this character in your own list";
    cp.click = [this, cpName = cp.name]() {
        const int i = cm::copyEntry(prefDir, index_);
        if (changed) changed();
        if (i >= 0)
            return edit(i);
        note_ = "Could not make the character file", noteAt_ = cpName;
        if (show) show();
    };
    r.push_back(cp);
    if (!readOnly()) {
        Frontend::Extra del;
        del.name = "Delete";
        del.help = "Removes this character's file (click twice)";
        del.value = [this]() { return confirmDelete_ ? std::string("Click again to delete") : std::string(); };
        del.click = [this]() {
            if (!confirmDelete_) {
                confirmDelete_ = true;
                if (show) show();
                return;
            }
            cm::deleteEntry(index_);
            index_ = -1;   // (makerpolish: the list's turntable: not the next character by its old index)
            if (changed) changed();
            open();
        };
        r.push_back(del);
    }
    return r;
}

std::vector<Frontend::Extra> CharMakerPage::splitRows(std::vector<Frontend::Extra> r)
{
    // the rows of one part of a character (openSub): the main ones, the colors, the sizes, or Undo / Copy Code / Copy / Delete.
    // No menu shows them (view() does); the unit tests drive the character's settings through them
    static const char* kSizes[] = {"Height", "Build", "Head Size"};
    static const char* kColors[] = {"Skin Color", "Hair Color", "Top Color", "Bottom Color"};
    static const char* kMore[] = {"Undo Changes", "Copy Code", "Copy", "Copy to My Characters", "Delete"};
    auto in = [](const std::string& n, const char* const* set, size_t k) {
        for (size_t i = 0; i < k; ++i)
            if (n == set[i]) return true;
        return false;
    };
    std::vector<Frontend::Extra> out;
    for (Frontend::Extra& e : r) {
        const bool size = in(e.name, kSizes, 3), color = in(e.name, kColors, 4), more = in(e.name, kMore, 5);
        if ((sub_ == kSubMain && !size && !color && !more) || (sub_ == kSubSize && size) || (sub_ == kSubColors && color) ||
            (sub_ == kSubMore && more))
            out.push_back(std::move(e));
    }
    placeNote(out);
    Frontend::Extra bk;
    bk.name = "Back";
    bk.help = "Back to the list (Escape)";
    bk.click = [this]() { back1(); };
    out.push_back(bk);
    return out;
}

void CharMakerPage::openSub(int sub)
{
    sub_ = sub;
    confirmDelete_ = false;
    if (show) show();
}

void CharMakerPage::back1()
{
    if (naming_)
        endEdit(true);
    if (index_ >= 0 && sub_ != kSubMain)
        openSub(kSubMain);
    else if (index_ >= 0 && !saveAtOnce && (asking_ || dirty())) {   // (creator: the question; Escape on it: back to the page)
        asking_ = !asking_;
        if (show) show();
    }
    else if (index_ >= 0)
        open();
    else if (back)
        back();
}

void CharMakerPage::typed(const std::string& text)
{
    if (!naming_)
        return;
    for (char c : text)   // (printable ASCII only: the name travels online and in codes)
        if (c >= 32 && c < 127 && draft_.name.size() < size_t(cm::kNameMax))
            draft_.name += c;
    if (show) show();
}

void CharMakerPage::backspace()
{
    if (naming_ && !draft_.name.empty())
        draft_.name.pop_back();
    if (show) show();
}

void CharMakerPage::pick(int dir)
{
    static const std::string kSet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -.";
    if (!naming_)
        return;
    if (draft_.name.empty())
        draft_.name = "A";
    else {
        char& c = draft_.name.back();
        size_t i = kSet.find(c);
        if (i == std::string::npos) i = 0;
        i = (i + kSet.size() + size_t(dir > 0 ? 1 : kSet.size() - 1)) % kSet.size();
        c = kSet[i];
    }
    if (show) show();
}

void CharMakerPage::pickNext()
{
    if (naming_ && draft_.name.size() < size_t(cm::kNameMax))
        draft_.name += draft_.name.empty() ? 'A' : draft_.name.back();
    if (show) show();
}

void CharMakerPage::endEdit(bool keep)
{
    if (!naming_)
        return;
    naming_ = false;
    if (!keep || draft_.name.find_first_not_of(' ') == std::string::npos)   // (makerpolish: an empty name keeps the old one,
        draft_.name = nameBackup_;                                           // not "Custom")
    commit();
    if (show) show();
}

}   // namespace hotd::game
