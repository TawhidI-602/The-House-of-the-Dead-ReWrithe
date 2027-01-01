// poolfloor (P41, user 2026-12-23: "make sure the blood pooling happens on the game world's floor"): the ground found under a blood
// pool (game/poolfloor.h) and a flat picture laid on it (assets/ground_patch.h): even ground, a step, a slope, an edge, a wall, a
// plate on a floor, a body just past an edge, a pit
#include "check.h"

#include "assets/ground_patch.h"
#include "game/poolfloor.h"
#include "game/ragdoll.h"

#include <cmath>

using namespace hotd;
using namespace hotd::game;

namespace {

struct World {
    RagdollWalls w;
    World() { w.objs.emplace_back(), w.active.push_back(0); for (int i = 0; i < 3; ++i) w.objs[0].lo[i] = -1000, w.objs[0].hi[i] = 1000; }
    void tri(const float a[3], const float b[3], const float c[3])
    {
        const float e[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, f[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
        const float n[3] = {e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0]};
        const float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        std::vector<float>& v = std::fabs(n[1]) / l >= 0.6f ? w.objs[0].floors : w.objs[0].tris;
        v.insert(v.end(), {a[0], a[1], a[2], b[0], b[1], b[2], c[0], c[1], c[2], n[0] / l, n[1] / l, n[2] / l});
    }
    // a floor over x0..x1, z0..z1, its height y0 at x0 and y1 at x1
    void floor(float x0, float x1, float z0, float z1, float y0, float y1)
    {
        const float a[3] = {x0, y0, z0}, b[3] = {x1, y1, z0}, c[3] = {x1, y1, z1}, d[3] = {x0, y0, z1};
        tri(a, c, b), tri(a, d, c);
    }
    // an upright wall at x, over z0..z1, from y0 up to y1
    void wall(float x, float z0, float z1, float y0, float y1)
    {
        const float a[3] = {x, y0, z0}, b[3] = {x, y0, z1}, c[3] = {x, y1, z1}, d[3] = {x, y1, z0};
        tri(a, b, c), tri(a, c, d);
    }
    PoolGround at(float x, float y, float z) const { return poolGround(&w, x, y, z, 10.0f, 8.5f); }
};

float area(const std::vector<float>& t)
{
    float a = 0;
    for (size_t i = 0; i + 8 < t.size(); i += 9) a += 0.5f * std::fabs((t[i + 3] - t[i]) * (t[i + 8] - t[i + 2]) - (t[i + 5] - t[i + 2]) * (t[i + 6] - t[i]));
    return a;
}

// a 2 x 2 square lying at y = 0, its picture 0..100 texels
std::vector<Vertex> square()
{
    std::vector<Vertex> v(6);
    const float p[6][2] = {{-1, -1}, {1, 1}, {1, -1}, {-1, -1}, {-1, 1}, {1, 1}};
    for (int i = 0; i < 6; ++i) v[size_t(i)].pos[0] = p[i][0], v[size_t(i)].pos[1] = 0, v[size_t(i)].pos[2] = p[i][1], v[size_t(i)].uv[0] = 50 + 50 * p[i][0], v[size_t(i)].uv[1] = 50 + 50 * p[i][1];
    return v;
}

} // namespace

TEST(poolfloor, even_ground_stays_the_plain_square)
{
    World w;
    w.floor(-50, 50, -50, 50, 3, 3);
    const PoolGround g = w.at(0, 3, 0);
    CHECK(g.world && g.found && g.flat);
    CHECK(std::fabs(g.y - 3) < 1e-3f && g.share > 0.999f);
    CHECK(!poolGround(nullptr, 0, 3, 0, 10, 8.5f).world);   // (nothing to ask: as it was)
}

TEST(poolfloor, a_step_is_covered_on_both_levels)
{
    World w;
    w.floor(-50, 2, -50, 50, 0, 0), w.floor(2, 50, -50, 50, 2, 2), w.wall(2, -50, 50, 0, 2);
    const PoolGround g = w.at(0, 0, 0);
    CHECK(g.found && !g.flat);
    CHECK(std::fabs(g.lo) < 1e-3f && std::fabs(g.hi - 2) < 1e-3f);
    CHECK(std::fabs(area(g.tris) - 400) < 0.5f);
    float y = -1;
    CHECK(groundHeight(g, 6, 1, 0, y) && std::fabs(y - 2) < 1e-3f);
    CHECK(groundHeight(g, -6, 1, 0, y) && std::fabs(y) < 1e-3f);
}

TEST(poolfloor, a_slope_is_followed)
{
    World w;
    w.floor(-50, 50, -50, 50, -25, 25);
    const PoolGround g = w.at(0, 0, 0);
    CHECK(g.found && !g.flat && g.share > 0.999f);
    float y = 0;
    CHECK(groundHeight(g, 6, 2, 0, y) && std::fabs(y - 3) < 1e-2f);
}

TEST(poolfloor, it_ends_at_an_edge_and_at_a_wall)
{
    World edge;
    edge.floor(-50, 3, -50, 50, 0, 0), edge.floor(3, 50, -50, 50, -9, -9);   // (a drop: not laid down there)
    const PoolGround g = edge.at(0, 0, 0);
    CHECK(g.found && !g.flat && std::fabs(area(g.tris) - 260) < 0.5f && g.lo > -0.01f);
    World wall;
    wall.floor(-50, 50, -50, 50, 0, 0), wall.wall(3, -50, 50, 0, 20);
    const PoolGround h = wall.at(0, 0, 0);
    float y = 0;
    CHECK(h.found && !h.flat);
    CHECK(groundHeight(h, 1, 0, 0, y) && !groundHeight(h, 6, 0, 0, y));   // (nothing in the room behind it)
}

TEST(poolfloor, only_the_top_layer)
{
    World w;   // a plate 0.2 thick on the floor
    w.floor(-50, 50, -50, 50, 0, 0), w.floor(-4, 4, -4, 4, 0.2f, 0.2f);
    const PoolGround g = w.at(0, 0, 0);
    CHECK(g.found && !g.flat);
    CHECK(std::fabs(area(g.tris) - 400) < 0.5f);
}

TEST(poolfloor, past_an_edge_and_over_a_pit)
{
    World w;
    w.floor(-50, -2, -50, 50, 0, 0);
    const PoolGround g = w.at(0, 0, 0);   // (its middle 2 units past the edge: the floor beside it)
    CHECK(g.found && std::fabs(area(g.tris) - 160) < 0.5f);
    CHECK(!w.at(9, 0, 0).found);          // (the pit: no pool)
    CHECK(w.at(9, 0, 0).world);
}

TEST(poolfloor, a_body_the_arcade_stands_under_the_ground)
{
    World w;   // a slab 2 up beside the grass; the body on the slab at the grass's height
    w.floor(-50, 2, -50, 50, 0, 0), w.floor(2, 50, -50, 50, 2, 2), w.wall(2, -50, 50, 0, 2);
    const PoolGround z = w.at(5, 0, 0);
    CHECK(z.found && std::fabs(z.y - 2) < 1e-3f);   // (a z-buffer: on the slab)
    w.w.overFloor = true;
    const PoolGround g = w.at(5, 0, 0);             // (the sort: with the body, at its height)
    CHECK(g.found && g.flat && std::fabs(g.y) < 1e-3f && std::fabs(g.hi) < 1e-3f);
    const PoolGround s = w.at(-5, 0, 0);            // (a body on the grass: the slab beside it is still a step up)
    CHECK(s.found && !s.flat && std::fabs(s.hi - 2) < 1e-3f);
}

TEST(poolfloor, a_picture_laid_on_the_ground)
{
    World w;
    w.floor(-50, 2, -50, 50, 0, 0), w.floor(2, 50, -50, 50, 2, 2), w.wall(2, -50, 50, 0, 2);
    const PoolGround g = w.at(0, 0, 0);
    const float rot[9] = {5, 0, 0, 0, 5, 0, 0, 0, 5}, pos[3] = {0, 0.05f, 0};
    std::vector<Vertex> out;
    layOnGround(square(), rot, pos, g, out);
    float a = 0;
    bool right = !out.empty();
    for (size_t i = 0; i + 2 < out.size(); i += 3) {
        a += 0.5f * std::fabs((out[i + 1].pos[0] - out[i].pos[0]) * (out[i + 2].pos[2] - out[i].pos[2]) - (out[i + 1].pos[2] - out[i].pos[2]) * (out[i + 2].pos[0] - out[i].pos[0]));
        for (size_t k = i; k < i + 3; ++k)   // the picture's place is that of the flat square seen from above; its height the ground's
            right = right && std::fabs(out[k].uv[0] - (50 + 10 * out[k].pos[0])) < 0.05f && std::fabs(out[k].uv[1] - (50 + 10 * out[k].pos[2])) < 0.05f &&
                    (std::fabs(out[k].pos[1]) < 1e-3f || std::fabs(out[k].pos[1] - 2) < 1e-3f);
    }
    CHECK(right);
    CHECK(std::fabs(a - 100) < 0.2f);
}

TEST(poolfloor, bubbles_stand_on_the_ground_under_them)
{
    World w;
    w.floor(-50, 2, -50, 50, 0, 0), w.floor(2, 7, -50, 50, 2, 2), w.wall(2, -50, 50, 0, 2);
    const PoolGround g = w.at(0, 0, 0);
    std::vector<Vertex> v(9);   // three loose triangles about x = -5, 5 and 9
    const float at[3] = {-5, 5, 9};
    for (size_t t = 0; t < 3; ++t)
        for (size_t k = 0; k < 3; ++k) v[t * 3 + k].pos[0] = at[t] + (k == 1 ? 0.5f : -0.5f), v[t * 3 + k].pos[1] = k == 2 ? 1.0f : 0.0f, v[t * 3 + k].pos[2] = k == 0 ? 0.5f : -0.5f;
    const Pieces pieces = joinedPieces(v);
    CHECK(pieces.of.size() == 3 && pieces.mid.size() == 6 && pieces.of[0] != pieces.of[1] && pieces.of[1] != pieces.of[2]);
    const float rot[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}, pos[3] = {0, 0, 0};
    std::vector<Vertex> out;
    standOnGround(v, pieces, rot, pos, g, out);
    CHECK(out.size() == 6);   // (none over the edge at 7)
    if (out.size() == 6) CHECK(std::fabs(out[0].pos[1]) < 1e-3f && std::fabs(out[3].pos[1] - 2) < 1e-3f);
}

TEST(poolfloor, a_grid_with_one_picture_is_two_triangles)
{
    std::vector<Vertex> grid;   // 4 x 4 squares over -1 .. 1, the picture straight across
    for (int i = 0; i < 4; ++i)
        for (int k = 0; k < 4; ++k)
            for (Vertex v : square()) {
                v.pos[0] = v.pos[0] * 0.25f + float(i) * 0.5f - 0.75f, v.pos[2] = v.pos[2] * 0.25f + float(k) * 0.5f - 0.75f;
                v.uv[0] = 50 + 50 * v.pos[0], v.uv[1] = 50 + 50 * v.pos[2];
                grid.push_back(v);
            }
    const std::vector<Vertex> two = flatOutline(grid);
    CHECK(two.size() == 6);
    bool right = true;
    for (const Vertex& v : two) right = right && std::fabs(std::fabs(v.pos[0]) - 1) < 1e-4f && std::fabs(v.uv[0] - (50 + 50 * v.pos[0])) < 0.01f && std::fabs(v.uv[1] - (50 + 50 * v.pos[2])) < 0.01f;
    CHECK(right);
    std::vector<Vertex> bent = grid, holed(grid.begin() + 6, grid.end());
    bent[20].uv[0] += 5;
    CHECK(flatOutline(bent).size() == grid.size());     // (another picture: as it is)
    CHECK(flatOutline(holed).size() == holed.size());   // (not a whole rectangle)
}
