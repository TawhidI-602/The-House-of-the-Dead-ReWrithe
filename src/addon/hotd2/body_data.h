// HOTD2 add-on: what the character builder (character.cpp) reads of one HOTD2: the arcade cartridge, or the PC version
// (pc_game.h, for the bodies only it has). Our own code.
#pragma once

#include "addon/hotd2/belts.h"
#include "addon/hotd2/bodies.h"
#include "addon/hotd2/character.h"
#include "addon/hotd2/character_model.h"

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace hotd::hotd2 {

class BodyData {
public:
    virtual ~BodyData() = default;
    virtual const MemView& memory() const = 0;                        // the node trees
    virtual const std::map<int, FilePart>& models() const = 0;        // model id -> pol file, index
    virtual std::vector<Attachment> attachments() const = 0;          // worn pieces (hair), by the game's place
    virtual std::vector<Belt> belts(int type) const = 0;              // of a body type
    virtual const CartFiles::Pol* pol(const std::string& file) = 0;   // nullptr: no such file
    virtual std::optional<Image> texture(const std::string& file, int index) = 0;
    // the motions that fit the body (its rotation count), as clips without channels yet; false: err says why
    virtual bool motions(const Body& body, std::vector<std::pair<CharClip, Motion>>& out, std::string& err) = 0;
    virtual const char* pictureTag() const = 0;                       // after a picture's name
};

// one body as data (before the pack's passes)
bool buildBody(BodyData& data, const Body& body, CharacterModel& model, CharacterStats& stats, std::string& err);

} // namespace hotd::hotd2
