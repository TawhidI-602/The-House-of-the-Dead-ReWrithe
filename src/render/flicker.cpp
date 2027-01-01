#include "render/flicker.h"

#include <algorithm>

namespace hotd {

static int popcount8(uint8_t v) { int n = 0; for (; v; v &= uint8_t(v - 1)) ++n; return n; }

uint32_t FlickerDetector::intern(const std::string& name, uint64_t group)
{
    auto it = byName_.find(name);
    if (it != byName_.end()) return it->second;
    const uint32_t id = uint32_t(names_.size());
    names_.push_back(name);
    groups_.push_back(group);
    byName_.emplace(name, id);
    return id;
}

const char* FlickerDetector::kindName(Kind k)
{
    return k == Kind::Tie ? "tie" : k == Kind::Visibility ? "visibility" : k == Kind::Blink ? "blink" : k == Kind::Edge ? "edge" : "lod";
}

// a Visibility pair whose frames come every second frame (at least 4, three quarters of the steps exactly 2 apart) is the
// game's own blink-out
static FlickerDetector::Kind finalKind(const FlickerDetector::Region& r)
{
    using K = FlickerDetector::Kind;
    if (r.kind == K::Tie && r.judged >= 12 && r.sensitive * 4 < r.judged) return K::Edge;   // (under a quarter move with a depth probe)
    if (r.kind != K::Visibility || r.frames.size() < 4) return r.kind;
    size_t two = 0;
    for (size_t i = 1; i < r.frames.size(); ++i) two += r.frames[i] - r.frames[i - 1] == 2;
    return two * 4 >= (r.frames.size() - 1) * 3 ? K::Blink : r.kind;
}

void FlickerDetector::probeDepth(const std::vector<uint8_t>& sensitive)
{
    for (const auto& [p, key] : lastFlagged_) {
        Region& r = acc_[key].r;
        ++r.judged;
        if (p < sensitive.size() && sensitive[p]) ++r.sensitive;
    }
    lastFlagged_.clear();
}

size_t FlickerDetector::flickerFrames(Kind k) const
{
    std::map<uint64_t, int> f;
    for (const auto& [key, a] : acc_)
        if (finalKind(a.r) == k)
            for (uint64_t fr : a.r.frames) f[fr] = 1;
    return f.size();
}

size_t FlickerDetector::flickerFrames() const
{
    std::map<uint64_t, int> f;
    for (const auto& [key, a] : acc_)
        if (finalKind(a.r) != Kind::Blink && finalKind(a.r) != Kind::Edge)
            for (uint64_t fr : a.r.frames) f[fr] = 1;
    return f.size();
}

void FlickerDetector::feed(uint64_t frame, int w, int h, const std::vector<uint32_t>& ids)
{
    lastFlagged_.clear();
    mask_.clear();
    // a gap in the frame numbers (a restart, a skipped frame) breaks the sequence
    if (have_ > 0 && (histFrame_[0] + 1 != frame || hist_[0].size() != ids.size())) { have_ = 0; pxHist_.clear(); }
    for (int i = 3; i > 0; --i) {
        hist_[i].swap(hist_[i - 1]);
        counts_[i].swap(counts_[i - 1]);
        histFrame_[i] = histFrame_[i - 1];
    }
    hist_[0] = ids;
    histFrame_[0] = frame;
    counts_[0].assign(names_.size(), 0);
    for (uint32_t v : ids) ++counts_[0][v];
    ++fed_;
    if (have_ < 4) ++have_;
    if (have_ >= 3) {
        const std::vector<uint32_t>* f[4] = {&hist_[0], &hist_[1], &hist_[2], have_ >= 4 ? &hist_[3] : nullptr};
        scan(frame, w, h, f, counts_);
    }
}

void FlickerDetector::scan(uint64_t frame, int w, int h, const std::vector<uint32_t>* f[4], const std::vector<uint32_t> counts[4])
{
    // pixel p: now = f[0], one ago = f[1] ...: A (now) == A (two ago) != B (one ago): a one-frame flicker;
    // A (now) == A (three ago) != B, B == B (one and two ago): a two-frame one
    struct Cell { uint64_t n = 0; int x0 = 1 << 30, y0 = 1 << 30, x1 = -1, y1 = -1; };
    std::map<uint64_t, Cell> found;
    std::vector<std::pair<size_t, uint64_t>> flagged;
    mask_.clear();
    const std::vector<uint32_t>&n0 = *f[0], &n1 = *f[1], &n2 = *f[2];
    const size_t total = size_t(w) * size_t(h);
    for (size_t p = 0; p < total; ++p) {
        const uint32_t a = n0[p], b = n1[p];
        if (a == b) continue;
        const bool one = n2[p] == a;
        const bool two = !one && f[3] && (*f[3])[p] == a && n2[p] == b;
        if (!one && !two) continue;
        Cell& c = found[(uint64_t(a) << 32) | b];
        flagged.emplace_back(p, (uint64_t(a) << 32) | b);
        ++c.n;
        const int x = int(p % size_t(w)), y = int(p / size_t(w));
        c.x0 = std::min(c.x0, x), c.x1 = std::max(c.x1, x), c.y0 = std::min(c.y0, y), c.y1 = std::max(c.y1, y);
    }
    // thin features (railings, branches, wires, limbs) and edges that slide by a pixel or two (a camera that shakes) toggle a pixel A, B, A just by moving a fraction of a
    // pixel; a flicker covers an area, so a pixel counts only when all 8 neighbours
    // were flagged with the same pair (a 3 x 3 block)
    std::vector<uint64_t> flagKey(total, 0);
    for (const auto& [p, key] : flagged) flagKey[p] = key + 1;
    std::vector<std::pair<size_t, uint64_t>> solid;
    for (const auto& [p, key] : flagged) {
        const int x = int(p % size_t(w)), y = int(p / size_t(w));
        auto same = [&](int dx, int dy) {
            const int xx = x + dx, yy = y + dy;
            return xx >= 0 && yy >= 0 && xx < w && yy < h && flagKey[size_t(yy) * size_t(w) + size_t(xx)] == key + 1;
        };
        bool all = true;
        for (int dy = -1; dy <= 1 && all; ++dy)
            for (int dx = -1; dx <= 1 && all; ++dx) all = same(dx, dy);
        if (all) solid.emplace_back(p, key);
    }
    flagged.swap(solid);
    // a flicker repeats: the same pixel toggles again and again (the camera moves a hair every frame, the tie flips each
    // time); a one-off (a muzzle flash, a hit decal, an enemy's limb swinging back) does not. A pixel counts when it was
    // flagged in at least repeat_ of the last 8 frames
    if (pxHist_.size() != total) pxHist_.assign(total, 0);
    for (uint8_t& v : pxHist_) v = uint8_t(v << 1);
    for (const auto& [p, key] : flagged) pxHist_[p] |= 1;
    {
        std::vector<std::pair<size_t, uint64_t>> rep;
        for (const auto& [p, key] : flagged)
            if (popcount8(pxHist_[p]) >= repeat_) rep.emplace_back(p, key);
        flagged.swap(rep);
    }
    found.clear();
    for (const auto& [p, key] : flagged) {
        Cell& c = found[key];
        ++c.n;
        const int x = int(p % size_t(w)), y = int(p / size_t(w));
        c.x0 = std::min(c.x0, x), c.x1 = std::max(c.x1, x), c.y0 = std::min(c.y0, y), c.y1 = std::max(c.y1, y);
    }
    for (const auto& [key, c] : found) {
        if (c.n < uint64_t(minPixels_)) continue;
        const uint32_t a = uint32_t(key >> 32), b = uint32_t(key & 0xffffffffu);
        // the frame the toggle happened in is one ago (the flicker's middle): a visibility toggle = an item with no pixel
        // that frame (a: gone in the middle; b: present in the middle only)
        auto cnt = [&](int i, uint32_t id) { return id < counts[i].size() ? counts[i][id] : 0u; };
        const bool aGone = a != 0 && cnt(1, a) == 0;
        const bool bOnly = b != 0 && (cnt(0, b) == 0 || cnt(2, b) == 0);
        Kind k = Kind::Tie;
        if (a != 0 && b != 0 && groups_[a] != 0 && groups_[a] == groups_[b]) k = Kind::Lod;
        else if (aGone || bOnly) k = Kind::Visibility;
        Acc& ac = acc_[key];
        ac.r.a = a, ac.r.b = b, ac.r.kind = k;
        ac.r.pixels += c.n;
        ac.r.frames.push_back(frame);
        ac.r.x0 = std::min(ac.r.x0, c.x0), ac.r.y0 = std::min(ac.r.y0, c.y0);
        ac.r.x1 = std::max(ac.r.x1, c.x1), ac.r.y1 = std::max(ac.r.y1, c.y1);
        if (mask_.empty()) mask_.assign(total, 0);
        for (const auto& [p, kk] : flagged)
            if (kk == key) mask_[p] = 1;
    }
    lastFlagged_.clear();
    if (!mask_.empty())
        for (const auto& pk : flagged)
            if (mask_[pk.first]) lastFlagged_.push_back(pk);
}

std::vector<FlickerDetector::Region> FlickerDetector::regions() const
{
    std::vector<Region> out;
    for (const auto& [k, a] : acc_) {
        out.push_back(a.r);
        out.back().kind = finalKind(a.r);
    }
    std::sort(out.begin(), out.end(), [](const Region& x, const Region& y) { return x.pixels > y.pixels; });
    return out;
}

}  // namespace hotd
