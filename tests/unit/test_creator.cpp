// creator (user 12-22, "Build it"): the Character Creator's page: its places at every window shape, its data
// (CharMakerPage::view), Save / Undo / Reset / the question when leaving, the custom colors (file, code, picker)
#include "check.h"

#include "game/charmaker_page.h"
#include "game/creator_view.h"
#include "game/hsv.h"

#include <filesystem>
#include <string>

using namespace hotd::game;
namespace cm = hotd::game::charmaker;

namespace {
cm::Preset male()
{
    cm::Preset p;
    p.name = "Test Man";
    p.body = 2;
    for (int s = cm::kSlotHead; s < cm::kSlots; ++s) p.part[s] = 2;
    return p;
}
struct Page {   // a page on one new character, as the menus use it
    std::string pref;
    CharMakerPage page;
    explicit Page(const char* dir, const cm::Preset& p = male())
    {
        pref = hotd::test::tempDir(dir);
        std::filesystem::remove_all(std::filesystem::path(pref) / "characters");
        cm::loadLibrary(pref, {});
        cm::newEntry(pref, p);
        page.prefDir = pref;
        page.saveAtOnce = false;
        page.creatureUnlocked = []() { return true; };
        page.openEntry(0);
    }
    ~Page() { std::filesystem::remove_all(std::filesystem::path(pref) / "characters"); cm::loadLibrary(pref, {}); }
    cm::Preset now() const { return *page.preview(); }
    static cm::Preset onDisk(const std::string& pref)
    {
        cm::loadLibrary(pref, {});
        return cm::library().list.empty() ? cm::Preset{} : cm::library().list[0].preset;
    }
    CreatorView::Button button(const char* label)
    {
        for (const auto& b : page.view().buttons)
            if (b.label == label) return b;
        return {};
    }
};
}   // namespace

TEST(creator, places_at_every_window_shape)
{
    // 4:3, 16:10, 3:2, 16:9, 21:9, 2.5:1 and the Classic page: nothing outside the panel, nothing on anything else
    for (const auto& [cw, classic] : {std::pair{640, true}, {640, false}, {720, false}, {768, false}, {854, false}, {1120, false}, {1200, false}}) {
        const CreatorLayout l = creatorLayout(cw, classic);
        CHECK(l.px >= 8 && l.px + l.pw <= cw - 8);
        CHECK(l.py + l.ph <= 480);
        CHECK(l.promptRow || cw - (l.px + l.pw) >= 104);   // (the prompts' column)
        CHECK(l.div1 >= l.cardX + l.card + 4);             // (the list, its divider, the character, the divider, the choices)
        CHECK(l.sx > l.div1 && l.sx + l.sw < l.div2 && l.div2 < l.gx);
        CHECK(l.sw >= 150);                                 // (room for a man in a coat)
        CHECK(l.gx + l.gw < l.barX && l.barX + 5 < l.px + l.pw - 6);
        CHECK(l.cols * CreatorLayout::kStepX - 6 <= l.gw);
        CHECK(l.gy + l.photoRows * CreatorLayout::kStepY - 4 <= l.nameY);   // (the photographs over the name, the name over the buttons)
        CHECK(l.nameY + 10 <= std::max(l.by, l.bx + 480 < l.gx ? 480 : l.by));
        CHECK(l.ly + 7 * l.rowH - 4 <= l.by);               // (all seven parts without scrolling)
        CHECK(l.captionY + 10 <= l.by);
        CHECK(l.by + l.bh <= l.py + l.ph);
        CHECK(l.squareCols() >= 6);
    }
    const CreatorLayout t = creatorLayout(854, false);   // (the approved picture's sizes, 16:9)
    CHECK_EQ(t.px, 60), CHECK_EQ(t.pw, 734), CHECK_EQ(t.py, 44), CHECK_EQ(t.ph, 398);   // (user 2026-12-28: the page centered, the prompts under it)
    CHECK_EQ(t.div1, 270), CHECK_EQ(t.div2, 556), CHECK_EQ(t.gx, 566), CHECK_EQ(t.barX, 775), CHECK_EQ(t.cardX, 224), CHECK_EQ(t.by, 411), CHECK_EQ(t.nameY, 395);
}

