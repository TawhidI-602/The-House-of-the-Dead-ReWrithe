// The Bodies Stay effect (game/bodies_stay.h). Draw only: nothing here writes the address space.
//
//  1. While the game draws a dying creature its models are kept each frame, placed in the world.
//  2. The first frame it leaves the body out (a corpse blinks 40 frames, then its task ends) the kept models are drawn
//     instead, if the body had come to rest: one still falling, or sinking into water, goes with the game's own.
//  3. So it lies until StayRule lets it go: then it fades out over half a second.
#include "game/bodies_stay.h"

#include "game/cosmods.h"
#include "game/draw_space.h"
#include "game/hotd2fx.h"
#include "game/ragdoll.h"
#include "game/runtime.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

namespace hotd::game {

namespace {
constexpr int kFadeFrames = 30;
constexpr uint64_t kBlink = 8;                // the game's blinks leave a body out for less than this many frames
constexpr float kRestStep = 0.02f;            // a part's step in a frame, world units (a zombie is ~16 high): lying still under it
constexpr uint32_t kOwnTask = 0xF4000000u;    // the kept bodies' own task / body numbers, once the game's slot is another's
} // namespace

BodiesStaySettings& bodiesStaySettings()
{
    static BodiesStaySettings s;
    return s;
}

void bodiesStayConfigure(bool on, const std::map<std::string, std::string>& values)
{
    BodiesStaySettings s;
    s.on = on;
    const auto it = values.find("time");
    if (it != values.end()) s.frames = it->second == "30 s" ? 1800 : it->second == "1 min" ? 3600 : 0;
    bodiesStaySettings() = s;
}

void StayRule::frame(int chapter, int area, bool cutScene, bool betweenRounds)
{
    if (chapter != chapter_ || area != area_) ++place_, chapter_ = chapter, area_ = area;
    if ((cutScene && !cut_) || (betweenRounds && !between_)) ++scene_;
    cut_ = cutScene, between_ = betweenRounds;
}

StayRule::Is StayRule::ask(StayHold& h, int frames, bool advance) const
{
    if (h.place < 0) h.place = place_, h.scene = scene_;
    if (h.place != place_) return Gone;
    if (h.scene != scene_ || (frames > 0 && h.age >= frames)) h.over = true;
    if (advance && !h.over) ++h.age;
    return h.over ? Fades : Stays;
}

class BodiesStay {
public:
    StayRule rule;
    void frame(Runtime& rt);
    void clear() { bodies_.clear(); }

private:
    struct Body {
        uint32_t body = 0, id = 0;
        int32_t serial = 0;
        uint64_t drawnAt = 0;
        bool rest = false;     // it lay still when last drawn
        bool kept = false;     // the game left it out: ours
        int faded = 0;
        StayHold hold;
        std::vector<DrawModel> models;
        std::vector<Runtime::SkinDraw> skins;
    };
    std::vector<Body> bodies_;
    uint32_t nextId_ = 1;
    uint64_t last_ = 0;
    int twice_ = 0;   // (testing: frames with a body drawn by the game and by us)
    int gone_ = 0;    // frames a body that still settled was not drawn (a blink; the check's)
    void keep(Runtime& rt, const std::map<uint32_t, std::vector<size_t>>& drawn);
    void draw(Runtime& rt, const Body& b, int faded) const;
};

// the dying bodies drawn this frame, as they lie
void BodiesStay::keep(Runtime& rt, const std::map<uint32_t, std::vector<size_t>>& drawn)
{
    auto& mem = rt.mem;
    for (const auto& [body, idx] : drawn) {
        if (!mem.mapped(body + 0x100) || !corpseType(mem.at<int16_t>(body + 0xCC)) || !creatureDying(rt, body)) continue;
        const int32_t serial = int32_t(mem.u32(body + 8));
        auto it = std::find_if(bodies_.begin(), bodies_.end(), [&](const Body& b) { return b.body == body && b.serial == serial; });
        if (it == bodies_.end()) {
            bodies_.push_back({});
            it = bodies_.end() - 1;
            it->body = body, it->serial = serial, it->id = nextId_++;
        }
        if (it->kept && it->hold.over) continue;   // (its time is up: not begun again by a blink's drawn frame)
        const std::vector<DrawModel> was = std::move(it->models);
        it->models.clear(), it->skins.clear();
        const int16_t type = mem.at<int16_t>(body + 0xCC);
        for (const size_t i : idx) {
            DrawModel d = rt.drawList[i];
            matToWorld(rt.camera, d.m);
            d.keptType = d.bloodType = type;
            if (d.part != 0 && mem.mapped(d.part + 0x38)) d.keptJoint = int16_t(mem.u32(d.part + 0x38));
            if (d.part != 0) d.bloodHue = creatureBloodHue(body);
            it->models.push_back(d);
        }
        for (Runtime::SkinDraw sd : rt.skinDraws)
            if (sd.body == body) {
                matToWorld(rt.camera, sd.a), matToWorld(rt.camera, sd.b);
                it->skins.push_back(sd);
            }
        float most = was.size() == it->models.size() ? 0.0f : 1.0f;
        for (size_t i = 0; i < was.size() && i < it->models.size(); ++i)
            if (!was[i].shadow)
                for (int k = 9; k < 12; ++k) most = std::max(most, std::fabs(was[i].m[k] - it->models[i].m[k]));
        it->rest = most < kRestStep * float(std::max<uint64_t>(rt.frameCount - it->drawnAt, 1));
        it->drawnAt = rt.frameCount;
    }
}

void BodiesStay::draw(Runtime& rt, const Body& b, int faded) const
{
    const uint8_t fade = uint8_t(std::clamp(faded * 255 / kFadeFrames, 0, 255));
    const uint32_t own = kOwnTask | b.id;
    for (DrawModel d : b.models) {
        matToCamera(rt.camera, d.m);
        d.dissolve = std::max(d.dissolve, fade);
        d.task = d.body = own;
        d.stays = true;
        rt.drawList.push_back(d);
    }
    for (Runtime::SkinDraw sd : b.skins) {
        matToCamera(rt.camera, sd.a), matToCamera(rt.camera, sd.b);
        sd.dissolve = std::max(sd.dissolve, fade);
        sd.body = own;
        rt.skinDraws.push_back(sd);
    }
}

void BodiesStay::frame(Runtime& rt)
{
    if (rt.frameCount + 600 < last_) clear(), last_ = 0;   // (a seek back: the cut-scene viewer)
    const bool advance = rt.frameCount > last_;            // (a netplay rollback's re-run of a frame only draws)
    if (advance) last_ = rt.frameCount;
    std::map<uint32_t, std::vector<size_t>> drawn;
    for (size_t i = 0; i < rt.drawList.size(); ++i) {
        const DrawModel& d = rt.drawList[i];
        if (d.body != 0 && d.part != 0 && !d.background && d.body < 0xF0000000u) drawn[d.body].push_back(i);
    }
    if (advance) keep(rt, drawn);
    int kept = 0;
    for (auto b = bodies_.rbegin(); b != bodies_.rend(); ++b) {   // (the newest first: the oldest are the ones too many)
        const bool shown = drawn.count(b->body) && int32_t(rt.mem.u32(b->body + 8)) == b->serial;
        if (!shown && !b->kept) b->kept = b->rest, b->faded = b->rest ? 0 : kFadeFrames;
        if (!b->kept) continue;
        const StayRule::Is is = rule.ask(b->hold, bodiesStaySettings().frames, advance);
        if (is == StayRule::Gone) b->faded = kFadeFrames;
        else if (is == StayRule::Fades || ++kept > StayRule::kMost) {
            b->hold.over = true;
            if (advance) ++b->faded;
        }
    }
    // the frame the game's task ends in (its serial 0): it was drawn once more, before Syndy's and Disiprin's falls are fitted to
    // their bodies: two bodies for a frame (user 2026-12-30: "their body flickers after dying"). Ours alone
    static const bool twice = std::getenv("HOTD_BODIES_TWICE") != nullptr;   // (testing: as before)
    for (const Body& b : bodies_) {
        if (!b.kept || b.faded >= kFadeFrames || !drawn.count(b.body) || rt.mem.u32(b.body + 8) != 0) continue;
        if (!twice) {
            std::erase_if(rt.drawList, [&](const DrawModel& d) { return d.body == b.body; });
            std::erase_if(rt.skinDraws, [&](const Runtime::SkinDraw& d) { return d.body == b.body; });
        }
        twice_ += std::any_of(rt.drawList.begin(), rt.drawList.end(), [&](const DrawModel& d) { return d.body == b.body; }) ? 1 : 0;
    }
    // the game's bodies blink before they go. One that still settles then is not ours yet (rest): it was gone for a frame or two
    // (user 2026-12-30, Disiprin's falls): shown as it lay the frame before
    static const bool blinks = std::getenv("HOTD_BODIES_BLINK") != nullptr;   // (testing: as before)
    for (const Body& b : bodies_) {
        if (b.kept || b.hold.over || drawn.count(b.body) || int32_t(rt.mem.u32(b.body + 8)) != b.serial || rt.frameCount - b.drawnAt > kBlink) continue;
        if (!blinks) draw(rt, b, 0);   // (whole: its fade counts from when it is ours)
        gone_ += std::none_of(rt.drawList.begin(), rt.drawList.end(), [&](const DrawModel& d) { return d.body == (kOwnTask | b.id) && d.dissolve < 255; }) ? 1 : 0;
    }
    for (const Body& b : bodies_)
        if (b.kept && b.faded < kFadeFrames && !(drawn.count(b.body) && int32_t(rt.mem.u32(b.body + 8)) == b.serial)) draw(rt, b, b.faded);
    if (advance)
        bodies_.erase(std::remove_if(bodies_.begin(), bodies_.end(),
                                     [&](const Body& b) { return b.faded >= kFadeFrames && b.drawnAt + 60 < rt.frameCount; }),
                      bodies_.end());
    static const bool trace = std::getenv("HOTD_BODIES_TRACE") != nullptr;   // (testing: how many lie there)
    if (trace && advance && rt.frameCount % 60 == 0)
        std::printf("bodies %llu: %d kept, %zu held, %d twice, %d gone\n", (unsigned long long)rt.frameCount, kept, bodies_.size(), twice_, gone_);
}

void bodiesStayRuleFrame(Runtime& rt)
{
    if (!bodiesStaySettings().on) {
        rt.bodiesStay.reset();
        return;
    }
    if (!rt.bodiesStay) rt.bodiesStay = std::make_shared<BodiesStay>();
    rt.bodiesStay->rule.frame(rt.mem.at<int8_t>(A::G::chapter), rt.textureArea, rt.letterbox > 0,
                              rt.survival.active() && rt.survival.phase == SurvivalMode::Break);
}

void bodiesStayFrame(Runtime& rt)
{
    if (!rt.bodiesStay) return;
    if (ragdollSettings().on || hotd2fxSettings().on) rt.bodiesStay->clear();   // (their own bodies stay by the same rule)
    else rt.bodiesStay->frame(rt);
}

const StayRule* bodiesStayRule(const Runtime& rt) { return rt.bodiesStay ? &rt.bodiesStay->rule : nullptr; }

} // namespace hotd::game
