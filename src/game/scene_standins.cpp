// Scripted scenes: the actors' stand-ins from the game's own bodies and motions (game/scene_standins.h)
#include "game/scene_standins.h"

#include "assets/creature_pose.h"
#include "assets/rig.h"
#include "game/gallery.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>

namespace hotd::game {

namespace {

std::string bare(std::string s, const char* prefix)
{
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    const std::string p = prefix;
    if (s.rfind(p, 0) == 0) s = s.substr(p.size());
    return s;
}
bool number(const std::string& s, int& n)
{
    if (s.empty()) return false;
    char* end = nullptr;
    n = int(std::strtol(s.c_str(), &end, 0));
    return end && !*end;
}
// the chapter stage a type's models are loaded from (the Gallery's entry for it; else Chapter 1)
int chapterOf(int type)
{
    for (const GalleryEntry& e : galleryEntries())
        if (e.type == type) return e.chapter;
    return 0;
}

} // namespace

int SceneStandIns::typeOf(const std::string& name) const
{
    int n = -1;
    if (number(name, n)) return n >= 0 && n < anim_.typeCount() ? n : -1;
    const std::string want = bare(name, "bo_");
    for (int t = 0; t < anim_.typeCount(); ++t)
        if (!anim_.skeleton(t).nodes.empty() && bare(anim_.bodyName(t), "bo_") == want) return t;
    return -1;
}

int SceneStandIns::motionOf(const std::string& name) const
{
    int n = -1;
    if (number(name, n)) return n >= 0 && n < anim_.motionCount() ? n : -1;
    const std::string want = bare(name, "mo_");
    for (int m = 0; m < anim_.motionCount(); ++m)
        if (bare(anim_.motionName(m), "mo_") == want) return m;
    return -1;
}

bool SceneStandIns::open(const Paths& p, const std::vector<scene::Actor>& actors, Renderer& renderer,
                         std::vector<std::string>& notes, std::string& err)
{
    if (p.regions.empty() || !anim_.load(p.regions, err)) {
        if (err.empty()) err = "the stand-ins need the arcade files (the bodies' skeletons and motions)";
        return false;
    }
    arcade_ = std::make_unique<ArcadeSource>(ArcadeConfig{p.regions, p.dumps, p.texsets, true, false});
    if (!arcade_->available()) arcade_.reset();
    if (!p.pc.empty()) {
        pc_ = std::make_unique<PcSource>(PcConfig{p.pc, p.blood});
        if (!pc_->available()) pc_.reset();
    }
    if (!arcade_ && !pc_) { err = "no model source for the stand-ins"; return false; }
    // the source by the Models setting, else the other one
    const Source src = (p.preferPc && pc_) || !arcade_ ? Source::PC : Source::Arcade;
    AssetSource* as = src == Source::PC ? static_cast<AssetSource*>(pc_.get()) : static_cast<AssetSource*>(arcade_.get());
    // every actor's body: its chapter's models asked for, one stage load per chapter
    std::map<int, std::vector<uint32_t>> ids;
    for (size_t i = 0; i < actors.size(); ++i) {
        const scene::Actor& a = actors[i];
        if (a.standIn.empty()) continue;
        Body b;
        b.type = typeOf(a.standIn);
        if (b.type < 0) { notes.push_back("actor " + a.name + ": standin = " + a.standIn + ": not a body of the game"); continue; }
        b.motion = a.standInMotion.empty() ? -1 : motionOf(a.standInMotion);
        if (!a.standInMotion.empty() && b.motion < 0) notes.push_back("actor " + a.name + ": standin_motion = " + a.standInMotion + ": not a motion (held in its rest)");
        b.speed = a.standInSpeed, b.loop = a.standInLoop;
        if (b.motion < 0) {   // no motion: the body's standing frame, held
            // rigeng2 (the user, 12-21: "the HOTD1 Recap Curien's head is facing the wrong direction"): a body whose parts
            // are built for motions of its own (rig.h ownMotionPrefix: Dr. Curien's head model lies turned in its node)
            // stands in a frame of its own; held in the family's (a zombie's MO_s_zonbi) his head faced 97 degrees off
            const char* own = std::getenv("HOTD_STANDIN_FAMILY_FRAME") ? nullptr : rig::ownMotionPrefix(b.type);   // (testing: the mutant)
            int m = -1, f = 1;
            if (own && rig::standingFrame(anim_, b.type, own, m, f)) {
                b.motion = m, b.speed = 0, b.hold = f;
            } else {   // (assets/rig.h: the family's reference pose)
                const rig::GameRig g = rig::buildGameRig(anim_, b.type);
                if (g.standMotion >= 0) b.motion = g.standMotion, b.speed = 0;
            }
        }
        std::string head;
        if (b.motion >= 0 && b.speed == 0)
            if (const float d = rig::headOffOwnMeanDeg(anim_, b.type, b.motion, b.hold); d >= 0) {
                char t[96];
                std::snprintf(t, sizeof t, ", its head on the chest %.1f degrees from its own motions' mean", d);
                head = t;
            }
        notes.push_back("actor " + a.name + ": stand-in " + anim_.bodyName(b.type) + " (type " + std::to_string(b.type) + ")" +
                        (b.motion >= 0 ? (b.speed == 0 ? std::string(", held: ") : std::string(", ")) + "" + anim_.motionName(b.motion) + " (" + std::to_string(b.motion) + ", " +
                                             (b.speed == 0 ? "frame " + std::to_string(b.hold) + " of " : std::string()) + std::to_string(anim_.motionFrames(b.motion)) + " frames)" + head
                                       : std::string(", its rest")));
        float rr[9];
        importRotation(a.standInRotation.data(), rr);
        for (int k = 0; k < 9; ++k) b.r[k] = rr[k] * a.standInScale;
        for (int k = 0; k < 3; ++k) b.p[k] = a.standInOffset[size_t(k)];
        const int ch = chapterOf(b.type);
        for (const SkeletonNode& n : anim_.skeleton(b.type).nodes)
            if (n.model) ids[ch].push_back(n.model);
        b.chapter = ch;
        actors_[int(i)] = b;
    }
    for (auto& [ch, list] : ids) {
        as->requestModels(ch, list);
        std::string e;
        std::unique_ptr<StageData> sd = as->loadStage(ch, e);
        if (!sd) { notes.push_back(std::string("stand-ins: ") + sourceName(src) + " Chapter " + std::to_string(ch + 1) + ": " + e); continue; }
        renderer.upload(*sd);
        stages_[{int(src), ch}] = std::move(sd);
    }
    for (auto it = actors_.begin(); it != actors_.end();) {
        auto s = stages_.find({int(src), it->second.chapter});
        if (s == stages_.end()) { it = actors_.erase(it); continue; }
        it->second.stage = s->second.get();
        ++it;
    }
    // rigeng2: the arcade bodies in their in-game look (gallery.h galleryLook: the texture area the game draws them in and
    // its colour rows, as the Gallery and GameView take them). Without it Dr. Curien's face drew in his chapter's area
    // set: a striped pattern instead of his face and sunglasses. A set's rows: the first body's
    if (src == Source::Arcade && arcade_) {
        std::set<std::pair<const StageData*, int>> done;
        for (auto& [i, b] : actors_) {
            const GalleryLook look = galleryLook(b.type);
            if (look.area <= 0 || !b.stage) continue;
            for (size_t k = 0; k < b.stage->textureSets.size(); ++k)
                if (b.stage->textureSets[k].romArea == look.area) b.set = int(k);
            if (b.set < 0 || !done.insert({b.stage, b.set}).second) continue;
            std::vector<uint8_t> xlat;
            arcade_->colorXlat(look.area, parseColorRows(look.rows ? look.rows : ""), xlat);
            renderer.updateXlat(*b.stage, b.set, xlat);
        }
    }
    return true;
}

void SceneStandIns::close(Renderer& renderer)
{
    for (auto& [k, sd] : stages_) renderer.release(*sd);
    stages_.clear();
    actors_.clear();
    arcade_.reset();
    pc_.reset();
}

void SceneStandIns::begin()
{
    places_.clear();
    if (places_.capacity() < 4096) places_.reserve(4096);
}

void SceneStandIns::add(int actor, float t, const float r[9], const float p[3], std::vector<DrawItem>& out)
{
    auto it = actors_.find(actor);
    if (it == actors_.end()) return;
    const Body& b = it->second;
    const Skeleton& sk = anim_.skeleton(b.type);
    int frame = 1;
    if (b.motion >= 0) {
        const int n = std::max(1, anim_.motionFrames(b.motion));
        const int f = int(std::floor(std::max(0.0f, t) * b.speed));
        frame = b.speed == 0 ? std::clamp(b.hold, 1, n) : 1 + (b.loop ? f % n : std::min(f, n - 1));
        anim_.pose(b.type, b.motion, frame, pose_);
    } else {
        pose_.assign(sk.nodes.size(), Xform{});
        // the rest: each node at its parent's place plus its offset (z negated, as pose applies it)
        for (size_t i = 0; i < sk.nodes.size(); ++i) {
            const SkeletonNode& n = sk.nodes[i];
            Xform l;
            l.pos[0] = n.offset[0], l.pos[1] = n.offset[1], l.pos[2] = -n.offset[2];
            pose_[i] = n.parent >= 0 ? pose_[size_t(n.parent)] * l : l;
        }
    }
    // the actor's world turn / place, then the stand-in's own (offset, rotation, scale)
    Xform world, own;
    std::copy(r, r + 9, world.rot), std::copy(p, p + 3, world.pos);
    std::copy(b.r, b.r + 9, own.rot), std::copy(b.p, b.p + 3, own.pos);
    const Xform base = world * own;
    for (size_t i = 0; i < sk.nodes.size() && i < pose_.size(); ++i) {
        const SkeletonNode& n = sk.nodes[i];
        if (!n.model) continue;
        auto m = b.stage->models.find(n.model);
        if (m == b.stage->models.end()) continue;
        if (places_.size() >= places_.capacity()) return;   // (the placements must not move: items point at them)
        const Xform x = base * pose_[i];
        Placement pl;
        pl.id = n.model, pl.modelKey = n.model;
        std::copy(x.rot, x.rot + 9, pl.rot), std::copy(x.pos, x.pos + 3, pl.pos);
        places_.push_back(pl);
        DrawItem d;
        d.stage = b.stage, d.model = &m->second, d.placement = &places_.back();
        d.variant = d.model->preferredVariant;
        if (d.variant < 0 && !d.model->validVariants.empty()) d.variant = d.model->validVariants.front();
        if (d.variant < 0 && b.stage->source == Source::Arcade && !b.stage->textureSets.empty()) d.variant = 0;
        const std::vector<int>& ok = d.model->validVariants;   // (GameView's pickVariant: the look's set where it fits)
        if (b.set >= 0 && (ok.empty() || std::find(ok.begin(), ok.end(), b.set) != ok.end())) d.variant = b.set;
        out.push_back(d);
    }
}

} // namespace hotd::game