TEST(creator, parts_left_choices_right)
{
    Page t("creator_view");
    CreatorView v = t.page.view();
    CHECK_EQ(v.title, std::string("Character Creator"));
    CHECK_EQ(v.parts.size(), size_t(7));
    const char* names[] = {"Body", "Head", "Top", "Bottom", "Colors", "Size", "Hurt Sound"};
    using P = CreatorView::Part;
    const P::Kind kinds[] = {P::kPicture, P::kPicture, P::kPicture, P::kPicture, P::kSwatches, P::kSlider, P::kPlay};
    for (size_t k = 0; k < 7; ++k) {
        CHECK_EQ(v.parts[k].name, std::string(names[k]));
        CHECK_EQ(int(v.parts[k].kind), int(kinds[k]));   // (no picture card on Size and Hurt Sound: the user's words)
        v.parts[k].select();
        CHECK_EQ(t.page.part(), int(k));
        const CreatorView w = t.page.view();
        CHECK_EQ(int(w.grid), int(k <= 3 ? CreatorView::kPhotos : k == 4 ? CreatorView::kSquares : k == 5 ? CreatorView::kNone : CreatorView::kList));
        CHECK(k == 5 || (w.now >= 0 && size_t(w.now) < w.choices.size()));
        CHECK(!w.bars.empty() == (k == 4 || k == 5));
    }
    for (const char* b : {"Save", "Undo", "Reset", "Share Code", "Back"}) CHECK(bool(t.button(b).act));
    // the group: Body's tabs
    t.page.selectPart(CharMakerPage::kPartBody);
    v = t.page.view();
    CHECK_EQ(v.chips.size(), size_t(3));
    v.chips[2].pick();
    CHECK_EQ(t.now().group(), int(cm::kCreature));
    t.page.creatureUnlocked = []() { return false; };   // (locked: said, not picked)
    CHECK(t.page.view().chips[2].off && !t.page.view().chips[2].pick && !t.page.view().chips[0].off);
}

TEST(creator, every_choice_does_what_it_says)
{
    // each part's each choice changes that part (a body: the whole figure), each size and color its own value
    Page t("creator_options");
    const auto men = cm::bodiesOf(cm::kMale);
    for (int part = CharMakerPage::kPartBody; part <= CharMakerPage::kPartBottom; ++part) {
        t.page.selectPart(part);
        const size_t n = t.page.view().choices.size();
        CHECK(n > 0 && n <= men.size());
        for (size_t k = 0; k < n; ++k) {
            const cm::Preset before = t.now();
            const CreatorView v = t.page.view();
            v.choices[k].pick();
            const cm::Preset p = t.now();
            const int slot = part;   // (Part and Slot: the same order)
            const cm::Body* b = cm::bodyOf(slot == cm::kSlotBody ? p.body : p.part[slot]);
            CHECK(b && v.choices[k].name == b->name);
            if (slot == cm::kSlotBody)
                for (int s = cm::kSlotHead; s < cm::kSlots; ++s) CHECK_EQ(p.part[s], p.body);
            else
                CHECK_EQ(p.body, before.body);
            CHECK_EQ(t.page.view().now, int(k));
        }
    }
    const int tints[] = {cm::kTintSkin, cm::kTintHair, cm::kTintTop, cm::kTintBottom};
    t.page.selectPart(CharMakerPage::kPartColors);
    for (int c = 0; c < 4; ++c) {
        t.page.view().chips[size_t(c)].pick();
        for (size_t k = 0; k < CharMakerPage::colors().size(); ++k) {
            t.page.view().choices[k].pick();
            CHECK_EQ(t.now().tint[tints[c]], CharMakerPage::colors()[k].second);
        }
    }
    t.page.selectPart(CharMakerPage::kPartSize);
    int cm::Preset::*sizes[] = {&cm::Preset::height, &cm::Preset::build, &cm::Preset::head};
    for (int k = 0; k < 3; ++k) {
        t.page.view().bars[size_t(k)].set(0);
        const int lo = t.now().*sizes[k];
        t.page.view().bars[size_t(k)].set(t.page.view().bars[size_t(k)].max);
        CHECK(t.now().*sizes[k] > lo + 25);
    }
    int heard = -1;
    t.page.playHurt = [&](const cm::Preset& p) { heard = p.hurt; };
    t.page.selectPart(CharMakerPage::kPartHurt);
    for (int k = 0; k < cm::kHurts; ++k) {
        t.page.view().choices[size_t(k)].pick();
        CHECK_EQ(t.now().hurt, k);
        CHECK_EQ(heard, k);   // (picked: heard)
    }
    heard = -1;
    t.page.view().parts[CharMakerPage::kPartHurt].play();
    CHECK_EQ(heard, cm::kHurts - 1);
}

