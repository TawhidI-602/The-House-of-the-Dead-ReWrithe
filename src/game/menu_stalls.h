// menulag (2026-12-22, the user: "the game becomes laggy and slower in the main menu when starting the game"): the menu's
// frame gaps for the developer switch HOTD_MENU_STALLS=<ms> (docs/performance.md "Menu stalls"): every menu frame's
// gap noted, then one summary line: the frames, the gaps' median / 95th / longest, the frames over 25 and 50 ms and the
// time lost in them. Numbers only; the menu itself is unchanged.
#pragma once

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace hotd::game {

struct MenuStalls {
    std::vector<double> gaps;   // ms, one per menu frame
    void add(double gapMs) { gaps.push_back(gapMs); }
    std::string summary() const
    {
        if (gaps.empty()) return "no menu frames";
        std::vector<double> s = gaps;
        std::sort(s.begin(), s.end());
        auto at = [&](double q) { return s[std::min(s.size() - 1, size_t(q * double(s.size() - 1) + 0.5))]; };
        int over25 = 0, over50 = 0;
        double lost = 0, total = 0;
        for (double g : gaps) {
            total += g;
            if (g > 25.0) ++over25;
            if (g > 50.0) ++over50, lost += g;
        }
        char b[256];
        std::snprintf(b, sizeof b, "%zu frames in %.0f ms, gap median %.1f ms, 95th %.1f, longest %.0f; over 25 ms %d, over 50 ms %d (%.0f ms in them)",
                      gaps.size(), total, at(0.5), at(0.95), s.back(), over25, over50, lost);
        return b;
    }
};

} // namespace hotd::game
