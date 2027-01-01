// creator2 (user 12-23: "creatures are able to customize their blood color and even choose rainbow", "I would also like the magician to be
// customizable too via color, however he can not have swappable body parts"): the Blood color and the Magician in the Character Creator
#include "check.h"

#include "game/charmaker_page.h"

#include <cstring>
#include <filesystem>
#include <string>

using namespace hotd::game;
namespace cm = hotd::game::charmaker;

namespace {
struct Page {
    std::string pref;
    CharMakerPage page;
    explicit Page(const char* dir, const cm::Preset& p)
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
};
cm::Preset sam()
{
    cm::Preset p;
    p.name = "Sam", p.body = 11;
    std::fill(p.part, p.part + cm::kSlots, 11);
    return p;
}
cm::Preset magician()
{
    cm::Preset p;
    p.name = "Type 0", p.special = cm::kMagician;
    return cm::sanitized(p);
}
int choice(const CreatorView& v, const char* name)
{
    for (size_t k = 0; k < v.choices.size(); ++k)
        if (v.choices[k].name == name) return int(k);
    return -1;
}
}   // namespace

TEST(creator, blood_tab_for_creatures_only)
{
    Page man("creator_blood1", cm::Preset{});
    man.page.selectPart(CharMakerPage::kPartColors);
    CHECK_EQ(man.page.view().chips.size(), size_t(4));
    Page t("creator_blood2", sam());
    t.page.selectPart(CharMakerPage::kPartColors);
    CHECK_EQ(t.page.view().chips.size(), size_t(5));
    CHECK_EQ(t.page.view().chips[4].name, std::string("Blood"));
    t.page.view().chips[4].pick();
    CreatorView v = t.page.view();
    CHECK_EQ(v.now, 0), CHECK_EQ(v.choices[0].name, std::string("Default"));
    CHECK_EQ(int(v.choices.size()), int(CharMakerPage::colors().size()) + 2);   // (Custom, Rainbow)
    const cm::Preset before = t.now();
    for (const char* n : {"Green", "Rainbow", "White", "Default", "Rainbow", "Blue"}) {
        t.page.view().choices[size_t(choice(v, n))].pick();
        CHECK_EQ(t.page.view().now, choice(v, n));
    }
    CHECK(!t.now().rainbow && t.now().blood() == 0x2848A8);
    for (int k : {cm::kTintSkin, cm::kTintHair, cm::kTintTop, cm::kTintBottom}) CHECK_EQ(t.now().tint[k], before.tint[k]);   // (nothing but the blood)
    t.page.setCustomColor(CharMakerPage::kColorBlood, 0.5f, 1.0f, 1.0f);
    CHECK_EQ(t.now().blood(), 0x00FFFF);
    CHECK_EQ(t.page.view().now, choice(t.page.view(), "Custom"));
    // a person: none (picked, or a file's)
    cm::Preset p = t.now();
    p.body = 2;
    std::fill(p.part, p.part + cm::kSlots, 2);
    CHECK_EQ(cm::sanitized(p).blood(), -1);
}

TEST(creator, blood_travels_and_old_codes_read)
{
    for (int c : {-1, 0x000000, 0x30A040, 0xFFFFFF, cm::kBloodRainbow})
        for (bool special : {false, true}) {
            cm::Preset p = special ? magician() : sam();
            p.setBlood(c), p.tint[cm::kTintSkin] = 0x123456;
            cm::Preset q;
            CHECK(cm::parse(cm::write(p), q) && q == p);
            CHECK(cm::fromShareCode(cm::shareCode(p), q) && q == p);
        }
    // a code of the version before: the same character, its blood the game's
    cm::Preset q;
    CHECK(cm::fromShareCode("HOTD-C1-ARA5CxhkZGQVj6BwAAAAEjRWAAAAcECQAFJlZCBFeWUAAAAAAAAAAAAAAAAAhl3aLQ", q));
    CHECK(q.name == "Red Eye" && q.body == 16 && q.part[cm::kSlotHead] == 57 && q.part[cm::kSlotTop] == 11 && q.part[cm::kSlotBottom] == 24);
    CHECK(q.tint[cm::kTintSkin] == 0x8FA070 && q.tint[cm::kTintEye] == 0x123456 && q.tint[cm::kTintBottom] == 0x704090 && q.blood() == -1 && q.special == 0);
    // (what an older version sees of new bytes: version 1 and the body unless he is special: that version it does not know)
    uint8_t b[cm::kWireBytes];
    cm::Preset p = sam();
    p.setBlood(cm::kBloodRainbow);
    cm::encode(p, b);
    CHECK(b[0] == cm::kWireVersion && b[1] == 11);
    cm::encode(magician(), b);
    CHECK(b[0] == cm::kWireSpecial);
    b[1] = 9;   // (no such special)
    CHECK(!cm::decode(b, sizeof b, q));
}