TEST(creator, hurt_sounds_are_different)
{
    // each hurt sound its own sound code; Auto the body's; the players' three cries in turn
    CHECK_EQ(cm::hurtCode(cm::kHurtRogan, 34, 0, 7, 8), 0xA01455u);
    CHECK_EQ(cm::hurtCode(cm::kHurtRogan, 34, 2, 7, 8), 0xA01455u);
    CHECK_EQ(cm::hurtCode(cm::kHurtG, 2, 1, 7, 8), 0xA01459u);
    CHECK_EQ(cm::hurtCode(cm::kHurtZombieA, 2, 0, 7, 8), 7u);
    CHECK_EQ(cm::hurtCode(cm::kHurtZombieB, 2, 0, 7, 8), 8u);
    CHECK_EQ(cm::hurtCode(cm::kHurtWoman, 2, 0, 7, 8), 0xA0F3FBu);
    CHECK_EQ(cm::hurtCode(cm::kHurtMan, 2, 0, 7, 8), 0xA0133Du);
    CHECK_EQ(cm::hurtCode(cm::kHurtAuto, 34, 0, 7, 8), 0xA0F3FBu);   // (Sophie: the woman's)
    CHECK_EQ(cm::hurtCode(cm::kHurtAuto, 13, 0, 7, 8), 0xA01458u);   // (G: his own)
}

TEST(creator, save_undo_reset_and_leaving)
{
    Page t("creator_save");
    const cm::Preset first = t.now();
    CHECK(!t.page.dirty() && !t.page.canUndo());
    CHECK(!t.button("Save").off.empty() && !t.button("Undo").off.empty() && !t.button("Reset").off.empty());
    t.page.selectPart(CharMakerPage::kPartTop);
    t.page.view().choices[1].pick();
    const cm::Preset second = t.now();
    CHECK(!(second == first) && t.page.dirty());
    CHECK(cm::library().list[0].preset == first);   // (not saved yet)
    for (float v : {0.2f, 0.4f, 0.6f}) t.page.setCustomColor(CharMakerPage::kColorTop, 0.5f, 0.5f, v);   // (a bar dragged: one step)
    t.page.undo();
    CHECK(t.now() == second);
    t.page.reset();
    CHECK(t.now() == first);   // (the body's own look, the name kept)
    CHECK(!t.button("Reset").off.empty());
    t.page.undo();             // (Reset can be undone)
    CHECK(t.now() == second);
    t.page.undo();
    CHECK(t.now() == first && !t.page.canUndo() && !t.page.dirty());
    // leaving with changes asks; Cancel stays, Don't Save drops them, Save keeps them
    t.page.view().choices[2].pick();
    const cm::Preset third = t.now();
    t.page.back1();
    CHECK(t.page.asking() && t.page.onEditPage());
    CHECK(bool(t.button("Don't Save").act));
    t.button("Cancel").act();
    CHECK(!t.page.asking() && t.page.onEditPage() && t.now() == third);
    t.page.back1();
    t.button("Don't Save").act();
    CHECK(!t.page.onEditPage());
    CHECK(cm::library().list[0].preset == first);
    t.page.openEntry(0);
    t.page.selectPart(CharMakerPage::kPartTop);
    t.page.view().choices[2].pick();
    t.button("Save").act();
    CHECK(!t.page.dirty());
    t.page.back1();   // (saved: no question)
    CHECK(!t.page.onEditPage());
    CHECK(Page::onDisk(t.pref) == third);
}

