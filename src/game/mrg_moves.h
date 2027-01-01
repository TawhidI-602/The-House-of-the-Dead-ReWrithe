// MrG in Survival and Horde (user 2026-12-28: "MrG and Lubin in Horde and Survival"). The game never spawned him: he has a
// body of 19 joints and four motions of his own (MO_mrg_aruki / kiai / naguri / taore: a walk, a shout, a two-handed blow
// from over his head, a fall on his back), no enemy tables. He thinks as Simon (type 16) does, by Simon's tables, and moves
// by his own motions: pose_own gives his body a pose for each frame of Simon's.
#pragma once

#include <cstdint>

namespace hotd::game {

class Runtime;

constexpr int kMrgType = 5, kMrgDonor = 16;
// his tables beyond the borrowed ones (survivalCutTables; set back with them): Simon's joint count for the motions the game
// reads, his right upper arm's class, and the page his poses are made in
void mrgTables(Runtime& rt);

} // namespace hotd::game
