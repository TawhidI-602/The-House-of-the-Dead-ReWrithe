// flicker (2026-12-17): render/flicker.h, the detector for graphical flicker (hotd --render with HOTD_FLICKER=1) on
// synthetic pictures: a pixel that goes A, B, A (or A, B, B, A) is flagged and classed; steady and sliding pictures are not
#include "check.h"

#include "render/flicker.h"

using namespace hotd;

namespace {

constexpr int W = 16, H = 8;

std::vector<uint32_t> pic(uint32_t bg, uint32_t fg, int x0, int x1)   // fg in columns [x0, x1) of every row
{
    std::vector<uint32_t> v(size_t(W) * H, bg);
    for (int y = 0; y < H; ++y)
        for (int x = x0; x < x1; ++x) v[size_t(y) * W + size_t(x)] = fg;
    return v;
}

}  // namespace

TEST(flicker, steady_and_sliding_are_clean)
{
    FlickerDetector d(4, 1);
    const uint32_t a = d.intern("wall", 1), b = d.intern("door", 2);
    for (uint64_t f = 0; f < 8; ++f) d.feed(f, W, H, pic(a, b, 4, 8));            // nothing moves
    CHECK_EQ(d.flickerFrames(), size_t(0));
    FlickerDetector s(4, 1);
    s.intern("wall", 1), s.intern("door", 2);
    for (uint64_t f = 0; f < 10; ++f) s.feed(f, W, H, pic(1, 2, int(f), int(f) + 4));   // the door slides one column a frame
    CHECK_EQ(s.flickerFrames(), size_t(0));
    CHECK(s.regions().empty());
}

TEST(flicker, tie_toggle_is_found)
{
    FlickerDetector d(4, 1);
    const uint32_t a = d.intern("wall", 1), b = d.intern("window", 2);
    // the window covers columns 4..8, but wins the tie only in every other frame: both are on screen all the time
    for (uint64_t f = 0; f < 6; ++f) {
        std::vector<uint32_t> v = pic(a, a, 0, 0);
        for (int y = 0; y < H; ++y) v[size_t(y) * W + 12] = b;   // (the window's other part, always shown)
        for (int y = 0; y < H; ++y)
            for (int x = 4; x < 8; ++x) v[size_t(y) * W + size_t(x)] = (f % 2) ? a : b;
        d.feed(f, W, H, v);
    }
    CHECK(d.flickerFrames() >= 3);
    CHECK_EQ(d.flickerFrames(FlickerDetector::Kind::Visibility), size_t(0));
    const auto r = d.regions();
    CHECK(!r.empty());
    if (!r.empty()) CHECK(r[0].kind == FlickerDetector::Kind::Tie);
}

TEST(flicker, missing_for_a_frame_is_visibility)
{
    FlickerDetector d(4, 1);
    const uint32_t wall = d.intern("wall", 1), frame = d.intern("door frame", 2);
    for (uint64_t f = 0; f < 6; ++f) d.feed(f, W, H, f == 3 ? pic(wall, wall, 0, 0) : pic(wall, frame, 4, 8));   // gone in frame 3
    CHECK_EQ(d.flickerFrames(), size_t(1));   // the A, B, A completes at frame 4
    const auto r = d.regions();
    CHECK(!r.empty());
    if (!r.empty()) CHECK(r[0].kind == FlickerDetector::Kind::Visibility);
}

TEST(flicker, two_frame_toggle_and_lod)
{
    FlickerDetector d(4, 1);
    const uint32_t hi = d.intern("model hi", 7), lo = d.intern("model lo", 7);
    for (uint64_t f = 0; f < 8; ++f) d.feed(f, W, H, (f == 3 || f == 4) ? pic(hi, lo, 4, 8) : pic(hi, hi, 4, 8));
    CHECK(d.flickerFrames() >= 1);
    const auto r = d.regions();
    CHECK(!r.empty());
    if (!r.empty()) CHECK(r[0].kind == FlickerDetector::Kind::Lod);
}

TEST(flicker, a_gap_in_the_frames_resets)
{
    FlickerDetector d(4, 1);
    const uint32_t a = d.intern("a", 1), b = d.intern("b", 2);
    d.feed(0, W, H, pic(a, b, 4, 8));
    d.feed(1, W, H, pic(a, a, 0, 0));
    d.feed(5, W, H, pic(a, b, 4, 8));   // not the next frame: no A, B, A across the gap
    CHECK_EQ(d.flickerFrames(), size_t(0));
}

TEST(flicker, one_off_is_ignored_and_a_blink_is_apart)
{
    FlickerDetector once(4, 3), rep(4, 3);   // (3 toggles in 8 frames at one pixel)
    const uint32_t wall = once.intern("wall", 1), door = once.intern("door", 2);
    rep.intern("wall", 1), rep.intern("door", 2);
    for (uint64_t f = 0; f < 12; ++f) once.feed(f, W, H, f == 5 ? pic(wall, wall, 0, 0) : pic(wall, door, 2, 12));
    CHECK_EQ(once.flickerFrames(), size_t(0));   // gone for one frame: once
    for (uint64_t f = 0; f < 12; ++f) rep.feed(f, W, H, (f % 2) ? pic(wall, wall, 0, 0) : pic(wall, door, 2, 12));
    CHECK(rep.flickerFrames(FlickerDetector::Kind::Blink) >= 3);   // every second frame: the game's own blink-out
    CHECK_EQ(rep.flickerFrames(), size_t(0));
}
