#pragma once
// bossopt (user 2026-12-22: the HOTD2 Magician's "big dark-red layer"): the HOTD1 Magician's arms are drawn flat (header
// 0x8F0400: every polygon untextured in palette entry 0x3BF, a dark red silhouette; Runtime::header_ram_flat). A pack
// model in their place took that flat colour too. A pack model with flat = hit (mod.ini [model]) keeps only the bosses'
// white hit flash (header 0x802400 -> entry 7) and draws its own pictures otherwise.
#include <cstdint>

namespace hotd {

// a game's flat draw (DrawModel::flat: a palette entry) kept on this model? hitOnly: the model's pack says flat = hit
inline bool flatKept(uint16_t entry, bool hitOnly) { return !hitOnly || entry == 7; }

} // namespace hotd