TEST(creator, custom_colors_travel)
{
    // any 24-bit color on the four parts: through the picker, the file, the online bytes and the share code; an old code
    // (made by the version before) still reads
    Page t("creator_custom");
    t.page.selectPart(CharMakerPage::kPartColors);
    for (int of = 0; of < 4; ++of) t.page.setCustomColor(of, 0.13f + 0.2f * float(of), 0.61f, 0.77f);
    const cm::Preset p = t.now();
    for (int k : {cm::kTintSkin, cm::kTintHair, cm::kTintTop, cm::kTintBottom}) {
        CHECK(p.tint[k] >= 0);
        for (const auto& [n, c] : CharMakerPage::colors()) CHECK(c != p.tint[k]);
    }
    CHECK_EQ(t.page.view().now, int(CharMakerPage::colors().size()));   // (the Custom square)
    CHECK_EQ(t.page.view().choices.back().color, int(CreatorView::kCustom));
    cm::Preset q;
    CHECK(cm::parse(cm::write(p), q) && q == p);
    CHECK(cm::fromShareCode(cm::shareCode(p), q) && q == p);
    CHECK_EQ(cm::shareCode(p).substr(0, 8), std::string("HOTD-C1-"));   // (the same version: older builds read it)
    // the bars: hue, saturation, brightness each its own
    const auto bars = t.page.view().bars;
    CHECK_EQ(bars.size(), size_t(3));
    bars[0].set(0);
    CHECK((t.now().tint[cm::kTintSkin] >> 16 & 255) == 196);   // (0.77 of 255: red the brightest)
    t.page.view().bars[1].set(0);
    const int grey = t.now().tint[cm::kTintSkin];
    CHECK((grey >> 16 & 255) == (grey & 255));
    t.page.view().bars[1].set(100);   // (the hue kept through grey)
    CHECK((t.now().tint[cm::kTintSkin] & 255) == 0 && (t.now().tint[cm::kTintSkin] >> 8 & 255) == 0);
    t.page.view().bars[2].set(0);
    CHECK_EQ(t.now().tint[cm::kTintSkin], 0);
}

TEST(creator, hsv_round_trip)
{
    for (int c = 0; c < 4096; ++c) {
        const uint32_t rgb = uint32_t((c & 15) * 17) << 16 | uint32_t((c >> 4 & 15) * 17) << 8 | uint32_t((c >> 8 & 15) * 17);
        float h[3] = {0, 0, 0};
        rgbToHsv(rgb, h);
        CHECK_EQ(hsvToRgb(h[0], h[1], h[2]), rgb);
    }
}

TEST(creator, list_page_edits_copies_deletes)
{
    Page t("creator_list");
    t.page.back1();
    CreatorView v = t.page.view();
    CHECK_EQ(v.key, std::string("list"));
    CHECK_EQ(v.parts.size(), size_t(1));
    auto side = [&](const char* n) {
        for (const auto& b : t.page.view().side)
            if (b.label == n) return b;
        return CreatorView::Button{};
    };
    side("Copy").act();
    v = t.page.view();
    CHECK_EQ(v.parts.size(), size_t(2));
    CHECK_EQ(v.part, 1);   // (the copy shown)
    CHECK_EQ(v.caption, std::string("Test Man 2"));
    side("Delete").act();
    CHECK_EQ(cm::library().list.size(), size_t(2));   // (asked first)
    side("Click again to delete").act();
    CHECK_EQ(cm::library().list.size(), size_t(1));
    side("Edit").act();
    CHECK(t.page.onEditPage());
}

