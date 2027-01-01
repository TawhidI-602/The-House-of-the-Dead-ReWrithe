// HOTD2 add-on: the PC version's crosshairs (pc_crosshairs.h).
#include "addon/hotd2/pc_crosshairs.h"

#include "addon/hotd2/member_file.h"
#include "addon/hotd2/prs.h"

#include "assets/archive.h"

#include <algorithm>

namespace hotd::hotd2 {

const PcNeed& pcCrosshairNeed()
{
    constexpr uint32_t k16 = 8 * 32 * 32 * 2, k4 = 8 * 32 * 32 / 2, kPalette = 16 * 2;
    static const PcNeed need{"tex/scr_common.bin", 0xedfab1b9u, k16, 0,
                             {{"tex/scr_common.bin", 0x4adc0835u, k4},
                              {"Hod2.exe", 0x59acacf4u, 0, kPalette},
                              {"Hod2.exe", 0xf835fa1eu, 0, kPalette}}};
    return need;
}

std::optional<std::array<Image, 8>> readPcCrosshairs(const PcSource& pc)
{
    const PcNeed& need = pcCrosshairNeed();
    const std::optional<std::vector<uint8_t>> file = pc.read(need.file);
    if (!file) return std::nullopt;
    const std::vector<uint8_t> d = prsLoad(file->data(), file->size());
    auto holds = [&](const PcNeed& n) {
        return d.size() >= n.tail && hotd::crc32(d.data() + d.size() - n.tail, n.tail) == n.crc;
    };
    const bool indexed = !holds(need);
    std::vector<uint16_t> palettes[2];   // red, blue
    if (indexed) {
        if (!holds(need.otherForm[0])) return std::nullopt;
        const std::optional<std::vector<uint8_t>> program = pc.read(need.otherForm[1].file);
        if (!program) return std::nullopt;
        for (int c = 0; c < 2; ++c) {
            const PcNeed& p = need.otherForm[size_t(1 + c)];
            const std::optional<size_t> at = findWindow(*program, p.window, p.crc);
            if (!at) return std::nullopt;
            for (size_t i = 0; i < p.window; i += 2)
                palettes[c].push_back(uint16_t((*program)[*at + i] | (*program)[*at + i + 1] << 8));
        }
    }
    const size_t each = indexed ? 32 * 32 / 2 : 32 * 32 * 2;
    std::array<Image, 8> out;
    for (size_t k = 0; k < out.size(); ++k) {
        const bool blue = k == 1 || k >= 5;
        const TexDesc desc{32, 32, indexed ? 0x500u : 0x900u, uint32_t(d.size() - each * (8 - k)), 0};
        std::optional<Image> img = decodeTexture(d.data(), d.size(), desc, indexed ? &palettes[blue] : nullptr);
        if (!img) return std::nullopt;
        for (size_t i = 0; i < img->rgba.size(); i += 4)
            if (!img->rgba[i + 3]) std::fill_n(&img->rgba[i], 3, uint8_t(0));
        out[k] = std::move(*img);
    }
    return out;
}

bool addPcCrosshairs(const PcSource& pc, const std::filesystem::path& member, std::string& err)
{
    const std::optional<std::array<Image, 8>> pictures = readPcCrosshairs(pc);
    if (!pictures) {
        err = "the PC version's crosshair pictures cannot be read";
        return false;
    }
    const char* const kNames[] = {"HOTD2 Bullseye", "HOTD2 Scope", "HOTD2 Cross"};
    for (int s = 0; s < 3; ++s) {
        const std::filesystem::path dir = member / "crosshairs" / kNames[s];
        if (!writePng(dir / "p1.png", (*pictures)[size_t(2 + s)], err) || !writePng(dir / "p2.png", (*pictures)[size_t(5 + s)], err) ||
            !writeText(dir / "sight.ini", "; HOTD2's 640 x 480 screen: 32 of its 480 lines\nlines = 480\nrecolor = on\n", err))
            return false;
    }
    return true;
}

} // namespace hotd::hotd2
