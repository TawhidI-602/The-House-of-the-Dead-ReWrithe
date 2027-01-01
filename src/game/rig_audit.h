// The mods' rigs audited against HOTD1's motions (rigqa, 2026-12-21; hotd --rig-audit-mods). Testing / research: no
// window, no game run. See rig_audit.cpp.
#pragma once

#include <string>

namespace hotd::game {

// every [rig] and [character] rig of the mods in `root` (a folder of mod folders, e.g. a pack's models\) with its own
// mod.ini options, posed by every motion of each type it replaces (characters: Rogan's body, type 2) plus the run-time
// look-at (rig.h auditRig). Writes <outPrefix>bodies.tsv (one row a rig x type) and <outPrefix>motions.tsv (one row a
// rig x type x motion) and prints a summary. A row fails when its worst triangle stretch is over 1.5 x and over HOTD1's
// own body's in the same frames, or when its jaw drifts more than 5 % of the head's height. The stretch is also given
// split: the triangles the file holds rigidly on one bone (they stretch only where the engine blends them: the neck
// band) and the file's own blend band (its weights as made, e.g. the HOTD2 bodies' waist). A row also fails when the
// rig's head sits turned on its chest more than 15 degrees on average over the type's own motions (rig.h
// ownMotionPrefix: Dr. Curien's head lay back). Returns the failing rows' count (0: all pass), -1 when the files cannot
// be read
int rigAuditMods(const std::string& root, const std::string& regions, const std::string& outPrefix);

} // namespace hotd::game
