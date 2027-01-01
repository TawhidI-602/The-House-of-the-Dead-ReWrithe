// packcards: a mod's chapter cards (game/pack_cards.h): cards.ini read, the motion list at a frame, the Japan card.
#include "check.h"

#include "game/pack_cards.h"

using namespace hotd::game;

namespace {
const char* kIni = "; a test deck\r\n"
                   "[cards]\n"
                   "screen = 320, 240\n"
                   "[chapter.1]\n"
                   "T = t.png, 10, -5\n"
                   "S = s.png, 0, 0\n"
                   "[chapter.1.japan]\n"
                   "T = jt.png, 0, 0\n"
                   "[chapter.3]\n"
                   "T = t3.png, 0, 0\n"
                   "[motion]\n"
                   "T = 0, 10, 100, 50, 2, 4, 1, 200, 70, 1, 1, 0.5\n"
                   "S = 4, 4, 1, 2, 1, 1, 1, 9, 9, 9, 9, 9\n"
                   "T = 5, 6, 0, 0, 1, 1, 0, 0, 0, 1, 1, 0\n";
}   // namespace

TEST(packcards, motion)
{
    std::vector<std::string> errors;
    const packcards::Deck d = packcards::parse(kIni, "dir", &errors);
    CHECK(errors.empty());
    CHECK_NEAR(d.w, 320, 0);
    CHECK_EQ(d.moves.size(), size_t(3));
    CHECK(packcards::has(d, 0));
    CHECK(!packcards::has(d, 1));
    auto q = packcards::at(d, 0, false, 0);
    CHECK_EQ(q.size(), size_t(1));
    CHECK_EQ(q[0].pic->file, std::string("dir/t.png"));
    CHECK_NEAR(q[0].x, 110, 1e-4);   // (the move's place and the chapter's own dx, dy)
    CHECK_NEAR(q[0].y, 45, 1e-4);
    CHECK_NEAR(q[0].sx, 2, 1e-4);
    CHECK_NEAR(q[0].sy, 4, 1e-4);
    q = packcards::at(d, 0, false, 4);   // (both layers, in the file's order; a one-frame line: its first numbers)
    CHECK_EQ(q.size(), size_t(2));
    CHECK_NEAR(q[0].x, 150, 1e-4);
    CHECK_NEAR(q[0].sy, 2.8, 1e-4);
    CHECK_NEAR(q[0].a, 0.8, 1e-4);
    CHECK_NEAR(q[1].x, 1, 1e-4);
    CHECK_EQ(packcards::at(d, 0, false, 5).size(), size_t(1));   // (opacity 0: not drawn)
    CHECK_NEAR(packcards::at(d, 0, false, 10)[0].a, 0.5, 1e-4);   // (the last frame is part of the line)
    CHECK(packcards::at(d, 0, false, 11).empty());
    CHECK(packcards::at(d, 1, false, 0).empty());
    CHECK_EQ(packcards::at(d, 0, true, 0)[0].pic->file, std::string("dir/jt.png"));
    CHECK_EQ(packcards::at(d, 2, true, 0)[0].pic->file, std::string("dir/t3.png"));   // (no Japan card: the plain one)
}

TEST(packcards, badLines)
{
    std::vector<std::string> errors;
    const packcards::Deck d = packcards::parse("[cards]\nscreen = 0, 4\n[chapter.1]\nT = ../x.png, 0, 0\nU = a.png, 0\n"
                                               "[motion]\nT = 1, 2, 3\nnonsense\n[chapter.2]\nT = a.png, 1, x\n",
                                               "dir", &errors);
    CHECK_EQ(errors.size(), size_t(6));
    CHECK(d.cards.empty());
    CHECK(d.moves.empty());
    CHECK_NEAR(d.w, 640, 0);
}
