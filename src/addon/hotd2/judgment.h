// HOTD2 add-on: Chapter 1's boss, Judgment, as two cards' bodies: Kuarl (the armored giant with the axe, "boss1q") and
// Zeal (the small flying one with his wings, "boss1z"). HOTD2's program has a node tree and belts for each, and one for
// the wings ("boss1z_wing"), which it moves beside Zeal's. Our own code.
#pragma once

#include "addon/hotd2/bodies.h"

namespace hotd::hotd2 {

// gives the listed "boss1q", "boss1z" and "b6boss1z" (the Emperor's Zeal) their motions, and both Zeals their wings
void setUpJudgment(std::vector<Body>& bodies);

// a second tree hung on node `on` of `nodes`, its rotations in the slots from `firstSlot`
void hangTree(std::vector<SkelNode>& nodes, const std::vector<SkelNode>& hung, int on, int firstSlot);
// every frame of `body` with the hung tree's rotations after its own (`hung` starts again when it ends), its root `lift` higher
void hangMotion(Motion& body, const Motion* hung, int hungSlots, float lift);

} // namespace hotd::hotd2