TEST(creator, each_look_offered_once)
{
    // the researchers' lab coats and trousers are one model set each: one choice; every other type its own. A saved character
    // with another of them shows that choice as its current one and keeps its own number
    Page t("creator_looks");
    t.page.selectPart(CharMakerPage::kPartTop);
    CHECK_EQ(t.page.view().choices.size(), size_t(6));   // (Rogan, G, the second looks, the researchers', Dr. Curien)
    t.page.selectPart(CharMakerPage::kPartBottom);
    CHECK_EQ(t.page.view().choices.size(), size_t(6));
    t.page.selectPart(CharMakerPage::kPartHead);
    CHECK_EQ(t.page.view().choices.size(), size_t(11));
    cm::Preset p = male();
    for (int s = cm::kSlotHead; s < cm::kSlots; ++s) p.part[s] = 21;
    p.body = 21;
    Page u("creator_looks2", p);
    u.page.selectPart(CharMakerPage::kPartTop);
    const CreatorView v = u.page.view();
    CHECK(v.now >= 0 && v.choices[size_t(v.now)].name == "Researcher");
    CHECK_EQ(u.now().part[cm::kSlotTop], 21);
    for (const cm::Body& b : cm::bodies())
        for (int s : {cm::kSlotTop, cm::kSlotBottom}) {
            const int l = cm::sameLook(s, b.type);
            CHECK(cm::sameLook(s, l) == l && cm::groupOf(l) == b.group);
        }
}

TEST(creator, pc_models_have_every_choice_offered)
{
    // the 1998 PC files lack three cut creatures' models: with the PC models those are not offered, and a character with
    // one is drawn as a creature the PC has
    cm::Preset p = male();
    p.body = 11;
    for (int s = cm::kSlotHead; s < cm::kSlots; ++s) p.part[s] = 11;
    Page t("creator_pc", p);
    t.page.selectPart(CharMakerPage::kPartHead);
    const size_t all = t.page.view().choices.size();
    t.page.pcModels = []() { return true; };
    CHECK_EQ(t.page.view().choices.size(), all - 3);
    for (const cm::Body& b : cm::bodies()) {
        const int s = cm::pcStandIn(b.type);
        CHECK(cm::pcStandIn(s) == s && cm::groupOf(s) == b.group);
        for (int k : {cm::kTintSkin, cm::kTintTop, cm::kTintBottom}) CHECK(cm::ownColor(s, k, true) >= 0);
    }
}

TEST(creator, own_colors_shown)
{
    // the left list's swatches are plain colors: the chosen one, else the color the part has by itself; a color set and Own
    // again: back. Every type has a skin, a top and a bottom of its own
    Page t("creator_own");
    CreatorView v = t.page.view();
    CHECK_EQ(v.parts[CharMakerPage::kPartColors].value, std::string("Own"));
    for (int c = 0; c < 4; ++c) CHECK(v.parts[CharMakerPage::kPartColors].swatch[c] >= 0);
    CHECK_EQ(v.parts[CharMakerPage::kPartColors].swatch[2], cm::ownColor(2, cm::kTintTop, false));
    t.page.setCustomColor(CharMakerPage::kColorTop, 0.5f, 1.0f, 1.0f);
    CHECK_EQ(t.page.view().parts[CharMakerPage::kPartColors].swatch[2], 0x00FFFF);
    CHECK_EQ(t.page.view().parts[CharMakerPage::kPartColors].value, std::string("Custom"));
    for (const cm::Body& b : cm::bodies())
        for (int k : {cm::kTintSkin, cm::kTintTop, cm::kTintBottom}) CHECK(cm::ownColor(b.type, k, false) >= 0);
    CHECK_EQ(cm::ownColor(999, cm::kTintTop, false), -1);
}

