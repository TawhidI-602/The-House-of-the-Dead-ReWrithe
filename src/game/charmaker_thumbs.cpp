// maker2: the Character Maker's picker pictures (charmaker_thumbs.h)
#include "game/charmaker_thumbs.h"
#include "game/charmaker_page.h"
#include "game/modchars.h"
#include "game/packparts.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>

namespace hotd::game {

namespace {
constexpr int kWorldBg = 1;   // (galleryBackgroundName: "Chapter 1 sky")
constexpr float kWorldYaw = 0, kWorldPitch = 14;   // (up: the dusk sky, the dark ground low)
}   // namespace

CharMakerThumbs::Frame CharMakerThumbs::frameFor(int slot)
{
    // creator (user 12-22: "the photo card needs rework because it cuts out stuff"): the head: the Character Select cards'
    // head-aimed camera far enough for every head's hair and hat with room above, the shoulders out of both sides; the
    // top / bottom: only that slot's parts (Gallery::onlySlot: no slice of the face, no half hands), whole; the body:
    // the whole figure
    switch (slot) {
    case charmaker::kSlotHead: return {true, 0, 3.0f, -0.05f, -0.05f};
    case charmaker::kSlotTop: return {false, -20, 0.98f, 0, 0};
    case charmaker::kSlotBottom: return {false, -20, 0.90f, 0, 0};
    default: return {false, -20, 0.86f, 0, 0};
    }
}

bool CharMakerThumbs::render(Gallery& g, int slot, int type, std::vector<uint8_t>& rgba, const charmaker::Preset* tint, int wound)
{
    if (type >= CharMakerPage::kPackThumb) {   // creator: a pack's character (packparts.h), its own whole body
        const int def = type - CharMakerPage::kPackThumb;
        charmaker::Preset q;
        const int gr = packparts::groupOf(def);
        if (gr < 0) return false;
        q.body = charmaker::bodiesOf(gr).front().type;
        std::fill(q.pack, q.pack + charmaker::kSlots, packparts::idOf(packparts::nameOf(def)));
        if (wound >= 0) q.setBlood(wound);
        g.setCustom(&q);
        // (a creature's top with its arms down as a person's: the zombies' stance holds them out to both sides, and the
        // torso came out tiny; user 12-28)
        // (a pack's Magician in HOTD1's Magician's pose, as Character Select: user 12-28)
        const bool magician = modchars::isMagician(modchars::list()[size_t(def)].c.rig);
        const bool zombie = gr == charmaker::kCreature && slot != charmaker::kSlotTop && !magician;
        const int stand = magician ? 76 : zombie ? 11 : 2;
        int at = 0;
        for (size_t e = 0; e < galleryEntries().size(); ++e)
            if (galleryEntries()[e].type == stand) { at = int(e); break; }
        const Frame fr = frameFor(slot);
        auto& h = g.portraitHead;
        h = {};
        if (fr.head || magician) h.on = true, h.asPlaced = magician, h.fovDeg = 30, h.headYaw = 25, h.frame = 1, h.lightDeg = 300, h.lightUp = 0.8f, h.armDrop = -18, h.rigTop = 0.10f, h.rigHeight = 0.62f;
        g.mixSlot = slot == charmaker::kSlotTop ? int(rig::kMixTop) : slot == charmaker::kSlotBottom ? int(rig::kMixBottom) : -1;
        const bool made = g.makePortrait(stand, at, magician ? "MO_boss4" : zombie ? "MO_z_kamae" : "MO_p_l_tomari", kW, kH, fr.yaw, 0, gr == charmaker::kCreature && !zombie && !magician ? 0.84f : fr.dist, fr.panX, fr.panY, rgba);
        g.mixSlot = -1;
        h = {};
        return made;
    }
    charmaker::Preset p;   // (the type alone: its own parts, sizes and colors)
    if (tint) p = *tint;
    if (type == charmaker::kMagicianType) p.special = charmaker::kMagician;
    else p.body = type;
    for (int s = charmaker::kSlotHead; s < charmaker::kSlots; ++s)
        p.part[s] = p.body;
    if (wound >= 0) p.setBlood(wound);
    g.setCustom(&p);
    int entry = 0;
    for (size_t e = 0; e < galleryEntries().size(); ++e)
        if (galleryEntries()[e].type == type) {
            entry = int(e);
            break;
        }
    const bool creature = p.group() == charmaker::kCreature;
    Frame f = frameFor(slot);
    if (f.head && type == 53) f.dist = 3.4f;   // (Robert: the PC model's hair stands higher)
    if (const char* d = std::getenv("HOTD_MAKER_HEADDIST"); d && f.head) f.dist = float(std::atof(d));   // (testing: the photo check's mutant)
    auto& ph = g.portraitHead;
    ph = {};
    if (f.head) {   // (the cards' head camera and light)
        ph.on = true, ph.fovDeg = 30, ph.headYaw = 25, ph.frame = 1;
        ph.lightDeg = 300, ph.lightUp = 0.8f, ph.armDrop = -18;
    }
    g.onlySlot = slot == charmaker::kSlotTop || slot == charmaker::kSlotBottom ? slot : -1;
    const bool ok = g.makePortrait(type, entry, p.special != charmaker::kNoSpecial ? "MO_boss4" : creature ? (slot == charmaker::kSlotTop && type != 84 ? "MO_z_walk_e" : "MO_z_kamae") : "MO_p_l_tomari", kW, kH, f.yaw, 0, f.dist, f.panX, f.panY, rgba);
    g.onlySlot = -1;
    ph = {};
    return ok;
}

const std::vector<uint8_t>* CharMakerThumbs::get(Source src, int slot, int type)
{
    const Key k{int(src), slot, type, wound};
    if (const auto it = pics_.find(k); it != pics_.end())
        return it->second.empty() ? nullptr : &it->second;
    if (!failed_ && std::find(want_.begin(), want_.end(), k) == want_.end())
        want_.push_back(k);
    return nullptr;
}

bool CharMakerThumbs::make(int most, const std::function<bool(Gallery&)>& open)
{
    if ((want_.empty() && worldState_ != 1) || failed_)
        return false;
    if (!gallery_.isOpen() && !(open && open(gallery_))) {
        failed_ = true;
        want_.clear();
        return false;
    }
    bool any = false;
    if (want_.empty() && worldState_ == 1) {   // (after the pictures asked for)
        worldState_ = 2;
        any = gallery_.makeWorld(kWorldBg, kWorldW, kWorldH, kWorldYaw, kWorldPitch, 3, world_);
    }
    for (int n = 0; n < most && !want_.empty(); ++n) {
        const Key k = want_.front();
        want_.erase(want_.begin());
        const auto t0 = std::chrono::steady_clock::now();
        const auto [src, slot, type, blood] = k;
        gallery_.setSource(Source(src));
        std::vector<uint8_t> rgba;
        render(gallery_, slot, type, rgba, nullptr, blood);
        pics_[k] = std::move(rgba);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        msTotal_ += ms, msMost_ = std::max(msMost_, ms);
        any = true;
    }
    return any;
}

const std::vector<uint8_t>* CharMakerThumbs::world(int& w, int& h)
{
    if (worldState_ == 0 && !failed_) worldState_ = 1;
    w = kWorldW, h = kWorldH;
    return world_.empty() ? nullptr : &world_;
}

void CharMakerThumbs::close()
{
    world_.clear();
    worldState_ = 0;
    if (gallery_.isOpen()) {
        gallery_.setCustom(nullptr);
        gallery_.close();
    }
    pics_.clear();
    want_.clear();
    failed_ = false;
}

}   // namespace hotd::game
