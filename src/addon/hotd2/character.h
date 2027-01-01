// HOTD2 add-on: one body as one rigged GLB: a glTF node per skeleton node, every part's mesh wholly on its node (one
// skin), HOTD2's belts (or a plain waist band), the hair HOTD2 hangs on the civilians' face masks, pictures inside, the
// cartridge's motions as clips. Port of the prototype's convert.py. Our own code.
#pragma once

#include "addon/hotd2/bodies.h"
#include "addon/hotd2/character_model.h"
#include "addon/hotd2/mesh.h"

#include <optional>
#include <string>

namespace hotd::hotd2 {

struct CharacterStats {
    int nodes = 0, parts = 0, triangles = 0, textures = 0, clips = 0, belts = 0;
};

class CharacterBuilder {
public:
    // `files` opened on the same cartridge; both must outlive the builder
    CharacterBuilder(const Cart& cart, CartFiles& files);
    const std::vector<Body>& bodies() const { return bodies_; }
    const Body* body(const std::string& name) const;   // nullptr: not on the cartridge
    bool build(const Body& body, CharacterModel& model, CharacterStats& stats, std::string& err);
    // build and write as it is (no pack passes): what the prototype's convert.py makes
    bool write(const Body& body, const std::string& path, CharacterStats& stats, std::string& err);
    // one of the cartridge's motions by its number, for that body (a motion its family list does not name)
    std::optional<CharClip> motionClip(const Body& body, int id) const;
    // what rig_damage.cpp reads the body's other models with
    const Tables& tables() const { return tables_; }
    CartFiles& files() const { return files_; }
    const std::map<int, FilePart>& models() const { return models_; }

private:
    CartFiles& files_;
    Tables tables_;
    std::map<int, FilePart> models_;
    std::vector<Attachment> attach_;
    std::vector<Body> bodies_;
    std::vector<std::string> motNames_;
};

} // namespace hotd::hotd2
