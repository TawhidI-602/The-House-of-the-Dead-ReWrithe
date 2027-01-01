// The Character Creator's own colors (charmaker.h ownColor / partKind): what each roster type's skin, hair, top and bottom
// look like without a chosen color
#include "game/charmaker.h"

#include "assets/assets.h"

#include <algorithm>
#include <initializer_list>
#include <map>
#include <vector>

namespace hotd::game::charmaker {

namespace {
struct Own {
    int skin, hair, top, bottom;   // 0xRRGGBB, -1: it has none
    // the median brightness (0..255), seen from the front, of the face / hair / top / bottom texels, Sophie's skirt's, the hands'
    float med[6] = {0, 0, 0, 0, 0, 0};
    float wound = 60;   // (creator2) and the painted wounds'
};
// measured: the mean color of the type's pixels of each kind, drawn from four sides (private notes: HOTD_MAKER_PROBE's
// refs run); the arcade's models, the PC's
// (76, the Magician, in both: not his medians. His flesh and horns are near black: with the median as the typical tone a color filled
// them flat (user 12-23: "the hotd1 being colored does not look good"). Tones well over it keep them dark, only their veins and edges in color)
const std::map<int, Own> kArcade = {
    {2, {0xE29656, 0x130000, 0x321C0E, 0x3A2F2F, {188.2, 5.1, 37.0, 54.0, 0, 145.4}}},
    {13, {0xF4BB77, 0x000000, 0x060708, 0x090808, {204.0, 0.1, 4.0, 5.0, 0, 173.2}}},
    {14, {0xF0B673, 0x070606, 0x060201, 0x240E05, {204.0, 11.0, 1.2, 15.1, 0, 178.6}}},
    {15, {0xEDB371, 0x030300, 0x060902, 0x030903, {204.0, 0.1, 1.8, 4.1, 0, 207.7}}},
    {17, {0xF1AF6A, 0x000000, 0x96ACB8, 0x7B8C95, {198.2, 0.1, 167.1, 146.2, 0, 204.0}}},
    {19, {0xEDAE69, 0x070700, 0x96ACB8, 0x7B8C95, {200.5, 0.1, 167.1, 146.2, 0, 198.2}}},
    {20, {0xF3B16C, 0x000000, 0x96ACB8, 0x7B8C95, {204.0, 0.1, 167.1, 146.2, 0, 205.9}}},
    {21, {0xF1AF6A, 0x000000, 0x96ACB8, 0x7B8C95, {195.9, 0.1, 167.1, 146.2, 0, 204.0}}},
    {22, {0xF0B774, 0x030300, 0x96ACB8, 0x7B8C95, {207.7, 0.1, 167.1, 146.2, 0, 205.9}}},
    {49, {0xF4BC78, 0x000000, 0x96ACB8, 0x7B8C95, {207.7, 0.1, 167.1, 146.2, 0, 204.0}}},
    {60, {0xD47E42, 0x000000, 0x73664B, 0x7E6B43, {176.8, 0.1, 84.2, 129.3, 0, 200.5}}},
    {34, {0xF7C57F, 0x654600, 0x4E1B14, 0x573B24, {215.5, 73.4, 26.5, 72.9, 9.3, 211.8}}},
    {23, {0xF1BE7D, 0x000000, 0x99AFBC, 0x7D8E97, {215.5, 0.1, 167.1, 140.9, 0, 209.7}}},
    {25, {0xF0BD7C, 0x493D1E, 0x99AFBC, 0x7D8D97, {215.5, 71.9, 167.1, 140.9, 0, 200.5}}},
    {26, {0xF5C37F, 0x020000, 0x99AFBC, 0x7D8E97, {215.5, 0.1, 167.1, 140.9, 0, 202.3}}},
    {27, {0xF2BF7C, 0x2E250D, 0x99AFBC, 0x7D8E97, {215.5, 39.5, 167.1, 140.9, 0, 211.8}}},
    {67, {0xDBAB80, 0x654701, 0x481711, 0x271D13, {195.3, 73.4, 26.5, 37.3, 9.3, 200.9}}},
    {11, {0x2E3539, 0x020201, 0x3F4C53, 0x040508, {103.1, 0.1, 97.7, 0.1, 0, 75.7}, 20.5f}},
    {28, {0x5D6F7D, 0x020201, 0x010101, 0x010204, {113.9, 0.1, 0.1, 0.1, 0, 0.1}, 26.5f}},
    {29, {0x5A6975, 0x020301, 0x3E3223, 0x0B0A09, {111.3, 0.1, 69.6, 0.1, 0, 103.1}}},
    {16, {0x586974, 0x050804, 0x384249, 0x17171E, {109.8, 0.1, 72.4, 37.4, 0, 8.7}, 26.5f}},
    {24, {0x705B4F, 0x0B0000, 0x251A15, 0x271A15, {95.9, 0.1, 23.9, 29.6, 0, 0.1}}},
    {57, {0x44523C, 0x010101, 0x0B0F0B, 0x050706, {69.9, 0.1, 0.3, 0.1, 0, 0.1}, 17.9f}},
    {3, {0x11341E, -1, 0x17381F, 0x092815, {25.0, 0, 26.7, 19.6, 0, 29.1}}},
    {47, {0x551710, 0x020000, 0x230A07, 0x030202, {35.2, 0.1, 10.5, 0.1, 0, 8.7}}},
    {84, {0x402525, -1, 0x441810, 0x101010, {43.4, 0, 37.8, 0.6, 0, 4.5}, 70.4f}},
    {83, {0x363729, -1, 0x2E3024, 0x010200, {72.7, 0, 47.3, 0.1, 0, 34.3}, 26.5f}},
    {56, {0x2E3539, 0x020201, 0x3F4C53, 0x040508, {103.1, 0.1, 88.6, 0.1, 0, 75.7}, 24.2f}},
    {52, {0x0A0A11, -1, 0x090910, 0x06060C, {7.8, 0, 4.1, 1.3, 0, 0.6}}},
    {33, {0x30373F, 0x020201, 0x353B44, 0x0C0902, {95.4, 0.1, 97.7, 0.1, 0, 14.5}, 60.0f}},
    {12, {0x30383B, 0x020201, 0x3A474D, 0x020303, {75.7, 0.1, 93.0, 0.1, 0, 63.5}, 26.5f}},
    {30, {0x5A676E, 0x040503, 0x2F3844, 0x141624, {113.9, 0.1, 59.9, 12.2, 0, 6.9}, 85.2f}},
    {32, {0x47150F, -1, 0x370C07, 0x110D0A, {34.0, 0, 32.2, 0.1, 0, 18.8}}},
    {53, {0x6D6E6A, 0x020204, 0x252120, 0x060404, {115.3, 0.1, 10.4, 0.1, 0, 0.1}}},
    {76, {0x272730, 0x030503, 0x21212B, 0x030303, {62.0, 26.0, 87.0, 30.0, 0, 0}}},
};
const std::map<int, Own> kPc = {
    {2, {0xD7A37E, 0x220403, 0x6A4C38, 0x6F6C6B, {190.5, 11.6, 87.6, 123.8, 0, 190.5}}},
    {13, {0xE6B790, 0x0C0404, 0x1C1D20, 0x1C1819, {190.5, 7.5, 30.7, 24.3, 0, 215.7}}},
    {14, {0xEBC49A, 0x0F0E0E, 0x291312, 0x624A3E, {215.7, 16.3, 27.8, 84.5, 0, 215.7}}},
    {15, {0xDDA87D, 0x0E0404, 0x26251F, 0x272424, {187.0, 7.5, 37.8, 43.0, 0, 215.7}}},
    {17, {0xDCAD8A, 0x0A0808, 0xD9DADA, 0xCCCDCD, {187.0, 8.0, 214.7, 214.7, 0, 187.0}}},
    {19, {0xDDAB86, 0x0C0909, 0xD9DADA, 0xCCCDCD, {187.0, 8.0, 214.7, 214.7, 0, 187.0}}},
    {20, {0xDAA884, 0x0B0908, 0xD9DADA, 0xCCCDCD, {187.0, 8.0, 214.7, 214.7, 0, 187.0}}},
    {21, {0xDBAA85, 0x0A0807, 0xD9DADA, 0xCCCDCE, {187.0, 8.0, 214.7, 214.7, 0, 187.0}}},
    {22, {0xDEAF8C, 0x0A0908, 0xD9DADA, 0xCCCDCD, {206.7, 8.0, 214.7, 214.7, 0, 187.0}}},
    {49, {0xE0B18D, 0x0A0908, 0xD9DADA, 0xCCCDCD, {187.0, 8.0, 214.7, 214.7, 0, 187.0}}},
    {60, {0xC3845C, 0x0E0505, 0xBCB9BD, 0x9F9684, {161.5, 7.5, 191.1, 181.4, 0, 206.7}}},
    {34, {0xECCEB5, 0x776F01, 0x835023, 0xA38872, {215.7, 105.1, 83.3, 132.9, 67.5, 206.7}}},
    {23, {0xE5C4AB, 0x1A100C, 0xD4D5D5, 0xCECFD0, {215.7, 19.9, 214.7, 214.7, 0, 206.7}}},
    {25, {0xE6C6AF, 0x886D50, 0xD4D5D6, 0xCFCFD0, {215.7, 110.5, 214.7, 214.7, 0, 206.7}}},
    {26, {0xE4BFA3, 0x391A04, 0xD4D5D6, 0xCECFD0, {215.7, 24.5, 214.7, 214.7, 0, 206.7}}},
    {27, {0xE6C1A4, 0x5A5A01, 0xD4D5D5, 0xCECFD0, {215.7, 81.6, 214.7, 214.7, 0, 206.7}}},
    {67, {0xC9C0A9, 0x786F02, 0x804F24, 0xA78B75, {190.7, 105.1, 83.3, 160.0, 67.5, 214.3}}},
    {11, {0x3E4044, 0x080A0C, 0x646870, 0x181A1D, {123.8, 6.6, 138.0, 27.0, 0, 41.2}, 48.1f}},
    {28, {0x797F8C, 0x080A0C, 0x1D1E1F, 0x191C1E, {138.0, 6.6, 30.7, 31.0, 0, 24.3}, 65.2f}},
    {29, {0x7D7E7F, 0x080909, 0x9C7A61, 0x33281F, {164.9, 8.0, 151.5, 27.6, 0, 6.6}, 48.1f}},
    {16, {0x7F8189, 0x090A0A, 0x55585F, 0x2A2C30, {138.0, 6.6, 123.8, 63.6, 0, 49.5}, 48.1f}},
    {24, {0x8E847D, 0x280B07, 0x605C5B, 0x675E5B, {164.9, 7.5, 110.8, 109.1, 0, 6.6}, 31.0f}},
    {57, {0x5D5F5D, 0x090B0C, 0x3E403D, 0x262828, {109.1, 6.6, 69.6, 30.7, 0, 11.6}, 65.2f}},
    {3, {0x23533C, -1, 0x305C40, 0x2F6345, {67.0, 0, 82.3, 82.3, 0, 82.3}}},
    {47, {0xBA0909, 0x0A0B0C, 0x610E0F, 0x121111, {48.1, 6.6, 48.1, 16.3, 0, 65.2}}},
    {84, {0x746B6C, -1, 0x6B584A, 0x2E2D2E, {132.9, 0, 94.7, 55.0, 0, 94.7}}},
    {83, {0x545351, -1, 0x504F4E, 0x1F1F21, {101.6, 0, 88.4, 30.7, 0, 72.3}, 48.1f}},
    {56, {0x3E4044, 0x080A0C, 0x646870, 0x181A1D, {123.8, 6.6, 138.0, 27.0, 0, 41.2}, 48.1f}},
    {52, {0x3E4045, -1, 0x696D75, 0x171A1D, {123.8, 0, 138.0, 27.0, 0, 32.7}, 48.1f}},
    {33, {0x56575C, 0x080A0C, 0x7D818A, 0x251B15, {123.8, 6.6, 138.0, 39.3, 0, 49.5}, 65.2f}},
    {12, {0x56575C, 0x080A0C, 0x7D818A, 0x251B15, {123.8, 6.6, 138.0, 39.3, 0, 49.5}, 65.2f}},
    {30, {0x635D5F, 0x0F0E0E, 0x51565F, 0x2E3740, {102.2, 6.6, 77.9, 51.4, 0, 23.9}, 65.2f}},
    {32, {0x970809, -1, 0x850708, 0x262323, {65.2, 0, 48.1, 41.2, 0, 48.1}}},
    {53, {0x8D8382, 0x070809, 0x665D55, 0x302F2F, {148.4, 6.6, 110.8, 61.7, 0, 78.1}, 39.3f}},
    {76, {0x404042, 0x171818, 0x3F414A, 0x0E0F10, {84.0, 52.0, 128.0, 66.0, 0, 0}}},
};
// parts more than twice as light or dark as the rest of their area (Kageo's legs under his dark hips): their own median
struct PartTone { int type, cls; float med; };
const std::vector<PartTone> kArcadeParts = {
    {13, 13, 16.0f},
    {16, 9, 11.9f},
    {16, 10, 11.9f},
    {24, 9, 5.7f},
    {24, 12, 3.9f},
    {24, 13, 56.9f},
    {3, 9, 7.6f},
    {84, 9, 0.1f},
    {84, 10, 5.0f},
    {84, 12, 39.0f},
    {84, 13, 51.0f},
    {33, 12, 24.1f},
    {33, 13, 30.7f},
    {30, 10, 9.4f},
    {30, 12, 55.8f},
    {30, 13, 62.5f},
    {32, 9, 4.2f},
    {32, 10, 1.5f},
    {32, 12, 26.9f},
    {32, 13, 37.8f},
    {53, 13, 12.8f},
};
const std::vector<PartTone> kPcParts = {
    {57, 12, 83.9f},
    {84, 9, 16.3f},
    {33, 9, 8.0f},
    {12, 9, 8.0f},
};
}   // namespace

constexpr float kSophieShoes[2] = {24.0f, 40.0f};   // (the median brightness of her shoes' red: arcade, PC)

int ownColor(int type, int tint, bool pc)
{
    const auto& m = pc ? kPc : kArcade;
    const auto it = m.find(type);
    if (it == m.end()) return -1;
    switch (tint) {
    case kTintSkin: return it->second.skin;
    case kTintHair: return it->second.hair;
    case kTintTop: return it->second.top;
    case kTintBottom: return it->second.bottom;
    default: return -1;
    }
}

int partKind(int type, int cls)
{
    if (type == kMagicianType) return kPartMagician | kPartCreature;
    if (groupOf(type) != kCreature) {
        if (cls == 1) return kPartFace | (type == 25 ? kPartPaleHair : 0);   // (partColors adds kPartDarkHair)
        if (cls == 6 || cls == 7) return kPartHand;
        if ((type == 34 || type == 67) && cls >= 10 && cls != kClsBelly) return kPartCloth | kPartEven;   // (Sophie's dark skirt over light stockings)
        return cls == 8 && type != 60 ? kPartChest : kPartCloth;   // (Dr. Curien's collar covers his neck; his coat is as pale as skin)
    }
    const auto one = [type](std::initializer_list<int> l) { return std::find(l.begin(), l.end(), type) != l.end(); };
    const int red = one({47, 84, 32}) ? kPartRedSkin : 0;   // (skinless: red is their skin, not gore)
    if (cls == 1)
        return kPartFace | kPartCreature | red | (type == 24 ? kPartRedHair : 0) | (one({3, 84, 83, 52, 32}) ? kPartBald : 0);
    if (cls == 6 || cls == 7 || cls == 16)
        return kPartHand | kPartCreature | red | (one({29, 32, 84}) || (type == 30 && cls != 7) ? kPartArmed : 0);   // (the axes, the saw, the barrel, the torch: in the hand's own model; Samson's other hand is empty)
    if (slotOfClass(cls) == kSlotTop || cls == kClsBelly) {
        if (type == 28 || type == 29) return (cls == 8 ? kPartColdChest : kPartCloth) | kPartCreature;
        if (type == 30 && (cls == 8 || cls == kClsBelly)) return kPartCloth | kPartCreature | kPartEven;   // (his overalls; kPartEven: blood on them)
        if (type == 30) return kPartHand | kPartCreature;   // (samcolor: his bare arms: skin, whatever color his overalls are)
        return kPartBare | kPartCreature | red;
    }
    return (one({24, 3}) ? kPartBare : kPartCloth) | kPartCreature | red | (type == 83 && cls == 9 ? kPartEven : 0);   // (Taalu's open waist)
}

void partColors(int type, int cls, bool pc, DrawItem& d)
{
    const int kind = partKind(type, cls), tint = cls == kClsBelly ? int(kTintTop) : tintOfPart(groupOf(type), cls);
    const auto& table = pc ? kPc : kArcade;
    const auto it = table.find(type);
    auto typical = [&](int k) { return it == table.end() ? 0.0f : it->second.med[k] / 255.0f; };
    auto of = [](int t) { return t == kTintSkin ? 0 : t == kTintHair ? 1 : t == kTintTop ? 2 : 3; };
    d.charKind = uint8_t(pc && type == 84 && (kind & 7) == kPartHand ? kind & ~kPartArmed : kind);   // (the PC's Burner has no torch)
    // (a zombie's bare arms and chest: their own brightness, its hands' too: often much darker than its face)
    const bool bare = (kind & 7) == kPartBare || ((kind & kPartCreature) && (kind & 7) == kPartHand && (type == 30 || partKind(type, 8) % 8 == kPartBare));
    const bool skirt = !(kind & kPartCreature) && (kind & 7) == kPartCloth && (kind & kPartEven);
    d.charRefBlood = (it == table.end() ? 60.0f : it->second.wound) / 255.0f;
    if (type == kMagicianType) {   // (partTints: the head's face and horns, else the flesh and the armor)
        d.charRefSkin = typical(cls == 1 ? 0 : 3), d.charRefOther = typical(cls == 1 ? 1 : 2);
        d.charKind = uint8_t(partKind(type, cls) | (cls == 1 ? kPartHead : 0));
        return;
    }
    d.charRefSkin = typical(skirt ? 4 : (kind & 7) == kPartHand && typical(5) > 0 ? ((kind & kPartCreature) && ((partKind(type, 3) & 7) == kPartBare || type == 30) ? 2 : 5) : of(bare ? tint : int(kTintSkin))), d.charRefOther = typical(of(tint));
    for (const PartTone& p : pc ? kPcParts : kArcadeParts)
        if (p.type == type && p.cls == cls) {
            d.charRefOther = p.med / 255.0f;
            if (bare && (kind & 7) == kPartBare) d.charRefSkin = d.charRefOther;
        }
    if (cls == 9 && d.charThird != -1) {   // (hemColor: the trousers' own tone)
        d.charRefThird = typical(3);
        for (const PartTone& p : pc ? kPcParts : kArcadeParts)
            if (p.type == type && p.cls == 10) d.charRefThird = p.med / 255.0f;
    }
    // Sophie's red shoes are her skirt's (user 2027-01-01: "sophie shoes doesnt change color with her bottoms color")
    const bool redShoes = (type == 34 || type == 67) && cls >= 14 && cls <= 15;
    if (redShoes) d.charRefSkin = typical(4) > 0 ? kSophieShoes[pc] / 255.0f : 0.0f;
    // shoes never take the Bottom color (bare legs' feet are those legs': Kageo, Ebitan)
    if (!redShoes && cls >= 14 && cls <= 15 && tint == kTintBottom && (kind & 7) != kPartBare) d.charMode &= uint8_t(~2);
    // Sophie's shins are stockings only, her skirt ends above them (their red shadows took the Bottom color: slivers)
    if ((type == 34 || type == 67) && cls >= 12 && cls <= 13 && tint == kTintBottom) d.charMode &= uint8_t(~2);
    if (!(kind & kPartCreature) && cls == 1 && typical(1) > 0 && typical(1) < (pc ? 0.25f : 0.125f)) d.charKind |= kPartDarkHair;
}

}   // namespace hotd::game::charmaker
