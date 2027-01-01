// Gallery::showSubject (gallery.h): one model with its own mods, apart from the applied mods: the pack page's preview
// shows an option as it would be without applying it. Each in a stage of its own with only what it needs, its files read
// on a worker (the upload alone on the drawing thread), the last few kept and the page's other options read ahead
#include "game/cut_wounds.h"
#include "game/gallery.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <sstream>

namespace hotd::game {

namespace {
constexpr size_t kKept = 48;   // (a pack page's every look)
constexpr uint16_t kBloodRewrite = 0xFFFF;   // (no color's entry: written again)

// perf (2026-12-29): a chapter's stage has the texture pages of its every area (110 MB a look, 2 GB for a pack page); a
// look draws with its own area's, the cut creatures' wounds' and its models' own sets. The others keep their place in the
// list (a set is named by its index) with one empty texel and no table of the mods' pictures (2-4 MB a set on the graphics
// card). After the mods' build, which reads the pages
void trimSets(StageData& sd, StageReplacements& repl, const GalleryEntry& e)
{
    if (sd.source != Source::Arcade) return;
    std::set<size_t> used{0};
    for (const auto& [k, m] : sd.models) {
        if (m.preferredVariant >= 0) used.insert(size_t(m.preferredVariant));
        for (const Mesh& me : m.meshes) {
            if (me.variant >= 0) used.insert(size_t(me.variant));
            if (me.textureSet >= 0) used.insert(size_t(me.textureSet));
        }
    }
    const int area = e.type >= 0 ? galleryLook(e.type).area : e.area;
    std::set<int> donors;
    for (const int d : e.type >= 0 ? cutWoundDonors(e.type) : std::vector<int>{}) donors.insert(galleryLook(d).area);
    for (size_t i = 0; i < sd.textureSets.size(); ++i) {
        TextureSet& ts = sd.textureSets[i];
        if (used.count(i) || (ts.romArea > 0 && donors.count(ts.romArea)) || (area > 0 && ts.romArea == area)) continue;
        ts.width = ts.height = 1;
        ts.layers.assign(ts.layers.size(), std::vector<uint8_t>(1, 0));
        if (i < repl.sets.size()) repl.sets[i].clear();
    }
}
}

const std::vector<ModPack>& Gallery::view() const
{
    return subject_ ? subject_->view : texturePacks().active();
}

// (its color rows are forgotten with it: a later stage can get the same address)
void Gallery::releaseSubject(StageData& sd)
{
    renderer_.release(sd);
    std::erase_if(xlatRows_, [&](const auto& r) { return r.first.first == &sd; });
}

const StageData* Gallery::keepSubject(const std::string& sig, std::unique_ptr<StageData> sd)
{
    while (subjectUse_.size() >= kKept) {
        if (const auto it = subjects_.find(subjectUse_.front()); it != subjects_.end()) {
            releaseSubject(*it->second);
            subjects_.erase(it);
        }
        subjectUse_.erase(subjectUse_.begin());
    }
    subjectUse_.push_back(sig);
    return (subjects_[sig] = std::move(sd)).get();
}

void Gallery::dropSubjects()
{
    job_.reset();   // (waits for the worker)
    next_.clear();
    ahead_.reset();
    for (auto& [k, s] : subjects_) releaseSubject(*s);
    subjects_.clear();
    subjectUse_.clear();
    subject_.reset();
    drawnSubject_.clear();
}

std::vector<uint32_t> Gallery::entryModels(const GalleryEntry& e) const
{
    std::vector<uint32_t> out;
    if (e.type >= 0 && e.type < anim_.typeCount()) {
        for (const SkeletonNode& n : anim_.skeleton(e.type).nodes)
            if (n.model) out.push_back(n.model);
    } else if (e.type < 0) {   // a still entry: its own list
        std::istringstream ms(e.models);
        for (std::string h; ms >> h;) out.push_back(uint32_t(std::strtoul(h.c_str(), nullptr, 16)));
    }
    return out;
}

std::shared_ptr<Gallery::Subject> Gallery::makeSubject(const SubjectAsk& a) const
{
    const GalleryEntry* base = nullptr;
    for (const GalleryEntry& e : galleryEntries())
        if (a.entry.empty() ? e.type < 0 && !*e.file : a.entry == e.key) {
            base = &e;
            break;
        }
    if (!base || a.sig.empty()) return nullptr;
    auto one = std::make_shared<Subject>();
    one->sig = a.sig;
    one->view = a.view;
    one->blood = a.blood, one->motion = a.motion;
    one->entry = *base;
    one->entry.rigKind = 0, one->entry.rigIndex = -1;
    if (a.entry.empty()) {
        for (uint32_t id : a.still) {
            char b[16];
            std::snprintf(b, sizeof b, "%X ", id);
            one->models += b;
        }
        for (const SubjectAsk::Beside& s : a.beside) {   // (read with it; the first model stays the one shown)
            char b[16];
            std::snprintf(b, sizeof b, "%X ", s.id);
            one->models += b;
        }
        one->beside = a.beside;
        one->entry.type = -1, one->entry.chapter = 0;
        one->entry.models = one->models.c_str();
        one->entry.area = 0, one->entry.rows = "", one->entry.clay = false, one->entry.spin = false;
        one->entry.yaw = a.yaw, one->entry.levelGun = a.levelGun;
    }
    if (!a.rig.empty()) {
        one->entry.yaw = a.yaw;
        int n = 0;
        for (const ModPack& p : one->view)
            for (const ModPack::RigRepl& r : p.rigs) {
                if (r.file == a.rig && one->entry.rigKind == 0) one->entry.rigKind = 2, one->entry.rigIndex = n;
                ++n;
            }
    }
    return one;
}

void Gallery::startSubject(std::shared_ptr<Subject> one)
{
    // (a new reader each time: a reader keeps every model it was ever asked for)
    ahead_ = std::make_unique<ArcadeSource>(ArcadeConfig{paths_.regions, paths_.dumps, paths_.texsets, true, false});
    job_ = std::make_unique<Job>();
    job_->one = one;
    job_->built = std::async(std::launch::async, [this, one, arc = ahead_.get()]() {
        Built b;
        b.sd = prepareStage(Source::Arcade, one->entry.chapter, arc, arc, one.get());
        if (b.sd) {
            TexturePacks own;
            own.setActive(one->view);
            b.repl = own.build(*b.sd);
        }
        return b;
    });
}

void Gallery::pollSubjects()
{
    if (!open_) return;
    if (job_ && job_->built.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        Built b = job_->built.get();
        if (b.sd) {
            trimSets(*b.sd, b.repl, job_->one->entry);
            renderer_.upload(*b.sd, b.repl);
            finishStage(Source::Arcade, job_->one->entry.chapter, *b.sd);
            keepSubject(job_->one->sig, std::move(b.sd));
            bloodEntry_ = kBloodRewrite;
        }
        job_.reset();
        ahead_.reset();   // (its ROM files, 82 MB: the next look has a new reader)
        return;   // (one upload a frame)
    }
    if (job_ || source_ != Source::Arcade) return;
    if (subject_ && !subjects_.count(subject_->sig)) {   // the one asked for first
        startSubject(subject_);
        return;
    }
    while (!next_.empty()) {
        const SubjectAsk a = std::move(next_.front());
        next_.erase(next_.begin());
        if (subjects_.count(a.sig)) continue;
        if (auto one = makeSubject(a)) {
            startSubject(std::move(one));
            return;
        }
    }
}

const StageData* Gallery::subjectStage(Source s, int chapter)
{
    if (const auto it = subjects_.find(subject_->sig); it != subjects_.end()) return it->second.get();
    if (s == Source::Arcade) {
        pollSubjects();
        if (!subjects_.count(subject_->sig) && !job_) pollSubjects();   // (another's read just ended: this one starts now, no "could not be read" for a frame)
        const auto it = subjects_.find(subject_->sig);
        return it != subjects_.end() ? it->second.get() : nullptr;
    }
    // the PC files: read here (their reader is not shared with a worker)
    std::unique_ptr<StageData> sd = pc_ ? prepareStage(s, chapter, pc_.get(), arcade_.get(), subject_.get()) : nullptr;
    if (!sd) return nullptr;
    TexturePacks own;
    own.setActive(subject_->view);
    StageReplacements repl = own.build(*sd);
    trimSets(*sd, repl, subject_->entry);
    renderer_.upload(*sd, repl);
    finishStage(s, chapter, *sd);
    bloodEntry_ = kBloodRewrite;
    return keepSubject(subject_->sig, std::move(sd));
}

void Gallery::prefetch(std::vector<SubjectAsk> next)
{
    next_ = std::move(next);
}

bool Gallery::showSubject(const SubjectAsk& a)
{
    if (!open_) return false;
    if (subject_ && subject_->sig == a.sig) return true;
    std::shared_ptr<Subject> one = makeSubject(a);
    if (!one) return false;
    if (ArcadeSource::Skin regions; arcade_) arcade_->skinInfo(0, regions, 0);   // (its ROM data: draw's color tables)
    setRig(0, -1);
    subject_ = std::move(one);
    bloodEntry_ = kBloodRewrite;   // (another stage, or one uploaded since: draw writes the blood color again)
    if (const auto it = std::find(subjectUse_.begin(), subjectUse_.end(), a.sig); it != subjectUse_.end()) {
        subjectUse_.erase(it);
        subjectUse_.push_back(a.sig);
    }
    rigFromEntry(subject_->entry);
    pick();
    damageInit();
    resetView();
    settle();
    return true;
}

} // namespace hotd::game
