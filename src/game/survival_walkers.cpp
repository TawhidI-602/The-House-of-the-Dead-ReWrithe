// Survival Mode's walkers: see survival_walkers.h
#include "game/survival_walkers.h"

namespace hotd::game {

const std::vector<int>& survivalWalkers()
{
    // Sam, Neil, Kageo (24 / 61 / 86), the small zombies (41-43), Ebitan C (46), Ebitan A (3), Bourbon (57 / 62 / 73),
    // Taalu (83), Bentley (51), Cyril (29), Simon (16), Bentley (33 / 45 / 65 / 72 / 89), Robert (53),
    // Gilmore (32 / 58 / 63), Burner (84), Samson (30). Harris (47 / 71 / 77) has a special round of his own
    static const std::vector<int> k = {11, 28, 24, 61, 86, 41, 42, 43, 46, 3, 57, 62, 73, 83, 51, 29,
                                       16, 33, 45, 65, 72, 89, 53, 32, 58, 63, 84, 30};
    return k;
}

namespace {
// the story's commonest hit points (as survival.cpp baseLife)
int storyLife(int type)
{
    switch (type) {
    case 24: case 61: case 86: return 90;
    case 11: return 100;
    case 28: return 120;
    case 3: return 140;
    case 29: return 160;
    case 47: case 71: return 180;
    case 16: case 33: case 45: case 65: case 72: case 89: return 200;
    case 53: return 210;
    case 32: case 58: case 63: case 84: return 220;
    case 30: case 77: return 250;
    default: return 150;
    }
}
} // namespace

int survivalWalkerWeight(int type, int heavy, int one)
{
    // (integers only: the same draws on every PC online)
    if (survivalGroup(type) > 1)
        return one;
    int w = 100;
    for (int i = 0; i > heavy; --i)
        w = w * 150 / storyLife(type);
    for (int i = 0; i < heavy; ++i)
        w = w * storyLife(type) / 150;
    return w;
}

bool survivalSwinger(int type) { return type == 47 || type == 71 || type == 77; }

int survivalGroup(int type) { return (type >= 41 && type <= 43) || type == 46 ? 3 : 1; }

} // namespace hotd::game
