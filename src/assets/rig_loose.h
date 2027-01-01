// The pieces of a rig's wound meshes that would hang in the air (user 2026-12-30, the HOTD2 add-on: "i dont want any of theri floating
// texures or gores"): a torn end left on a part that no longer reaches it, the hair of a head that is off, the half of a chest
// that has nothing under it. Found once, as the rig is loaded, on its rest pose.
#pragma once

namespace hotd::rig {

struct RigModel;

// fills RigModel::triLoose (a stump's triangle: bit s set: not drawn while its parent shows stage s, bit 0 its whole mesh) and takes
// the damage stages out of RigModel::stages that do not touch the part below them; RigModel::armLoose
void markLoose(RigModel& rig);

} // namespace hotd::rig
