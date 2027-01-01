// The ground under a blood pool (P41, user 2026-12-23: "make sure the blood pooling happens on the game world's floor"). HOTD2 (and
// the pools here until now) lay a flat square at one height, so on steps, slopes, kerbs and edges parts of it hung in the air, sank or
// went through a wall. Here the pool is cut out of the world's own ground triangles: from the floor under the body it spreads only
// where the floor goes on (over a step no higher than kPoolStep; not through a wall, not over an edge).
// Drawing only: never read by the game's logic.
#pragma once

#include "assets/assets.h"
#include "game/ragdoll.h"

#include <vector>

namespace hotd::game {


constexpr float kPoolStep = 2.8f;      // the highest riser a pool runs over
constexpr float kPoolFlat = 0.12f;     // ground this even counts as flat: the pool's plain square, as HOTD2 draws it
// where the floor under a body is looked for, about the height the game gives it: the game stands creatures up to 3.2 units under the
// ground it draws (kerbs, plates), and draws a body sunk deeper over it by its sort (Chapter 1's fountain water 4 over it, its bridge 6.4)
constexpr float kPoolUp = 7.0f, kPoolUnder = 3.3f, kPoolDown = 12.0f;

struct PoolGround : GroundPatch {   // (tris, y, hi: the ground inside the pool's square)
    bool world = false;                // there is a world to ask (else nothing is known: the plain square)
    bool found = false;                // the body has a floor under it
    bool flat = false;                 // even, and all of the pool's round lies on it
    float lo = 0;                      // the ground's lowest place under the pool
    int prop = -1;                     // the floor under its middle is this one of RagdollWalls::props (a lift, water ...)
    std::vector<int> props;            // all of them it lies on
    std::vector<int> whose;            // each triangle's (-1: the world's)
    float share = 0;                   // of the pool's round (radius r): how much of it has the floor
};
// (x, z) the pool's middle, y the floor height the game gives the body, half: half the side of the square that holds the pool's
// picture, r: the radius of its round
// (props: in place of w's own: where they are this frame)
PoolGround poolGround(const RagdollWalls* w, float x, float y, float z, float half, float r, const std::vector<RagdollWalls::Prop>* props = nullptr);

} // namespace hotd::game
