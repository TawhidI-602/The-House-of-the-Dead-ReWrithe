// HOTD2 add-on: the PC version's files the HOTD1 recap is built from, by content: the Japanese release's and the
// English / European one's (the models are the same bytes; the pictures are stored in another order, the motions end
// without the padding). Kept apart from pcNeeds() (pc_source.h): a changed recap file must not cost the crosshairs.
#pragma once

#include "addon/hotd2/pc_source.h"

namespace hotd::hotd2 {

const std::vector<PcNeed>& pcRecapFiles();

} // namespace hotd::hotd2