TEST(creator, part_kinds)
{
    // which part takes which color: people: the head the skin and the hair, the hands skin only (the gun and the cuffs stay),
    // the chest clothes with the neck skin, the rest clothes; a bare creature's chest bare, a dressed one's clothes
    const auto kind = [](int type, int cls) { return cm::partKind(type, cls) & 7; };
    CHECK_EQ(kind(2, 1), int(cm::kPartFace)), CHECK_EQ(kind(2, 6), int(cm::kPartHand)), CHECK_EQ(kind(2, 8), int(cm::kPartChest));
    CHECK_EQ(kind(2, 2), int(cm::kPartCloth)), CHECK_EQ(kind(2, 9), int(cm::kPartCloth)), CHECK_EQ(kind(2, 12), int(cm::kPartCloth));
    CHECK_EQ(kind(60, 8), int(cm::kPartCloth));
    CHECK_EQ(kind(11, 8), int(cm::kPartBare)), CHECK_EQ(kind(11, cm::kClsBelly), int(cm::kPartBare)), CHECK_EQ(kind(11, 10), int(cm::kPartCloth));
    CHECK_EQ(kind(28, 8), int(cm::kPartColdChest)), CHECK_EQ(kind(28, 2), int(cm::kPartCloth)), CHECK_EQ(kind(30, 8), int(cm::kPartCloth));
    CHECK_EQ(kind(24, 10), int(cm::kPartBare));
    for (int cls : {2, 3, 4, 5}) CHECK_EQ(kind(30, cls), int(cm::kPartHand)), CHECK_EQ(kind(11, cls), int(cm::kPartBare));   // (Samson's bare arms beside his overalls: skin)
    CHECK((cm::partKind(30, 6) & cm::kPartArmed) != 0 && (cm::partKind(30, 7) & cm::kPartArmed) == 0);   // (the saw in one hand, the other empty)
    for (const cm::Body& b : cm::bodies())
        for (int cls = 0; cls <= cm::kClsBelly; ++cls) CHECK_EQ((cm::partKind(b.type, cls) & cm::kPartCreature) != 0, b.group == cm::kCreature);
}

TEST(creator, tops_and_bottoms_offered_only_when_they_meet)
{
    // the wide-waisted zombies' trousers are not offered with a thin torso (nor that torso with them), every other pair is;
    // an older character with such a pair (its file, its share code) loads with the nearest trousers that work
    int off = 0, pairs = 0;
    for (const cm::Body& t : cm::bodies())
        for (const cm::Body& b : cm::bodies()) {
            if (t.group != b.group) continue;
            ++pairs, off += cm::pairWorks(t.type, b.type) ? 0 : 1;
            const int w = cm::workingBottom(t.type, b.type);
            CHECK(cm::pairWorks(t.type, w) && cm::groupOf(w) == b.group);
            CHECK(!cm::pairWorks(t.type, b.type) || w == b.type);
            if (t.type == b.type) CHECK(cm::pairWorks(t.type, b.type));
        }
    CHECK_EQ(off, 40), CHECK_EQ(pairs, 11 * 11 + 6 * 6 + 17 * 17);
    cm::Preset p;
    CHECK(cm::parse("[character]\nbody = 11\ntop = 11\nbottom = 30\n", p));
    CHECK_EQ(p.part[cm::kSlotTop], 11), CHECK_EQ(p.part[cm::kSlotBottom], 11);
    CHECK(cm::parse("[character]\nbody = 33\ntop = 33\nbottom = 30\n", p));
    CHECK_EQ(p.part[cm::kSlotBottom], 30);
    p.body = 11;
    for (int s = cm::kSlotHead; s < cm::kSlots; ++s) p.part[s] = 11;
    Page t("creator_pairs", p);
    for (int part : {CharMakerPage::kPartTop, CharMakerPage::kPartBottom}) {
        t.page.selectPart(part);
        for (size_t k = 0; k < t.page.view().choices.size(); ++k) {
            t.page.view().choices[k].pick();
            CHECK_EQ(t.page.view().now, int(k));   // (what is offered stays as picked)
            CHECK(cm::pairWorks(t.now().part[cm::kSlotTop], t.now().part[cm::kSlotBottom]));
        }
    }
}