TEST(creator, magician_colors_only)
{
    // a picture of its own after the creatures' bodies; no Head / Top / Bottom / Size; five color areas; nothing of him for others
    Page t("creator_magician", sam());
    t.page.selectPart(CharMakerPage::kPartBody);
    const CreatorView v = t.page.view();
    const int m = choice(v, "The Magician");
    CHECK_EQ(m, int(v.choices.size()) - 1);
    v.choices[size_t(m)].pick();
    CHECK(t.now().special == cm::kMagician && t.now().bodyType() == cm::kMagicianType);
    CHECK_EQ(t.page.view().now, m);
    std::string names;
    for (const auto& p : t.page.view().parts) names += p.name + "|";
    CHECK_EQ(names, std::string("Body|Colors|Hurt Sound|"));
    for (size_t k = 0; k < 3; ++k) {
        t.page.view().parts[k].select();
        CHECK_EQ(t.page.view().part, int(k));
    }
    t.page.selectPart(CharMakerPage::kPartHead);   // (not his: the page never stands on it)
    CHECK_EQ(t.page.view().part, 1);
    std::string tabs;
    for (const auto& c : t.page.view().chips) tabs += c.name + "|";
    CHECK_EQ(tabs, std::string("Skin|Horns|Armor|Flesh|Blood|"));
    t.page.pcModels = []() { return true; };       // (the PC game's scar is black)
    CHECK(t.page.view().chips[4].off && !t.page.view().chips[4].pick && !t.page.view().chips[4].help.empty());
    t.page.pcModels = nullptr;
    // the parts of a preset stay the roster's: none can be his
    for (const cm::Body& b : cm::bodies()) CHECK(b.type != cm::kMagicianType);
    cm::Preset p = magician();
    p.height = 115, p.part[cm::kSlotHead] = 57;
    p = cm::sanitized(p);
    CHECK(p.height == 100 && p.part[cm::kSlotHead] == p.body);
    // back to a creature
    t.page.selectPart(CharMakerPage::kPartBody);
    t.page.view().choices[0].pick();
    CHECK(t.now().special == 0 && t.now().body == 11 && t.page.view().parts.size() == 7);
}

TEST(creator, wounds_follow_his_own_blood_first)
{
    cm::Preset p = sam();
    CHECK_EQ(cm::woundColor(p, -1, false, 0), -1);
    CHECK_EQ(cm::woundColor(p, 0x1E8A12, false, 0), 0x1E8A12);     // (Default: the game's Blood Color)
    p.setBlood(0x2848A8);
    CHECK_EQ(cm::woundColor(p, 0x1E8A12, false, 0), 0x2848A8);
    p.setBlood(cm::kBloodRainbow);
    CHECK(cm::woundColor(p, -1, false, 0.0) != cm::woundColor(p, -1, false, 1.0));
    CHECK_EQ(cm::woundColor(p, -1, false, 0.0), cm::woundColor(p, -1, false, 5.0));
    cm::Preset m = magician();
    CHECK_EQ(cm::woundColor(m, 0x1E8A12, false, 0), -1);           // (his scar: no Blood Color, only Rainbow Blood)
    CHECK_EQ(cm::woundColor(m, 0xFF00FF, true, 0), 0xFF00FF);
    CHECK_EQ(cm::woundColor(cm::Preset{}, 0x1E8A12, true, 0), -1); // (a person)
}
