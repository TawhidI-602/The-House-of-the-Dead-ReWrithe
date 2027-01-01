// maker2 (user 12-22 on the Character Maker: "want visual pickers"): the pictures of the Maker's picker grids
// (Frontend::Extra::gridThumb; the Character Creator's photographs): each body or part choice drawn on its own (the group's body of that
// type, unchanged: its own parts, sizes and colors), framed for its slot: Body the whole figure, Head (hair / hat) the
// head, Top the chest and arms, Bottom the hips and legs. Made by an own Gallery (the turntable's is never disturbed) a
// few per frame as the grids ask for them, kept for the session per model set (Arcade / PC) and choice
#pragma once

#include "game/gallery.h"

#include <cstdint>
#include <functional>
#include <map>
#include <tuple>
#include <vector>

namespace hotd::game {

class CharMakerThumbs {
public:
    static constexpr int kW = 165, kH = 171;   // (RGBA, alpha 0 round the model; creator: the photographs' window, 55 x 57 units)
    // the picture of creature type `type` for slot `slot` (charmaker::Slot) from model set `src`; null: not made yet
    // (it is asked for: made by the next make())
    const std::vector<uint8_t>* get(Source src, int slot, int type);
    // the draft's blood color as its wounds are drawn (-1: as painted): the pictures are kept per color
    int wound = -1;
    // makes up to `most` of the pictures asked for (a GL context current); `open`: opens the gallery on first need (false:
    // no pictures, the asks dropped). True: at least one made (the grid's page is drawn again)
    bool make(int most, const std::function<bool(Gallery&)>& open);
    // creator: the game world, blurred (a sky of Chapter 1), behind the page's part cards; null: not made yet / none
    static constexpr int kWorldW = 160, kWorldH = 160;
    const std::vector<uint8_t>* world(int& w, int& h);
    void close();   // the gallery and every picture (the Maker closed)
    size_t count() const { return pics_.size(); }
    double msTotal() const { return msTotal_; }   // (testing: the time spent making them)
    double msMost() const { return msMost_; }     // (testing: the slowest one: the first loads its stage)

    // one picture, now (g open; the Character Creator's tests too: tint, a preset whose colors it takes)
    static bool render(Gallery& g, int slot, int type, std::vector<uint8_t>& rgba, const charmaker::Preset* tint = nullptr, int wound = -1);

    // the camera for a slot (makePortrait's): exposed for the tests
    struct Frame {
        bool head;   // the head-aimed camera (Gallery::PortraitHead) or the whole model
        float yaw, dist, panX, panY;
    };
    static Frame frameFor(int slot);

private:
    using Key = std::tuple<int, int, int, int>;   // (source, slot, type, wound)
    Gallery gallery_;
    std::map<Key, std::vector<uint8_t>> pics_;   // (empty: tried, none)
    std::vector<Key> want_;
    bool failed_ = false;
    std::vector<uint8_t> world_;
    int worldState_ = 0;   // 0 not asked, 1 asked, 2 made (or none)
    double msTotal_ = 0, msMost_ = 0;
};

}   // namespace hotd::game