TEST(creator, joints_by_the_part_they_hang_from)
{
    // a small body: chest and hips on the body, an arm on the chest, a thigh on the hips, a foot on the thigh. On a body with
    // broad shoulders and long thighs the arm goes to the top's shoulder, the thigh to the hips' creature's, and the feet stay
    using T = cm::FitTree;
    auto tree = [](float shoulder, float waist, float hip, float knee) {
        return T{{9, 1, -1, 0, {0, 0, 0}}, {11, 2, 0, 0, {0, 0, hip}}, {15, 3, 1, 0, {knee, 0, 0}}, {8, 4, -1, 0, {0, waist, 0}}, {3, 5, 3, 0, {0, 0, shoulder}}};
    };
    const T broad = tree(3, 2, 1, -5), thin = tree(2, 1.5f, 0.75f, -4);
    cm::Preset p = male();
    p.body = 16;
    p.part[cm::kSlotHead] = 16, p.part[cm::kSlotTop] = 11, p.part[cm::kSlotBottom] = 16;
    const auto treeOf = [&](int type) -> const T& { return type == 16 ? broad : thin; };
    const float id[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    std::map<int, std::array<float, 12>> m;
    std::array<float, 12> at[6];
    for (const cm::FitNode& n : broad) {
        std::array<float, 12> a{1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
        for (size_t k = 0; k < 3; ++k) a[9 + k] = n.off[k] + (n.parent >= 0 ? at[broad[size_t(n.parent)].role][9 + k] : 0.0f);
        m[n.role] = at[n.role] = a;
    }
    const auto old = m;
    cm::fitParts(p, broad, treeOf, id, m);
    CHECK_NEAR(m[5][11] - m[4][11], 2.0f, 1e-4f);    // (the arm: Sam's shoulder)
    CHECK_NEAR(m[4][10] - m[1][10], 1.5f, 1e-4f);    // (the hips: Sam's chest's length)
    CHECK_NEAR(m[3][9] - m[2][9], -5.0f, 1e-4f);     // (the leg: Simon's own)
    for (size_t k = 9; k < 12; ++k) CHECK_NEAR(m[3][k], old.at(3)[k], 1e-4f);   // (the foot: where it stood)
    for (int s = cm::kSlotHead; s < cm::kSlots; ++s) p.part[s] = 16;
    m = old;
    cm::fitParts(p, broad, treeOf, id, m);           // (his own parts: nothing moves)
    for (const auto& [r, a] : m)
        for (size_t k = 0; k < 12; ++k) CHECK_NEAR(a[k], old.at(r)[k], 1e-4f);
}

TEST(creator, no_hair_no_hair_color)
{
    // a bald head: the Hair tab is off (its color would do nothing) and the page never stands on it
    Page t("creator_bald");
    t.page.selectPart(CharMakerPage::kPartColors);
    CHECK(!t.page.view().chips[1].off);
    t.page.selectColor(CharMakerPage::kColorHair);
    cm::Preset p = male();
    p.body = 32;   // (Gilmore: Sam's shaved head takes the hair color now; user's yes 2026-12-29)
    for (int s = cm::kSlotHead; s < cm::kSlots; ++s) p.part[s] = 32;
    Page u("creator_bald2", p);
    u.page.selectPart(CharMakerPage::kPartColors);
    u.page.selectColor(CharMakerPage::kColorHair);
    const CreatorView v = u.page.view();
    CHECK(v.chips[1].off && !v.chips[1].pick && !v.chips[1].now && v.chips[0].now);
}

TEST(creator, a_photographs_widget_says_which_picture_it_shows)
{
    // two pictures that differ in one place only, one not made yet: three marks (the menus' kept widgets go by them)
    std::vector<uint8_t> a(165 * 171 * 4, 40), b = a, none;
    for (size_t i = 4000; i < 4040; ++i) b[i] = 200;
    CHECK(pictureMark(&a) != pictureMark(&b));
    CHECK_EQ(pictureMark(&a), pictureMark(&a));
    CHECK_EQ(pictureMark(nullptr), std::string("0"));
    CHECK_EQ(pictureMark(&none), std::string("0"));
    CHECK(pictureMark(&a) != "0");
}
