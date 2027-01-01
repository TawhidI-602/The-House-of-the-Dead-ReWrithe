// HOTD2 add-on: the HOTD1 recap's five playable characters (Rogan, G, Curien, the Magician, Samson), which only the PC
// version has: their card lines and their models through the same passes as the arcade's characters. The prototype's
// charpack.py and frontpack.py. Our own code.
#pragma once

#include "addon/hotd2/character.h"
#include "addon/hotd2/character_model.h"
#include "addon/hotd2/pc_game.h"

#include <filesystem>
#include <string>

namespace hotd::hotd2 {

struct RecapCard {
    const char* body;
    const char* name;    // as the card is called
    const char* lines;   // the [character] section's lines after its order (CRLF)
};
const RecapCard* recapCard(const std::string& body);   // nullptr: not one of the five
// `cart`: the arcade's builder (the Magician's card also gets HOTD2's Magician's clips: the same nodes)
bool buildRecapCard(PcGame& pc, CharacterBuilder& cart, const RecapCard& card, CharacterModel& model, std::string& err);
// the tendrils HOTD2's recap loads with its Magician (boss4_hrs / kls / mls_hod1, 50 models each): into
// `root`\parts\magician_recap, `lines` the card's attach lines
bool recapMagicianLoops(PcGame& pc, const std::filesystem::path& root, std::string& lines, std::string& err);

} // namespace hotd::hotd2
