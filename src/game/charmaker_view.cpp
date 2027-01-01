// The Character Creator's page as data (CharMakerPage::view; creator_view.h, drawn by frontend_creator.cpp), and what only
// that page has: Save / the question when leaving, Undo a step at a time, Reset, the custom colors
#include "game/body_blood.h"
#include "game/charmaker_page.h"
#include "game/hsv.h"
#include "game/lang.h"
#include "game/packparts.h"

#include <algorithm>
#include <cstdio>

namespace hotd::game {

namespace cm = charmaker;

namespace {
constexpr int kTintOf[CharMakerPage::kColorCount] = {cm::kTintSkin, cm::kTintHair, cm::kTintTop, cm::kTintBottom, cm::kTintBlood, cm::kTintVeins, cm::kTintWorms};
constexpr int kRed = 0xB01818;
constexpr const char* kRowOf[CharMakerPage::kPartCount] = {"Body", "Head (Hair / Hat)", "Top", "Bottom", "", "", "Hurt Sound"};
constexpr const char* kNoChange = "Nothing has changed";

const Frontend::Extra* rowNamed(const std::vector<Frontend::Extra>& rows, const std::string& name)
{
    for (const Frontend::Extra& e : rows)
        if (e.name == name) return &e;
    return nullptr;
}
}   // namespace

bool CharMakerPage::dirty() const { return index_ >= 0 && !(draft_ == saved_); }

bool CharMakerPage::save()
{
    if (readOnly())
        return false;
    const bool ok = cm::saveEntry(index_, draft_);
    if (ok) saved_ = draft_;
    asking_ = false;
    note_ = ok ? "Saved" : "Could not save the character file", noteAt_.clear();
    if (changed) changed();
    if (show) show();
    return ok;
}

void CharMakerPage::leave(bool keep)
{
    if (keep && !save())
        return;
    asking_ = false;
    if (!keep) draft_ = saved_;
    open();
}

void CharMakerPage::undo()
{
    if (undo_.empty())
        return;
    const cm::Preset p = undo_.back();
    undo_.pop_back();
    draft_ = last_ = p;   // (last_ too: going back is no new step)
    undoTag_.clear();
    note_.clear();
    commit();
    if (show) show();
}

void CharMakerPage::reset()
{
    cm::Preset p;   // (the sizes, the colors, the hurt sound as a new character's)
    p.name = draft_.name, p.body = draft_.body, p.special = draft_.special;
    std::fill(p.pack, p.pack + cm::kSlots, draft_.pack[cm::kSlotBody]);
    for (int s = cm::kSlotHead; s < cm::kSlots; ++s) p.part[s] = p.body;
    draft_ = p;
    commit();
    if (show) show();
}

void CharMakerPage::selectPart(int part)
{
    part_ = std::clamp(part, 0, kPartCount - 1);
    asking_ = false;
    if (show) show();
}

int CharMakerPage::colorCount() const
{
    return draft_.group() != cm::kCreature ? int(kColorBlood) : packparts::magician(draft_) ? int(kColorCount) : int(kColorVeins);
}

void CharMakerPage::selectColor(int of)
{
    color_ = std::clamp(of, 0, kColorCount - 1);
    if (show) show();
}

void CharMakerPage::setCustomColor(int of, float h, float s, float v)
{
    if (of < 0 || of >= kColorCount)
        return;
    hsv_[of][0] = std::clamp(h, 0.0f, 1.0f), hsv_[of][1] = std::clamp(s, 0.0f, 1.0f), hsv_[of][2] = std::clamp(v, 0.0f, 1.0f);
    const int rgb = int(hsvToRgb(hsv_[of][0], hsv_[of][1], hsv_[of][2]));
    if (of == kColorBlood) draft_.setBlood(rgb);
    else draft_.tint[kTintOf[of]] = rgb;
    commit(("color" + std::to_string(of)).c_str());
    if (show) show();
}

// the color a part has by itself (its slot's creature's own; -1: it has none: a bald head's hair)
int CharMakerPage::ownColorOf(int of) const
{
    static const int kSlotOf[kColorCount] = {cm::kSlotHead, cm::kSlotHead, cm::kSlotTop, cm::kSlotBottom, cm::kSlotBody, cm::kSlotBody, cm::kSlotBody};
    if (of == kColorBlood) {
        cm::Preset plain = draft_;
        plain.setBlood(-1);
        if (const int own = bodyblood::ofPreset(plain); own != -1) return own == bodyblood::kPainted ? kRed : own;   // (game/body_blood.h)
        return gameBlood && gameBlood() >= 0 ? gameBlood() : kRed;
    }
    if (draft_.packed()) return packparts::ownColor(draft_, kTintOf[of]);
    return cm::ownColor(draft_.partType(kSlotOf[of]), kTintOf[of], pcModels && pcModels());
}

CreatorView CharMakerPage::view()
{
    if (index_ < 0)
        return listView();
    const bool magician = draft_.special == cm::kMagician;
    const bool packMagician = packparts::magician(draft_);
    const bool noScar = magician && pcModels && pcModels();   // (the PC game painted it black)
    if (((color_ == kColorHair || color_ >= kColorVeins) && ownColorOf(color_) < 0) || color_ >= colorCount() || (color_ == kColorBlood && noScar)) color_ = kColorSkin;
    if (!partShown(part_)) part_ = kPartColors;
    using V = CreatorView;
    const bool unlocked = creatureUnlocked ? creatureUnlocked() : false;
    const bool ro = readOnly() || (draft_.group() == cm::kCreature && !unlocked);
    const std::vector<Frontend::Extra> rows = editRows(unlocked);
    V v;
    v.title = "Character Creator";
    v.key = "character" + std::to_string(index_);
    v.caption = draft_.name;
    v.typing = naming_;
    v.ask = asking_;
    if (const Frontend::Extra* nm = rowNamed(rows, lang::tr("Name"))) v.rename = nm->click;
    v.note = asking_ ? "Save the changes?" : note_;
    v.back = [this]() { back1(); };

    // the left list
    for (int k = 0; k < kPartCount; ++k) {
        if (!partShown(k)) continue;
        if (k == part_) v.part = int(v.parts.size());
        V::Part p;
        p.select = [this, k]() { selectPart(k); };
        if (const Frontend::Extra* e = rowNamed(rows, kRowOf[k])) {
            p.name = k == kPartHead ? "Head" : e->name, p.help = e->help;
            p.value = k == kPartBody ? (magician ? "The Magician" : cm::groupName(draft_.group())) : e->value ? e->value() : std::string();
            if (e->gridThumb) {
                p.kind = V::Part::kPicture;
                p.zoom = k == kPartBody ? 2.3f : 1.0f;
                p.picture = [thumb = e->gridThumb, now = e->choiceNow()](int& w, int& h) { return thumb(now, w, h); };
            }
        }
        if (k == kPartColors) {
            p.name = "Colors", p.help = packMagician ? "Skin, horns, armor, flesh, blood, vein and worm colors" : magician ? "Skin, horns, armor, flesh and scar colors" : colorCount() > 4 ? "Skin, hair, top, bottom and blood colors" : "Skin, hair, top and bottom colors";
            p.swatches = noScar ? 4 : colorCount();
            bool own = true;
            for (int c = 0; c < p.swatches; ++c) {   // (none chosen: the color the character has by himself)
                p.swatch[c] = c == kColorBlood ? draft_.blood() : draft_.tint[kTintOf[c]], own = own && p.swatch[c] < 0;
                if (p.swatch[c] < 0) p.swatch[c] = ownColorOf(c);
                if (p.swatch[c] == cm::kBloodRainbow) p.swatch[c] = V::kRainbow;
            }
            p.value = own ? "Own" : "Custom";
            p.kind = V::Part::kSwatches;
        } else if (k == kPartSize) {
            p.name = "Size", p.help = "Height, build and head size";
            p.value = std::to_string(draft_.height) + "%", p.rawValue = true;
            p.kind = V::Part::kSlider;
            if (const Frontend::Extra* e = rowNamed(rows, "Height")) {
                p.bar = e->barGet(), p.barMax = e->barMax, p.barStep = e->barStep;
                if (e->barSet) p.barSet = [this, set = e->barSet](int b) { part_ = kPartSize, set(b); if (show) show(); };
            }
        } else if (k == kPartHurt) {
            p.kind = V::Part::kPlay;
            p.play = [this]() { if (playHurt) playHurt(draft_); };
        }
        v.parts.push_back(std::move(p));
    }

    // the right column: the selected part's choices
    if (part_ == kPartBody) {
        if (const Frontend::Extra* g = rowNamed(rows, "Group"))
            for (int k = 0, n = 0; k < cm::kGroups; ++k) {
                V::Chip c;
                c.name = cm::groupName(k);
                c.now = k == draft_.group();
                c.off = n >= int(g->choices.size()) || g->choices[size_t(n)] != c.name;
                c.help = c.off ? kUnlockHelp : "";
                if (!c.off) {
                    if (g->pickAt) c.pick = [pick = g->pickAt, n]() { pick(n); };
                    ++n;
                }
                v.chips.push_back(std::move(c));
            }
    } else
        v.heading = part_ == kPartColors ? std::string() : v.parts[size_t(v.part)].name;
    if (part_ <= kPartBottom || part_ == kPartHurt) {
        if (const Frontend::Extra* e = rowNamed(rows, kRowOf[part_])) {
            v.grid = part_ == kPartHurt ? V::kList : V::kPhotos;
            int now = e->choiceNow ? e->choiceNow() : -1;
            // the tops / bottoms: each look once (sameLook: the researchers' coats are one), and only those that go with
            // the other half (pairWorks)
            const int slot = part_;   // (Part and Slot: the same order)
            const auto bodies = cm::bodiesOf(draft_.group());
            const bool halves = slot == cm::kSlotTop || slot == cm::kSlotBottom;
            if (halves)
                for (int k = 0; k < int(bodies.size()); ++k)
                    if (bodies[size_t(k)].type == cm::sameLook(slot, draft_.part[slot])) now = k;
            for (int k = 0; k < int(e->choices.size()); ++k) {
                if (part_ <= kPartBottom && size_t(k) < bodies.size() && pcModels && pcModels() && cm::pcStandIn(bodies[size_t(k)].type) != bodies[size_t(k)].type) continue;
                if (halves && size_t(k) < bodies.size()) {
                    const int t = bodies[size_t(k)].type;
                    if (cm::sameLook(slot, t) != t || !cm::pairWorks(slot == cm::kSlotTop ? t : draft_.part[cm::kSlotTop], slot == cm::kSlotBottom ? t : draft_.part[cm::kSlotBottom])) continue;
                }
                V::Choice c;
                c.name = e->choices[size_t(k)];
                if (e->gridThumb) c.picture = [thumb = e->gridThumb, k](int& w, int& h) { return thumb(k, w, h); };
                if (e->pickAt)
                    c.pick = [this, pick = e->pickAt, k]() {
                        pick(k);
                        if (part_ == kPartHurt && playHurt) playHurt(draft_);
                        if (show) show();
                    };
                if (k == now) v.now = int(v.choices.size());
                v.choices.push_back(std::move(c));
            }
        }
    } else if (part_ == kPartColors) {
        static const char* kNames[2][kColorCount] = {{"Skin", "Hair", "Top", "Bottom", "Blood", "", ""}, {"Skin", "Horns", "Armor", "Flesh", "Blood", "Veins", "Worms"}};
        for (int k = 0; k < colorCount(); ++k) {
            V::Chip c;
            c.name = kNames[magician || packMagician ? 1 : 0][k], c.now = k == color_;
            c.off = ((k == kColorHair || k >= kColorVeins) && ownColorOf(k) < 0) || (k == kColorBlood && noScar);   // (a bald head: that color has nothing to go on)
            if (k == kColorBlood && noScar) c.help = "With the PC models his scar stays black";
            if (!c.off) c.pick = [this, k]() { selectColor(k); };
            v.chips.push_back(std::move(c));
        }
        const int tint = kTintOf[color_], cur = color_ == kColorBlood ? draft_.blood() : draft_.tint[tint];
        const bool blood = color_ == kColorBlood;
        if (cur >= 0 && cur <= 0xFFFFFF) rgbToHsv(uint32_t(cur), hsv_[color_]);
        v.grid = V::kSquares;
        auto set = [this, tint, blood](int rgb) {
            return [this, tint, rgb, blood]() {
                if (blood) draft_.setBlood(rgb);
                else draft_.tint[tint] = rgb;
                commit();
                if (show) show();
            };
        };
        for (const auto& [name, rgb] : colors()) {
            V::Choice c;
            c.name = blood && rgb < 0 ? "Default" : name, c.color = rgb < 0 ? V::kOwn : rgb;
            if (rgb < 0) c.own = ownColorOf(color_);
            if (!ro) c.pick = set(rgb);
            if (rgb == cur) v.now = int(v.choices.size());
            v.choices.push_back(std::move(c));
        }
        V::Choice c;
        c.name = "Custom", c.color = V::kCustom;
        const float* q = hsv_[color_];
        if (!ro) c.pick = set(int(hsvToRgb(q[0], q[1], q[2])));
        if (v.now < 0 && cur != cm::kBloodRainbow) v.now = int(v.choices.size());
        v.choices.push_back(std::move(c));
        if (blood) {   // (user 12-23: "and even choose rainbow")
            V::Choice r;
            r.name = "Rainbow", r.color = V::kRainbow;
            if (!ro) r.pick = set(cm::kBloodRainbow);
            if (cur == cm::kBloodRainbow) v.now = int(v.choices.size());
            v.choices.push_back(std::move(r));
        }
        static const char* kBars[3] = {"Hue", "Saturation", "Brightness"};
        for (int k = 0; k < 3; ++k) {
            V::Bar b;
            b.name = kBars[k];
            b.max = k == 0 ? 360 : 100, b.step = k == 0 ? 5 : 2;
            b.at = int(std::lround(q[k] * float(b.max)));
            b.value = std::to_string(b.at) + (k == 0 ? "\xC2\xB0" : "%");
            b.look = V::Bar::Look(V::Bar::kHue + k);
            std::copy(q, q + 3, b.hsv);
            if (!ro)
                b.set = [this, k, of = color_, max = b.max](int at) {
                    float n[3] = {hsv_[of][0], hsv_[of][1], hsv_[of][2]};
                    n[k] = std::min(float(at) / float(max), k == 0 ? 0.9999f : 1.0f);
                    setCustomColor(of, n[0], n[1], n[2]);
                };
            v.bars.push_back(std::move(b));
        }
    } else
        for (const char* n : {"Height", "Build", "Head Size"})
            if (const Frontend::Extra* e = rowNamed(rows, n)) {
                V::Bar b;
                b.name = n, b.value = e->value();
                b.at = e->barGet(), b.max = e->barMax, b.step = e->barStep;
                if (e->barSet) b.set = [this, set = e->barSet](int at) { set(at); if (show) show(); };
                v.bars.push_back(std::move(b));
            }

    packView(v, ro, unlocked);

    // the bottom buttons
    auto button = [&](const char* label, int width, const char* help, std::function<void()> act, const std::string& off = {}) {
        v.buttons.push_back({label, help, off, std::move(act), width});
    };
    if (asking_) {
        button("Save", 100, "", [this]() { leave(true); });
        button("Don't Save", 130, "", [this]() { leave(false); });
        button("Cancel", 100, "", [this]() { back1(); });
        return v;
    }
    auto share = [this]() {
        if (copy) copy(cm::shareCode(draft_));
        note_ = "Code copied";
        if (show) show();
    };
    if (ro) {
        button("Copy to My Characters", 200, "A copy of this character in your own list", [this]() {
            const int i = cm::copyEntry(prefDir, index_);
            if (changed) changed();
            if (i >= 0) edit(i);
        });
        button("Share Code", 124, kShareHelpText, share);
    } else {
        button("Save", 72, "", [this]() { save(); }, dirty() ? "" : kNoChange);
        button("Undo", 72, "", [this]() { undo(); }, canUndo() ? "" : kNoChange);
        cm::Preset own;
        own.name = draft_.name, own.body = draft_.body, own.special = draft_.special;
        std::fill(own.pack, own.pack + cm::kSlots, draft_.pack[cm::kSlotBody]);
        for (int s = cm::kSlotHead; s < cm::kSlots; ++s) own.part[s] = own.body;
        button("Reset", 78, "The body's own head, clothes, colors and sizes", [this]() { reset(); }, draft_ == own ? kNoChange : "");
        button("Share Code", 124, kShareHelpText, share);
    }
    moveButton(v);
    button("Back", 72, "Back to the list (Escape)", [this]() { back1(); });
    return v;
}

void CharMakerPage::moveButton(CreatorView& v)
{
    if (!moving || !toggleMoving) return;
    v.buttons.push_back({moving() ? "Pause" : "Play", "", "", [this]() {
        toggleMoving();
        if (show) show();
    }, 84});
}

CreatorView CharMakerPage::listView()
{
    using V = CreatorView;
    const bool unlocked = creatureUnlocked ? creatureUnlocked() : false;
    const std::vector<Frontend::Extra> rows = this->rows();   // (the list's: rowEntry_ says which character each is)
    const auto& lib = cm::library().list;
    V v;
    v.title = "Character Creator";
    v.key = "list";
    v.note = note_;
    v.back = [this]() { back1(); };
    const cm::Preset* shown = preview();
    int now = -1;
    v.part = -1;
    for (size_t r = 0; r < rows.size() && r < rowEntry_.size(); ++r) {
        const int i = rowEntry_[r];
        if (i < 0) continue;
        V::Part p;
        p.name = rows[r].name, p.rawName = true;
        p.value = rows[r].value ? rows[r].value() : std::string(), p.rawValue = true;   // (rows(): translated)
        const bool cur = shown == &lib[size_t(i)].preset;
        if (cur) v.part = int(v.parts.size()), now = i;
        p.select = [this, i, cur]() {   // (the one shown clicked again: opened)
            if (cur && !cm::library().list[size_t(i)].readOnly) return edit(i);
            listFocus_ = i, confirmDelete_ = false, note_.clear();
            if (show) show();
        };
        v.parts.push_back(std::move(p));
    }
    if (now >= 0) {
        const cm::Entry& e = lib[size_t(now)];
        const bool locked = e.preset.group() == cm::kCreature && !unlocked;
        v.caption = e.preset.name;
        auto side = [&](const char* label, const char* help, std::function<void()> act, const std::string& off = {}) { v.side.push_back({label, help, off, std::move(act), 0}); };
        side("Edit", "Open this character", [this, now]() { edit(now); }, e.readOnly ? "A mod's character (read-only)" : locked ? kUnlockHelp : "");
        side(e.readOnly ? "Copy to My Characters" : "Copy", "A copy of this character in your own list", [this, now]() {
            const int i = cm::copyEntry(prefDir, now);
            if (changed) changed();
            if (i >= 0) listFocus_ = i;
            else note_ = "Could not make the character file";
            if (show) show();
        });
        side("Share Code", kShareHelpText, [this, now]() {
            if (copy) copy(cm::shareCode(cm::library().list[size_t(now)].preset));
            note_ = "Code copied";
            if (show) show();
        });
        if (!e.readOnly)
            side(confirmDelete_ ? "Click again to delete" : "Delete", "Removes this character's file (click twice)", [this, now]() {
                if (!confirmDelete_) {
                    confirmDelete_ = true;
                    if (show) show();
                    return;
                }
                cm::deleteEntry(now);
                confirmDelete_ = false, listFocus_ = std::max(0, now - 1);
                if (changed) changed();
                if (show) show();
            });
    }
    for (const Frontend::Extra& e : rows)
        if (e.info && !e.click && e.raw && !e.value)   // (the rigged characters' line)
            v.info = lang::wrapColumns(e.name, 30);
    for (const Frontend::Extra& e : rows)
        if (e.name == "New Character" || e.name == "Paste Code")
            v.buttons.push_back({e.name, e.help, "", e.click, e.name == "Paste Code" ? 130 : 160});
    moveButton(v);
    v.buttons.push_back({"Back", "Back to the previous page (Escape)", "", [this]() { back1(); }, 72});
    return v;
}

}   // namespace hotd::game
