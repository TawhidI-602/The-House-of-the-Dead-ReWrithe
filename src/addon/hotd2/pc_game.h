// HOTD2 add-on: the bodies only the PC version has (the HOTD1 recap's), read from the player's own copy: its program's
// tables (pc_tables.h) and pol\, tex\, mot\ files. Nothing is run. Port of the prototype's exe.py / hod2data.Game.
#pragma once

#include "addon/hotd2/body_data.h"
#include "addon/hotd2/pc_source.h"
#include "addon/hotd2/pe_view.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace hotd::hotd2 {

struct PcTables;

class PcGame : public BodyData {
public:
    // `pc` must outlive this; false: Hod2.exe cannot be read, or is a build whose tables are not known
    bool open(const PcSource& pc, std::string& err);
    const std::vector<Body>& bodies() const { return bodies_; }   // the body type table's, named as the cartridge's
    const Body* body(const std::string& name) const;              // nullptr: none
    // the recap stage's eight scenery sections' model ids
    std::map<int, std::vector<int>> recapSections() const;
    // the scene's actors carry more motions: HOTD2's Magician's (boss5) and Goldman's own (gold)
    void sceneMotions(bool on) { scene_ = on; }

    const MemView& memory() const override { return exe_; }
    const std::map<int, FilePart>& models() const override { return models_; }
    std::vector<Attachment> attachments() const override { return {}; }   // (the recap bodies wear nothing)
    std::vector<Belt> belts(int type) const override;
    const CartFiles::Pol* pol(const std::string& file) override;
    std::optional<Image> texture(const std::string& file, int index) override;
    bool motions(const Body& body, std::vector<std::pair<CharClip, Motion>>& out, std::string& err) override;
    const char* pictureTag() const override { return ""; }

private:
    const PcSource* pc_ = nullptr;
    PeView exe_;
    const PcTables* t_ = nullptr;
    std::map<std::string, int> texNumber_, motNumber_;
    std::map<int, FilePart> models_;
    std::vector<Body> bodies_;
    std::map<std::string, std::unique_ptr<CartFiles::Pol>> pols_;
    std::map<std::string, std::vector<uint8_t>> texs_;
    bool scene_ = false;
};

} // namespace hotd::hotd2
