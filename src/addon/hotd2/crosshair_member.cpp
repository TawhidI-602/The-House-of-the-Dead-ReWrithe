// HOTD2 add-on: crosshairs-hotd2: HOTD2's two sights (scr_common.bin 71 and 72) as crosshair sets: "HOTD2 Sight" (player
// 2's shape for both, player 1's in red, keeping its shading) and "HOTD2 Arcade Sight" (the two as the cartridge has them).
// The home versions' three more shapes are the PC port's only. The prototype's crosspack.py.
#include "addon/hotd2/member_file.h"
#include "addon/hotd2/mesh.h"
#include "addon/hotd2/small_members.h"

#include <algorithm>

namespace hotd::hotd2 {

BuildResult crosshairMember(const Cart& cart, const std::filesystem::path& root, const Progress&, std::vector<std::string>& notes,
                            std::string& err)
{
    CartFiles files;
    if (!files.open(cart, err)) return BuildResult::Failed;
    std::optional<Image> p1 = files.texture("scr_common.bin", 71), p2 = files.texture("scr_common.bin", 72);
    if (!p1 || !p2) {
        err = "the sights cannot be read from scr_common.bin";
        return BuildResult::Failed;
    }
    for (Image* img : {&*p1, &*p2})
        for (size_t i = 0; i < img->rgba.size(); i += 4)
            if (!img->rgba[i + 3]) std::fill_n(&img->rgba[i], 3, uint8_t(0));
    Image red = *p2;
    for (size_t i = 0; i < red.rgba.size(); i += 4) {
        const double v = std::max({p2->rgba[i], p2->rgba[i + 1], p2->rgba[i + 2]});
        red.rgba[i] = uint8_t(v), red.rgba[i + 1] = uint8_t(v * 0.13), red.rgba[i + 2] = uint8_t(v * 0.10);
    }
    const struct { const char* name; const Image* a; } kSets[] = {{"HOTD2 Sight", &red}, {"HOTD2 Arcade Sight", &*p1}};
    for (const auto& set : kSets) {
        const std::filesystem::path dir = root / "crosshairs" / set.name;
        if (!writePng(dir / "p1.png", *set.a, err) || !writePng(dir / "p2.png", *p2, err) ||
            !writeText(dir / "sight.ini", "; HOTD2's 640 x 480 screen: 32 of its 480 lines\nlines = 480\nrecolor = on\n", err))
            return BuildResult::Failed;
    }
    notes.push_back("The Bullseye, Scope and Cross sights are only in HOTD2's PC version; the arcade dump has not got them.");
    const char* ini = "; HOTD2's crosshairs, built from your own copy\n[mod]\nname = Crosshairs\nauthor = ReWrithe\nversion = 1\n"
                      "type = textures\nmodels = both\n"
                      "description = HOTD2's crosshairs, on for every player while the pack is On (another pick in Options > Video > Crosshairs wins)\n"
                      "crosshair = HOTD2 Sight\n";
    return writeText(root / "mod.ini", ini, err) ? BuildResult::Ok : BuildResult::Failed;
}

} // namespace hotd::hotd2
