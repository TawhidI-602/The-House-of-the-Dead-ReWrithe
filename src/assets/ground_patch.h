// A flat model (a blood pool) or a model of standing pieces (its bubbles) laid on uneven ground (P41, assets.h GroundPatch): the
// renderer draws these triangles in place of the model's own.
#pragma once

#include "assets/assets.h"

#include <vector>

namespace hotd {

// base: a model's triangles lying in x / z; rot, pos: its place in the world. out: the same picture on the ground's triangles, in
// world space, cut where the ground ends
void layOnGround(const std::vector<Vertex>& base, const float rot[9], const float pos[3], const GroundPatch& ground, std::vector<Vertex>& out);
// a flat model that is one rectangle with one picture straight across it (however many triangles it is made of): its two triangles;
// else the model as it is. (HOTD2's pool is a grid of 288)
std::vector<Vertex> flatOutline(const std::vector<Vertex>& base);
// the pieces of a model (its triangles joined by shared corners): a number a triangle (from 0), and each one's middle
struct Pieces { std::vector<int> of; std::vector<float> mid; };
Pieces joinedPieces(const std::vector<Vertex>& base);
// base: a model of loose pieces standing on y = 0 (pieces: joinedPieces). out: in world space, each piece on the ground under its
// middle, none where there is no ground
void standOnGround(const std::vector<Vertex>& base, const Pieces& pieces, const float rot[9], const float pos[3], const GroundPatch& ground, std::vector<Vertex>& out);

} // namespace hotd
