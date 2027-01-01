// HOTD2 add-on: Keith on HOTD1's Saruzou (keith_part.h). Our own code.
#include "addon/hotd2/keith_part.h"

#include "addon/hotd2/part_glb.h"
#include "addon/hotd2/part_tris.h"

#include <algorithm>
#include <cstdio>

namespace hotd::hotd2 {

namespace {

constexpr int kHipNode = 9, kTailNode = 16, kLastPart = 15, kBody = 1;   // HOTD1's body 1: the monkey
constexpr int kWaist = 9243;   // the piece between his chest and hips, in the hips' space (no node has it)

} // namespace

int monkeyNode(const std::string& name)
{
    constexpr struct { const char* part; int node; } kParts[] = {
        {"amune", 1}, {"aata", 2},  {"akar", 3},  {"audr", 4},  {"aud", 4},  {"ater", 5},  {"akal", 6},  {"audl", 7},  {"atel", 8},
        {"koshi", 9}, {"amol", 10}, {"asul", 11}, {"aasl", 12}, {"amor", 13}, {"asur", 14}, {"aasr", 15}};
    std::string part;
    for (const char* prefix : {"mon_", "monff_", "monbb_", "monffkoshi", "monbbkoshi", "monkoshi"}) {
        const std::string p = prefix;
        if (name.rfind(p, 0) != 0) continue;
        part = p.back() == '_' ? name.substr(p.size()) : "koshi" + name.substr(p.size());
        break;
    }
    if (part.size() >= 3 && part.compare(part.size() - 3, 3, "_DD") == 0) return 0;
    part = part.substr(0, part.find('_'));
    for (const auto& p : kParts)
        if (part == p.part) return p.node;
    return 0;
}

int monkeyWound(const std::string& name)
{
    const size_t at = name.find("_dam0");
    return at == std::string::npos || at + 5 >= name.size() ? 0 : name[at + 5] == '0' ? 1 : 2;
}

bool addKeithWaist(CharacterBuilder& builder, std::vector<Pose>& steps)
{
    const Body* body = builder.body("zskamere");
    std::vector<SkelNode> nodes;
    std::string err;
    if (!body || !readSkeleton(builder.tables().block(), body->root, nodes, err) || nodes.size() <= size_t(kHipNode)) return false;
    for (Pose& pose : steps) {
        const auto hips = std::find_if(pose.begin(), pose.end(), [&](const Piece& p) { return p.model == nodes[size_t(kHipNode)].model; });
        if (hips == pose.end()) return false;
        const Affine at = hips->at;   // (push_back moves the pieces)
        pose.push_back({uint32_t(kWaist), at});
    }
    return true;
}

bool keithPart(CharacterBuilder& builder, Hotd1Data& h1, const std::filesystem::path& member, std::string& ini, std::string& err)
{
    const Body* body = builder.body("zskamere");
    std::vector<SkelNode> nodes;
    if (!body || !readSkeleton(builder.tables().block(), body->root, nodes, err) || nodes.size() <= size_t(kTailNode))
        return err = "the cartridge has no Keith", false;
    const std::vector<H1Node>& theirs = h1.body(kBody);
    if (theirs.size() <= size_t(kLastPart)) return err = "HOTD1's monkey cannot be read", false;
    // the bone each part runs along: to its child, along x in both skeletons
    auto bone = [](const auto& tree, int node, auto&& x) {
        for (size_t i = 0; i < tree.size(); ++i)
            if (tree[i].parent == node && x(tree[i]) > 1.0) return x(tree[i]);
        return 0.0;
    };
    const auto ourX = [](const SkelNode& n) { return double(n.offset[0]); };
    const auto theirX = [](const H1Node& n) { return double(n.offset[0]); };
    const double size = bone(theirs, 3, theirX) / bone(nodes, 3, ourX);   // (the upper arm: the body's size)
    if (!(size > 0.5 && size < 2.0)) return err = "Keith and the monkey are not alike", false;

    std::string pol;
    auto loadId = [&](int id) -> std::shared_ptr<Model> {
        const auto at = builder.models().find(id);
        if (at == builder.models().end()) return nullptr;
        pol = at->second.file;
        return loadModel(builder, at->second.file, at->second.index);
    };
    // a part's wounded models follow it on the cartridge
    auto load = [&](int node, int wound = 0) { return loadId(int(nodes[size_t(node)].model) + wound); };
    for (const uint32_t id : h1.modelIds()) {
        const H1Model* h = h1.model(id);
        const int node = h ? monkeyNode(h->name) : 0;
        if (!node) continue;
        Model shape;
        if (const std::shared_ptr<Model> m = load(node, monkeyWound(h->name))) addPiece(shape, *m, {});
        if (node == kHipNode) {   // with the waist, and the tail as it rests
            if (const std::shared_ptr<Model> m = loadId(kWaist)) addPiece(shape, *m, {});
            V3 at{0, 0, 0};
            for (size_t i = kTailNode; i < nodes.size(); ++i) {
                at = at + V3{nodes[i].offset[0], nodes[i].offset[1], nodes[i].offset[2]};
                if (const std::shared_ptr<Model> m = load(int(i))) addPiece(shape, *m, {M3{}, at});
            }
        }
        const std::vector<PartTri> tris = partTriangles(shape);
        if (tris.empty()) return err = "Keith cannot be read", false;
        const double long1 = bone(theirs, node, theirX), long2 = bone(nodes, node, ourX);
        const double sx = long1 > 0 && long2 > 0 ? long1 / long2 : size;
        char name[32];
        std::snprintf(name, sizeof name, "mon_o%x", unsigned(id));
        const M3 m{{{sx, 0, 0}, {0, size, 0}, {0, 0, -size}}};
        if (!writePartGlb(member / "models" / (std::string(name) + ".glb"), builder.files(), pol, tris, m, V3{0, 0, 0}, name, err))
            return false;
        ini += "\r\n[model]\r\n; Keith's node " + std::to_string(node) + " on HOTD1's " + h->name + "\r\nid = " +
               std::string(name + 5) + "\r\nfile = models\\" + name + ".glb\r\n";
    }
    return true;
}

} // namespace hotd::hotd2
