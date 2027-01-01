#include "game/pack_sweep.h"

#include "game/frontend.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>

namespace hotd::game {

namespace {
struct Step {
    int part, row, option;   // row < 0: the part's line picked
    bool check = true;       // false (fast): the next pick comes 2 frames later, nothing written
};
struct Sweep {
    FILE* out = nullptr;
    std::deque<Step> todo;
    Step now{-1, -1, -1};
    int count = 0, wait = 90, since = 0, ready = -1;
    double readyMs = -1, worst = 0;
    std::chrono::steady_clock::time_point at, last;
    bool fast = false, planned = false, started = false;
};
}   // namespace

bool packSweepStep(Frontend& fe, const char* spec, const PackDrawn& drawn, long long frame, double workMs,
                   const std::function<void(int)>& shot)
{
    static Sweep s;
    const auto t = std::chrono::steady_clock::now();
    const double gap = s.started ? std::chrono::duration<double, std::milli>(t - s.last).count() : 0;
    s.last = t, s.started = true;
    if (!s.out) {
        std::string path = spec;
        if (const size_t c = path.find(",fast"); c != std::string::npos) s.fast = true, path.resize(c);
        s.out = std::fopen(path.c_str(), "w");
        if (!s.out) return false;
    }
    if (s.wait > 0) {   // (the page settles first)
        --s.wait;
        return true;
    }
    const PackView& v = fe.packView();
    if (!s.planned) {
        for (int p = 0; p < int(v.parts.size()); ++p) s.todo.push_back({p, -1, -1});
        s.planned = true;
    }
    if (s.now.part >= 0) {
        std::fprintf(s.out, "F\t%.2f\t%.2f\n", gap, workMs);
        ++s.since;
        s.worst = std::max(s.worst, gap);
        // (a model: drawn this frame, built as the page asks now)
        const bool right = v.preview.empty() || (drawn.frame == frame && !drawn.want.empty() && drawn.key == drawn.want);
        if (right && s.ready < 0) s.ready = s.since, s.readyMs = std::chrono::duration<double, std::milli>(t - s.at).count();
        if (!right) s.ready = -1;
        // fast: a row's options pressed 2 frames apart, then its picture waited for and checked
        const bool quick = s.fast && !s.now.check;
        if ((quick ? s.since < 2 : s.ready < 0 || s.since - s.ready < 20) && s.since < 900) return true;
        const std::string part = size_t(v.part) < v.parts.size() ? v.parts[size_t(v.part)].name : "";
        std::string row, option;
        if (s.now.row >= 0 && size_t(s.now.row) < v.rows.size()) {
            row = v.rows[size_t(s.now.row)].label;
            option = v.rows[size_t(s.now.row)].options[size_t(s.now.option)];
        }
        const std::string pic = !v.preview.empty() ? v.preview : v.image.substr(v.image.find_last_of("/\\") + 1);
        if (!quick) std::fprintf(s.out, "A\t%d\t%s\t%s\t%s\t%s\t%s\t%.0f\t%.1f\t%s\n", s.count, part.c_str(), row.c_str(), option.c_str(), pic.c_str(),
                     v.preview.empty() || drawn.frame != frame ? "" : drawn.key.c_str(), s.readyMs, s.worst,
                     pic.empty() ? "nopicture" : right ? "right" : "WRONG");
        if (!quick) shot(s.count);
        ++s.count;
        std::fflush(s.out);
        // the part's rows and options, once, after the part's line
        if (s.now.row < 0) {
            std::deque<Step> more;
            for (int r = 0; r < int(v.rows.size()); ++r) {
                const int n = int(v.rows[size_t(r)].options.size());
                for (int k = 1; k <= n; ++k) more.push_back({s.now.part, r, (v.rows[size_t(r)].now + k) % n, !s.fast || k == n});
            }
            s.todo.insert(s.todo.begin(), more.begin(), more.end());
        }
    }
    if (s.todo.empty()) {
        std::fclose(s.out);
        s.out = nullptr;
        std::printf("PACK SWEEP: done\n");
        std::fflush(stdout);
        return false;
    }
    s.now = s.todo.front();
    s.todo.pop_front();
    s.since = 0, s.ready = -1, s.readyMs = -1, s.worst = 0, s.at = t;
    if (s.now.row < 0)
        fe.showPackPart(s.now.part);
    else if (size_t(s.now.row) < v.rows.size()) {
        const auto pick = v.rows[size_t(s.now.row)].pick;   // (the page's own: as a click on the chip)
        pick(s.now.option);
        fe.extrasRefresh();
    }
    return true;
}

} // namespace hotd::game
