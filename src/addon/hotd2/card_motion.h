// HOTD2 add-on: how HOTD2's chapter card moves, game frames 0..179, measured frame by frame from NAOMI footage (the
// prototype's cards\motion.py). Layers: P / T the printed top line / title, PE / TE worn prints, S / U the handwritten
// top line / title, SB / UB blurred.
#pragma once

#include <string>
#include <vector>

namespace hotd::hotd2 {

// a layer's line from frame f0 to f1: centre, size and opacity at both ends, on HOTD2's 640 x 480 screen
struct CardMove {
    const char* layer;
    int f0, f1;
    double from[5], to[5];   // x, y, sx, sy, opacity
};

std::vector<CardMove> cardMoves();

} // namespace hotd::hotd2
