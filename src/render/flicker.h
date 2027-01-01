// flicker (testing, 2026-12-17): finds graphical flicker in a run of consecutive frames. Each frame is an "ID picture":
// per pixel the stable id of the draw item that covers it (0 = nothing). While the camera moves smoothly an item does not
// leave a pixel for one or two frames and come back, so a pixel that goes A, B, A (or A, B, B, A) is a flicker. Pixels
// are grouped per pair (A, B) and frame; a group needs minPixels to count (a thin edge sliding over a pixel is not).
// Classes: Tie (both items on screen in all frames: a depth / sort tie or an ordering flip), Visibility (one of the two
// had no pixel at all in the frame it was missing or showed: it was not drawn that frame), Blink (a Visibility toggle that
// repeats every second frame: the game's own blink-out, a dying enemy or a falling chandelier: original behaviour, not a
// flaw; reported apart), Edge (a Tie the depth probe shows is no depth tie: alpha-cut texture / edge shimmer), Lod (A and B belong to one
// placement with different models: a model swap). No GL here: the picture comes from the caller (hotd --render with
// HOTD_FLICKER=1), so the unit test feeds synthetic frames.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace hotd {

class FlickerDetector {
public:
    enum class Kind { Tie, Visibility, Lod, Blink, Edge };
    struct Region {   // one pair of items over the whole run
        uint32_t a = 0, b = 0;   // a: the item that comes back, b: the one in between
        Kind kind = Kind::Tie;
        uint64_t pixels = 0;     // summed over the frames
        uint64_t judged = 0, sensitive = 0;   // pixels the depth probe looked at, and the ones whose winner changed
        std::vector<uint64_t> frames;   // frames where the pair had >= minPixels
        int x0 = 1 << 30, y0 = 1 << 30, x1 = -1, y1 = -1;   // bounding box (all frames)
    };

    explicit FlickerDetector(int minPixels = 12, int repeat = 3) : minPixels_(minPixels), repeat_(repeat) {}
    // an item's stable id: the same draw item (model + placement) gets the same number in every frame. group: items with
    // one group are one placement's different models (Lod)
    uint32_t intern(const std::string& name, uint64_t group);
    const std::string& name(uint32_t id) const { return names_[id]; }
    // the next frame's picture (w * h ids), frame = the game's frame number
    void feed(uint64_t frame, int w, int h, const std::vector<uint32_t>& ids);
    // the pairs found, worst first
    std::vector<Region> regions() const;
    // distinct frames with at least one qualifying group, and the same per kind
    size_t flickerFrames() const;   // all but Blink (the game's own) and Edge (no depth tie)
    size_t flickerFrames(Kind k) const;
    uint64_t framesFed() const { return fed_; }
    // the last fed frame's flagged pixels (1 = flicker; w * h; empty when none): for the picture HOTD_FLICKER_SHOTS writes
    const std::vector<uint8_t>& lastMask() const { return mask_; }
    // a depth probe of the last fed frame (the caller draws it again with every depth moved a hair one way and the other:
    // sensitive = 1 where the winner changed): a Tie group whose flagged pixels mostly are not sensitive is an Edge (a
    // cut-out texture or an edge that shimmers as it moves: no depth tie), not a z-fight
    void probeDepth(const std::vector<uint8_t>& sensitive);
    static const char* kindName(Kind k);

private:
    struct Acc { Region r; };
    void scan(uint64_t frame, int w, int h, const std::vector<uint32_t>* f[4], const std::vector<uint32_t> counts[4]);

    int minPixels_, repeat_;
    std::vector<std::string> names_{std::string()};
    std::vector<uint64_t> groups_{0};
    std::unordered_map<std::string, uint32_t> byName_;
    std::vector<std::pair<size_t, uint64_t>> lastFlagged_;   // the last frame's qualifying pixels with their pair
    std::vector<uint8_t> mask_, pxHist_;   // pxHist_: per pixel a bit per recent frame it was flagged
    std::vector<uint32_t> hist_[4];     // the last four pictures, newest in [0]
    std::vector<uint32_t> counts_[4];   // pixels per id of those
    uint64_t histFrame_[4] = {};
    int have_ = 0;
    uint64_t fed_ = 0;
    std::map<uint64_t, Acc> acc_;       // (a << 32 | b)

};

}  // namespace hotd
