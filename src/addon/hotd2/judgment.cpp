// HOTD2 add-on: Judgment (judgment.h).
#include "addon/hotd2/judgment.h"

#include <string>

namespace hotd::hotd2 {

namespace {

// boss1's motion file (30 Hz), places in it: 0-5 the wings (7 rotations), 6-23 Kuarl, 24-38 Zeal (both 16)
constexpr const char* kFamily = "boss1";
constexpr int kKuarlFirst = 6, kKuarlLast = 23, kZealFirst = 24, kZealLast = 38, kFlap = 3;
// HOTD2 places Zeal in the air by code: his root moves about 0. Lifted by his own leg length, straight legs stand on 0.
constexpr float kZealLift = 8.0f;
constexpr int kWingOn = 1;   // (the wings on the chest: their tree starts there)

Body* named(std::vector<Body>& bodies, const char* name)
{
    for (Body& b : bodies)
        if (b.name == name) return &b;
    return nullptr;
}

} // namespace

void setUpJudgment(std::vector<Body>& bodies)
{
    if (Body* k = named(bodies, "boss1q")) k->family = kFamily, k->firstPlace = kKuarlFirst, k->lastPlace = kKuarlLast;
    // Zeal, and the Emperor's copy of him (the dining hall of Chapter 6): each with his own wing tree
    for (const std::string& name : {std::string("boss1z"), std::string("b6boss1z")}) {
        Body* z = named(bodies, name.c_str());
        const Body* w = named(bodies, (name + "_wing").c_str());
        if (!z) continue;
        z->family = kFamily, z->firstPlace = kZealFirst, z->lastPlace = kZealLast, z->lift = kZealLift;
        if (w) z->hung = w->root, z->hungType = w->type, z->hungOn = kWingOn, z->hungPlace = kFlap, z->hungSlots = w->slots;
    }
}

void hangTree(std::vector<SkelNode>& nodes, const std::vector<SkelNode>& hung, int on, int firstSlot)
{
    const int first = int(nodes.size());
    for (SkelNode n : hung) {
        n.parent = n.parent < 0 ? on : n.parent + first;
        n.slot += firstSlot;
        nodes.push_back(n);
    }
}

void hangMotion(Motion& body, const Motion* hung, int hungSlots, float lift)
{
    for (int f = 0; f < body.frames; ++f) body.root[size_t(3 * f + 1)] += lift;
    if (hungSlots <= 0) return;
    const size_t own = size_t(3 * body.nodes), more = size_t(3 * hungSlots);
    std::vector<int16_t> rot;
    rot.reserve((own + more) * size_t(body.frames));
    for (int f = 0; f < body.frames; ++f) {
        const auto at = body.rot.begin() + std::ptrdiff_t(own * size_t(f));
        rot.insert(rot.end(), at, at + std::ptrdiff_t(own));
        if (hung && hung->frames > 0 && hung->nodes == hungSlots) {
            const auto h = hung->rot.begin() + std::ptrdiff_t(more * size_t(f % hung->frames));
            rot.insert(rot.end(), h, h + std::ptrdiff_t(more));
        } else
            rot.insert(rot.end(), more, int16_t(0));
    }
    body.rot = std::move(rot);
    body.nodes += hungSlots;
}

} // namespace hotd::hotd2
