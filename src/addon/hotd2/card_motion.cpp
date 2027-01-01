// HOTD2 add-on: the chapter card's motion (card_motion.h).
#include "addon/hotd2/card_motion.h"

namespace hotd::hotd2 {

namespace {

struct Pose {
    const char* layer;
    double x, y, alpha, size;
};

struct Moves {
    std::vector<CardMove> m;
    // both ends at (x, y); size s0 -> s1, height factor sy0 -> sy1, opacity a0 -> a1
    void line(const char* layer, int f0, int f1, double x, double y, double s0, double a0, double s1, double a1,
              double sy0, double sy1)
    {
        m.push_back({layer, f0, f1, {x, y, s0, sy0, a0}, {x, y, s1, sy1, a1}});
    }
    void line(const char* layer, int f0, int f1, double x, double y, double s0, double a0, double s1, double a1)
    {
        line(layer, f0, f1, x, y, s0, a0, s1, a1, s0, s1);
    }
    void hold(const char* layer, int f0, int f1, double x, double y, double s, double a = 1.0) { line(layer, f0, f1, x, y, s, a, s, a); }
};

} // namespace

std::vector<CardMove> cardMoves()
{
    Moves v;
    // the zoom in: two prints of each line, shrinking onto their places
    struct Zoom { const char* layer; double x, y; int k; };
    for (const Zoom& z : {Zoom{"P", 200, 90, 7}, Zoom{"T", 410, 360, 10}, Zoom{"P", 190, 80, 1}, Zoom{"T", 400, 350, 2}})
        v.line(z.layer, 0, 13, z.x, z.y, 1 + z.k * 14 / 30.0, 1, 1 + z.k / 30.0, 1);
    // the prints hold, their ghosts grow and fade; the handwriting comes up
    v.line("P", 14, 43, 200, 90, 1, 1, 1 + 29 / 30.0, 1 / 30.0);
    v.line("T", 14, 43, 410, 360, 1, 1, 1 + 29 / 30.0, 1 / 30.0);
    v.hold("P", 14, 45, 190, 80, 1);
    v.hold("T", 14, 45, 400, 350, 1);
    v.line("S", 26, 45, 230, 120, 1, 1 / 40.0, 1, 20 / 40.0);
    v.line("U", 26, 45, 450, 320, 1, 1 / 40.0, 1, 20 / 40.0);
    // five poses of five frames each, then a sixth
    static constexpr Pose kPoses[6][4] = {
        {{"UB", 400, 325, 1, 1}, {"SB", 190, 100, 1, 1}, {"U", 450, 50, .5, 1}, {"S", 230, 120, .5, 1}},
        {{"UB", 400, 325, 1, 1}, {"SB", 190, 100, 1, 1}, {"TE", 420, 345, 1, 1}, {"PE", 220, 120, 1, 1}},
        {{"P", 210, 110, 1, 1}, {"T", 410, 335, 1, 1}, {"TE", 420, 345, 1, 1}, {"PE", 220, 120, 1, 1}},
        {{"P", 210, 110, 1, 1}, {"T", 410, 335, 1, 1}, {"TE", 400, 335, .5, 1}, {"PE", 190, 110, .5, 1}},
        {{"UB", 400, 335, 1, 1}, {"SB", 190, 110, 1, 1}, {"TE", 400, 335, .5, 1}, {"PE", 190, 110, .5, 1}},
        {{"UB", 400, 335, 1, 1}, {"SB", 190, 110, 1, 1}, {"U", 403, 338, 1, .7}, {"S", 193, 113, 1, .7}}};
    for (int i = 0; i < 6; ++i)
        for (const Pose& p : kPoses[i]) v.hold(p.layer, 46 + 5 * i, 50 + 5 * i, p.x, p.y, p.size, p.alpha);
    // the fade to black (black until 114)
    v.line("P", 76, 85, 210, 120, 1, 1.0, 1, .1);
    v.line("T", 76, 85, 410, 345, 1, 1.0, 1, .1);
    v.line("U", 76, 85, 403, 338, .7, 1.0, .7, .1);
    v.line("S", 76, 85, 193, 113, .7, 1.0, .7, .1);
    // the worn prints grow and fade while the handwriting comes back
    v.line("PE", 115, 158, 210, 120, 1 + 1 / 15.0, 1 - 1 / 45.0, 1 + 44 / 15.0, 1 / 45.0);
    v.line("TE", 115, 158, 410, 345, 1 + 1 / 15.0, 1 - 1 / 45.0, 1 + 44 / 15.0, 1 / 45.0);
    v.line("S", 115, 158, 200, 110, 1, 1 / 45.0, 1, 44 / 45.0);
    v.line("U", 115, 158, 400, 330, 1, 1 / 45.0, 1, 44 / 45.0);
    v.hold("S", 159, 161, 200, 110, 1);
    v.hold("U", 159, 161, 400, 330, 1);
    v.hold("P", 150, 166, 200, 110, 1);
    v.hold("T", 150, 166, 400, 330, 1);
    // the handwriting, then the print, drawn out into threads
    v.line("S", 162, 165, 200, 110, .88, 1, .52, 1, 2.6, 7.4);
    v.line("U", 162, 165, 400, 330, .88, 1, .52, 1, 2.6, 7.4);
    v.line("P", 167, 170, 200, 110, .8, 1, .2, 1, 4.2, 13.8);
    v.line("T", 167, 170, 400, 330, .8, 1, .2, 1, 4.2, 13.8);
    return v.m;
}

} // namespace hotd::hotd2
