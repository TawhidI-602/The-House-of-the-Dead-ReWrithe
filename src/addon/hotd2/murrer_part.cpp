// HOTD2 add-on: HOTD2's Murrer on HOTD1's (murrer_part.h). Our own code.
#include "addon/hotd2/murrer_part.h"

#include "addon/hotd2/part_glb.h"
#include "addon/hotd2/part_tris.h"

#include <cstdio>

namespace hotd::hotd2 {

namespace {
constexpr int kTornPicture = 6;   // mol.bin: the torn ring's golden frill
}

const std::vector<MurrerPart>& murrerParts()
{
    // rings behind the neck (mol_mobodyb..g), the neck ring (mobodya), the jaws (moheada, moheadb), and the body HOTD1
    // puts at the head when it is shot (moly_bodyby), which lies where the neck ring does
    static const std::vector<MurrerPart> kParts = {
        {0x436, 5400, 0, false}, {0x438, 5402, 0, false}, {0x43A, 5404, 0, false}, {0x43C, 5406, 0, false},
        {0x43E, 5408, 0, false}, {0x440, 5410, 0, false}, {0x434, 5396, 0, false}, {0x442, 5412, 0, false},
        {0x444, 5414, 0, false}, {0x446, 5399, -1.71, true}};
    return kParts;
}

bool murrerPart(CharacterBuilder& builder, const std::filesystem::path& member, std::string& ini, std::string& err)
{
    for (const MurrerPart& part : murrerParts()) {
        const auto at = builder.models().find(int(part.model));
        const std::shared_ptr<Model> model =
            at == builder.models().end() ? nullptr : loadModel(builder, at->second.file, at->second.index);
        if (!model) return err = "the cartridge has no Murrer", false;
        char name[32], text[200];
        std::snprintf(name, sizeof name, "mol_o%x", unsigned(part.id));
        PartExtra extra;
        if (part.torn) extra.bloodTextures = {kTornPicture};
        const M3 mirror{{{1, 0, 0}, {0, 1, 0}, {0, 0, -1}}};
        if (!writePartGlb(member / "models" / (std::string(name) + ".glb"), builder.files(), at->second.file,
                          partTriangles(*model), mirror, V3{0, 0, part.shift}, name, err, &extra))
            return false;
        std::snprintf(text, sizeof text, "\r\n[model]\r\n; HOTD2's Murrer, %s model %d, z mirrored\r\nid = %x\r\nfile = models\\%s.glb\r\n",
                      at->second.file.c_str(), at->second.index, unsigned(part.id), name);
        ini += text;
    }
    return true;
}

} // namespace hotd::hotd2
