// HOTD_PACK_SWEEP=<tsv> (testing, with HOTD_PACK_PAGE): the pack page's every part, row and option picked in turn, as
// clicks would; written: the frame times, the time from each pick to its picture and what the picture was
#pragma once

#include <functional>
#include <string>

namespace hotd::game {

class Frontend;

// what the pack page's preview drew last (the host fills it)
struct PackDrawn {
    std::string key;        // what the drawn model was built from (game/pack_preview.h signature); "": nothing
    std::string want;       // the signature of what the page asks for now
    long long frame = -1;   // the menu frame it was drawn in
};

// one call a menu frame, after it is drawn and before it is shown; shot(n): the n-th pick's preview to be saved;
// false: the run is over
bool packSweepStep(Frontend& fe, const char* spec, const PackDrawn& drawn, long long frame, double workMs,
                   const std::function<void(int)>& shot);

} // namespace hotd::game
