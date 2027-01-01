// Arms, hands and heads shot off the cut creatures (user 2026-12-29: "is there way to add gore and dismemberment to all of the
// cut creatures that dont support it?"): Disiprin, Syndy, Baba and MrG, whose damage rows the game left empty. They take the
// game's own torn stumps, the zombies' hands', which are blood alone (palette entry 1023: they follow the Blood Color) and so
// fit any skin. Debu, Neozom and Lubin have their own. Survival and Horde (survivalCutTables; set back with its tables)
#pragma once

#include <cstdint>

namespace hotd::game {

class Runtime;
constexpr uint32_t kStumpRight = 0x795, kStumpLeft = 0x793, kBentleyHead = 0x1128;   // (Bentley's wounded head: Debu's second)
bool cutGoreType(int type);         // one of the four
bool cutGoreSevers(int type, int cls);                 // its last wound takes what hangs on it (an arm its hand)
uint32_t cutGoreStump(int type, int cls);              // the stump a part of this class leaves; 0: it stays whole
void cutGoreFit(int type, int cls, float* rot, float* pos);   // a stump's matrix (the axes, 9 floats; the place, 3): as thick as what it closes
void cutGoreTables(Runtime& rt);
void cutGoreFrame(Runtime& rt);     // a frame's end: the stumps as thick as the arm or neck they close (draws only)

void cutWoundsFrame(Runtime& rt);   // .. after what moves the bodies' draws: their wounds on them (cut_wounds.h; draws only)
int cutArmsHang();                  // frames in which an upper arm was drawn beside a chest torn to its last (the check's: 0)
int cutGoreSeen();                  // the part classes whose stumps were drawn since the start, as bits, and from bit 16 on the wounded (the check's)

} // namespace hotd::game
