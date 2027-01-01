// The Character Creator's page for a character of a pack's bodies (user 12-23: "follow the same rules too but for hotd2 only
// respectively"; game/packparts.h): the HOTD1 | HOTD2 tabs over the groups, and the pack's heads, tops and bottoms in the lists
#include "game/charmaker_page.h"
#include "game/charsel_tabs.h"
#include "game/modchars.h"
#include "game/packparts.h"

#include <algorithm>

namespace hotd::game {

namespace cm = charmaker;
namespace pp = packparts;

namespace {
std::string nameOf(int def)
{
    const auto& l = modchars::list();
    return def >= 0 && size_t(def) < l.size() ? l[size_t(def)].c.name : std::string("-");
}
}   // namespace

bool CharMakerPage::partShown(int part) const
{
    const bool whole = draft_.special != cm::kNoSpecial || (draft_.packed() && pp::usable(draft_) && pp::wholeOnly(pp::find(draft_.pack[cm::kSlotTop])));
    return !whole || part == kPartBody || part == kPartColors || part == kPartHurt;
}

std::vector<int> CharMakerPage::packChoices(int slot) const
{
    const int body = pp::find(draft_.pack[cm::kSlotBody]);
    if (slot == cm::kSlotBody || body < 0) return pp::bodies(draft_.group());
    if (slot == cm::kSlotHead) return pp::heads(body);
    return slot == cm::kSlotTop ? pp::tops(body, pp::find(draft_.pack[cm::kSlotBottom])) : pp::bottoms(body, pp::find(draft_.pack[cm::kSlotTop]));
}

void CharMakerPage::setPackBody(int def)
{
    const int g = pp::groupOf(def);
    if (g < 0) return;
    draft_.special = cm::kNoSpecial;
    draft_.body = cm::bodiesOf(g).front().type;
    std::fill(draft_.pack, draft_.pack + cm::kSlots, pp::idOf(pp::nameOf(def)));
}

// the page's data as view() has it for HOTD1's bodies, with this character's own parts in it
void CharMakerPage::packView(CreatorView& v, bool ro, bool unlocked)
{
    using V = CreatorView;
    const bool packed = draft_.packed();
    if (packed && v.note.empty() && !pp::usable(draft_)) v.note = "This character needs a pack that is not on";
    if (!pp::any() && !packed) return;   // (no pack that offers any)
    if (part_ == kPartBody) {
        const std::string pack = charsel::tabName([] {
            for (const modchars::Def& d : modchars::list())
                if (d.c.creatorGroup >= 0) return charsel::tabOfEntry(d.c.franchise, true);
            return int(charsel::kTabMods);
        }());
        for (int k = 0; k < 2; ++k) {
            V::Chip c;
            c.name = k ? pack : charsel::tabName(charsel::kTabHotd1);
            c.now = packed == (k == 1);
            c.help = "Heads, tops and bottoms only go with others of the same game";
            if (!ro && !c.now)
                c.pick = [this, k]() {
                    const int g = draft_.group();
                    if (k == 0) {
                        std::fill(draft_.pack, draft_.pack + cm::kSlots, 0u);
                        draft_.body = cm::bodiesOf(g).front().type;
                        std::fill(draft_.part, draft_.part + cm::kSlots, draft_.body);
                    } else
                        for (int q : {g, int(cm::kMale), int(cm::kFemale)})   // (a pack without this group: its first)
                            if (const auto b = pp::bodies(q); !b.empty()) {
                                setPackBody(b.front());
                                break;
                            }
                    commit();
                    if (show) show();
                };
            v.tabs.push_back(std::move(c));
        }
    }
    if (!packed) return;

    // the left list: the parts' names and pictures
    for (V::Part& p : v.parts) {
        const int slot = p.name == "Body" ? int(cm::kSlotBody) : p.name == "Head" ? int(cm::kSlotHead) : p.name == "Top" ? int(cm::kSlotTop) : p.name == "Bottom" ? int(cm::kSlotBottom) : -1;
        if (slot < 0) continue;
        const int def = pp::find(draft_.pack[slot]);
        if (slot != cm::kSlotBody) p.value = nameOf(def), p.rawValue = true;
        p.picture = [this, slot, def](int& w, int& h) -> const std::vector<uint8_t>* { return thumb && def >= 0 ? thumb(slot, kPackThumb + def, w, h) : nullptr; };
    }
    if (part_ > kPartBottom) return;

    // the right column
    const int slot = part_;
    if (slot == cm::kSlotBody) {
        v.chips.clear();
        for (int g = 0; g < cm::kGroups; ++g) {
            V::Chip c;
            c.name = cm::groupName(g);
            c.now = g == draft_.group();
            const bool locked = g == cm::kCreature && !unlocked, none = pp::bodies(g).empty();
            c.off = locked || none;
            c.help = locked ? kUnlockHelp : "";
            if (!c.off && !ro)
                c.pick = [this, g]() {
                    if (g == draft_.group()) return;
                    setPackBody(pp::bodies(g).front());
                    commit();
                    if (show) show();
                };
            v.chips.push_back(std::move(c));
        }
    }
    v.grid = V::kPhotos;
    v.choices.clear();
    v.now = -1;
    for (int def : packChoices(slot)) {
        V::Choice c;
        c.name = nameOf(def);
        c.picture = [this, slot, def](int& w, int& h) -> const std::vector<uint8_t>* { return thumb ? thumb(slot, kPackThumb + def, w, h) : nullptr; };
        const uint32_t id = pp::idOf(pp::nameOf(def));
        if (!ro)
            c.pick = [this, slot, def, id]() {
                if (slot == cm::kSlotBody) setPackBody(def);
                else draft_.pack[slot] = id;
                commit();
                if (show) show();
            };
        if (id == draft_.pack[slot]) v.now = int(v.choices.size());
        v.choices.push_back(std::move(c));
    }
}

}   // namespace hotd::game
