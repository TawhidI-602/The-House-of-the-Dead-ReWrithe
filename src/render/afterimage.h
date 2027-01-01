#pragma once
// bossopt (user 2026-12-22: "the hotd2 magician has different afterimages"): the HOTD2 Magician's afterimage look, read
// from Hod2.exe (static reading only; the PC port of the NAOMI game):
// - spawn 0x47D4A0 (called every [move record +0x19] frames by the boss's moves 0x47CCF6 / 0x47D10D / 0x47D78B): a task
//   0x47D580 with fade (+0x1320) 0xFF and model 0x5E5 (1509: a flat picture of the Magician, boss5.bin), at his body's
//   place, turned to face back (yaw + 0x8000)
// - each frame 0x47D580: fade -= 6, gone at <= 0x5A; else drawn in colour c x (r, g, b), c = 0.8 / (0xFF / fade) (an
//   integer division: 0.8 while fade >= 128, then 0.4), the colour by the Magician's phase (+0x131A, 3 when +0x131E >= 15):
//   0 (0, c / 8, c) blue, 1 (c, c / 8, 0) red, else (c, c, c)
// ReWrithe keeps HOTD1's afterimage task (when it appears, where, its own fade of 5 a frame from 0xFF): only the look
// changes. `age` is the frame of its life (0: the first drawn), `phase` 0 blue / 1 red / 2 other (HOTD1's colour word:
// 0x7EC0 blue as he flies, 0x001F red for the swoops), `custom` the Magician Afterimages mod's colour (0..1) or null.
#include <cstdint>

namespace hotd {

struct AfterimageLook {
    bool draw = false;
    float rgb[3] = {0, 0, 0};
};

inline int hotd2AfterimageFade(int age) { return 0xFF - 6 * (age + 1); }   // (0x47D580: fade -= 6 before the draw)

inline AfterimageLook hotd2Afterimage(int age, int phase, const float* custom)
{
    AfterimageLook out;
    const int fade = hotd2AfterimageFade(age);
    if (age < 0 || fade <= 0x5A) return out;   // (gone)
    const float c = 0.8f / float(0xFF / fade);
    out.draw = true;
    if (custom) {
        for (int i = 0; i < 3; ++i) out.rgb[i] = custom[i] * c;
        return out;
    }
    const float r = phase == 0 ? 0.0f : c, g = phase == 2 ? c : c * 0.125f, b = phase == 1 ? 0.0f : c;
    out.rgb[0] = r, out.rgb[1] = g, out.rgb[2] = b;
    return out;
}

// HOTD1's afterimage task (port/boss_magician.cpp magician_afterimage, 0x75410): fade starts at the Magician's (0xFF)
// and drops 5 a frame before its draw, so its age from the fade it has
inline int hotd1AfterimageAge(int fade) { return fade >= 0xFF ? 0 : (0xFF - fade) / 5 - 1; }

} // namespace hotd
