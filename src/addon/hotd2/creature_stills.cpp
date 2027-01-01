// HOTD2 add-on: creature still models (creature_stills.h). Our own code.
#include "addon/hotd2/creature_stills.h"

#include "addon/hotd2/part_glb.h"
#include "addon/hotd2/part_tris.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>

namespace hotd::hotd2 {

void addPiece(Model& into, const Model& model, const Affine& at)
{
    for (const Chunk& chunk : model.chunks) {
        Chunk c = chunk;
        for (Strip& s : c.strips)
            for (Vertex& v : s.verts) {
                const V3 p = at.m * V3{v.v[0], v.v[1], v.v[2]} + at.t, n = at.m * V3{v.v[3], v.v[4], v.v[5]};
                for (size_t k = 0; k < 3; ++k) v.v[k] = float(p[k]), v.v[3 + k] = float(n[k]);
            }
        into.chunks.push_back(std::move(c));
    }
}

void turnAll(std::vector<Pose>& steps, double degrees)
{
    const double r = degrees * 3.14159265358979323846 / 180, c = std::cos(r), s = std::sin(r);
    const M3 m{{{c, 0, s}, {0, 1, 0}, {-s, 0, c}}};
    for (Pose& pose : steps)
        for (Piece& p : pose) p.at = {m * p.at.m, m * p.at.t};
}

V3 sharedCenter(const std::vector<std::vector<V3>>& steps)
{
    V3 lo{1e30, 1e30, 1e30}, hi{-1e30, -1e30, -1e30};
    for (const std::vector<V3>& step : steps)
        for (const V3& v : step)
            for (size_t k = 0; k < 3; ++k) lo[k] = std::min(lo[k], v[k]), hi[k] = std::max(hi[k], v[k]);
    return lo[0] > hi[0] ? V3{0, 0, 0} : 0.5 * (lo + hi);
}

std::string creatureSection(const Creature& c)
{
    std::string s = "\r\n[item]\r\nname = " + c.name + "\r\ngroup = creature\r\n";
    for (size_t i = 0; i < c.steps.size(); ++i)
        s += std::string(i ? "step" : "file") + " = items/" + c.key + "_" + std::to_string(i) + ".glb\r\n";
    return s + "text = " + c.text + "\r\n";
}

bool writeCreature(CharacterBuilder& builder, const Creature& c, const std::filesystem::path& dir, std::string& ini, std::string& err)
{
    std::map<uint32_t, std::shared_ptr<Model>> loaded;
    std::string pol;
    std::vector<Model> shapes(c.steps.size());
    for (size_t i = 0; i < c.steps.size(); ++i)
        for (const Piece& piece : c.steps[i]) {
            const auto at = builder.models().find(int(piece.model));
            if (at == builder.models().end() || (!pol.empty() && at->second.file != pol))
                return err = "the cartridge has not the models of " + c.name, false;
            pol = at->second.file;
            std::shared_ptr<Model>& m = loaded[piece.model];
            if (!m && !(m = loadModel(builder, pol, at->second.index))) return err = c.name + " cannot be read", false;
            addPiece(shapes[i], *m, piece.at);
        }
    std::vector<std::vector<PartTri>> tris;
    std::vector<std::vector<V3>> points;
    for (const Model& m : shapes) {
        tris.push_back(partTriangles(m));
        if (tris.back().empty()) return err = c.name + " has no mesh", false;
        points.push_back(corners(tris.back()));
    }
    const M3 mirror{{{1, 0, 0}, {0, 1, 0}, {0, 0, -1}}};
    const V3 t = -1.0 * (mirror * sharedCenter(points));
    for (size_t i = 0; i < tris.size(); ++i) {
        const std::string name = c.key + "_" + std::to_string(i);
        if (!writePartGlb(dir / (name + ".glb"), builder.files(), pol, tris[i], mirror, t, name, err)) return false;
    }
    ini += creatureSection(c);
    return true;
}

bool posedBody(CharacterBuilder& builder, const char* name, int motion, int frames, std::vector<Pose>& out, std::string& err)
{
    const Body* body = builder.body(name);
    std::vector<SkelNode> nodes;
    if (!body || !readSkeleton(builder.tables().block(), body->root, nodes, err))
        return err = std::string("the cartridge has no body ") + name, false;
    const std::optional<CharClip> clip = builder.motionClip(*body, motion);
    if (!clip || clip->frames < 1) return err = std::string("the cartridge has no motion for ") + name, false;
    CharacterModel skeleton;
    skeleton.nodes.resize(nodes.size());
    for (size_t i = 0; i < nodes.size(); ++i) {
        skeleton.nodes[i].parent = nodes[i].parent;
        skeleton.nodes[i].translation = {nodes[i].offset[0], nodes[i].offset[1], nodes[i].offset[2]};
    }
    CharClip turns = *clip;   // (without the root's travel)
    std::erase_if(turns.channels, [](const ClipChannel& ch) { return !ch.rotation; });
    out.clear();
    for (int f = 0; f < frames; ++f) {
        const std::vector<Affine> world = worldOf(skeleton, clipLocals(skeleton, turns, size_t(f * clip->frames / frames)));
        Pose pose;
        for (size_t i = 0; i < nodes.size(); ++i)
            if (nodes[i].model) pose.push_back({nodes[i].model, world[i]});
        out.push_back(std::move(pose));
    }
    return true;
}

} // namespace hotd::hotd2
