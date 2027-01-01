// maker2 (user 12-22 on the Character Maker: "want visual pickers"): a picker grid's arithmetic (frontend_creator.cpp
// draws it): how many cells fit, where the arrows go and which rows are shown. No state: unit-tested on its own
#pragma once

#include <algorithm>

namespace hotd::game::gridpick {

// the cells of `cell` units with `gap` between them that fit in `room` units (at least 1)
inline int fit(int room, int cell, int gap)
{
    return std::max(1, (room + gap) / std::max(1, cell + gap));
}

// the choice an arrow goes to from k (n choices, cols a row): Left / Right one choice (on to the row before / after),
// Up / Down a row (the last row's shorter end: its last choice); never off the grid (an end stays where it is)
inline int step(int k, int dx, int dy, int n, int cols)
{
    if (n <= 0)
        return -1;
    cols = std::max(1, cols);
    k = std::clamp(k, 0, n - 1);
    if (dx != 0)
        return std::clamp(k + (dx > 0 ? 1 : -1), 0, n - 1);
    if (dy == 0)
        return k;
    const int to = k + (dy > 0 ? cols : -cols);
    if (to < 0)
        return k;
    if (to >= n)
        return k / cols == (n - 1) / cols ? k : n - 1;   // (a row below that ends sooner: its last choice)
    return to;
}

// the first row shown (vis rows of `rows`) once row `row` must be in view: unchanged when it is already shown
inline int scrollTo(int first, int row, int vis, int rows)
{
    vis = std::max(1, vis);
    if (row < first)
        first = row;
    else if (row >= first + vis)
        first = row - vis + 1;
    return std::clamp(first, 0, std::max(0, rows - vis));
}

}   // namespace hotd::game::gridpick
