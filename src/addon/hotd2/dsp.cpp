// HOTD2 add-on: the AICA DSP (dsp.h). All signals are 24-bit two's complement, products 12-bit fractions.
#include "addon/hotd2/dsp.h"

#include <algorithm>

namespace hotd::hotd2 {

namespace {

// the driver's ring buffer: 32 K words (its register 0x2804 = 0x43E0)
constexpr uint32_t kRingWords = 0x8000;

int32_t wrap(int64_t v, int bits)
{
    const uint32_t m = 1u << (bits - 1);
    return int32_t(((uint32_t(v) & (m * 2 - 1)) ^ m) - m);
}

// the ring buffer's 16-bit float: sign, 4-bit exponent, 11-bit mantissa
uint16_t pack(int32_t v)
{
    const uint32_t u = uint32_t(v) & 0xFFFFFF, sign = u >> 23;
    uint32_t t = (u ^ (u << 1)) & 0xFFFFFF;
    int e = 0;
    for (; e < 12 && !(t & 0x800000); ++e) t <<= 1;
    const uint32_t m = e < 12 ? (u << e) & 0x3FFFFF : u << 11;
    return uint16_t(((m >> 11) & 0x7FF) | sign << 15 | uint32_t(e) << 11);
}

int32_t unpack(uint16_t w)
{
    const uint32_t sign = w >> 15;
    uint32_t e = (w >> 11) & 15;
    uint32_t u = uint32_t(w & 0x7FF) << 11;
    if (e > 11)
        e = 11, u |= sign << 22;
    else
        u |= (sign ^ 1) << 22;
    u |= sign << 23;
    return wrap(u, 24) >> e;
}

} // namespace

bool Dsp::load(const uint8_t* b, size_t size)
{
    *this = Dsp{};
    if (size < 0xC24) return false;
    auto u16 = [&](size_t at) { return uint16_t(b[at] | b[at + 1] << 8); };
    for (int i = 0; i < kOutputs; ++i) levels_[size_t(i)] = u16(2 * size_t(i));
    // the chip's registers are 16 bits wide on a 4-byte pitch
    for (int i = 0; i < 128; ++i) coef_[size_t(i)] = int16_t(u16(0x24 + 4 * size_t(i)));
    for (int i = 0; i < 64; ++i) address_[size_t(i)] = u16(0x224 + 4 * size_t(i));
    for (int i = 0; i < kSteps; ++i)
        for (int k = 0; k < 4; ++k) program_[size_t(i)].w[k] = u16(0x424 + 16 * size_t(i) + 4 * size_t(k));
    ring_.assign(kRingWords, pack(0));   // (silence in its float format: a word of 0 is a large value, a loud thump at the song's start)
    active_ = true;
    return true;
}

void Dsp::run(const std::array<int32_t, kInputs>& in, std::array<int32_t, kOutputs>& out)
{
    out.fill(0);
    if (!active_) return;
    for (int s = 0; s < kSteps; ++s) {
        const uint16_t* w = program_[size_t(s)].w;
        const int tra = w[0] >> 9, twa = (w[0] >> 1) & 127, ira = (w[1] >> 7) & 63, iwa = (w[1] >> 1) & 31;
        const bool twt = w[0] & 0x100, xsel = w[1] & 0x8000, iwt = w[1] & 0x40;
        const int ysel = (w[1] >> 13) & 3;
        const bool table = w[2] & 0x8000, mwt = w[2] & 0x4000, mrd = w[2] & 0x2000, ewt = w[2] & 0x1000,
                   adrl = w[2] & 0x80, frcl = w[2] & 0x40, yrl = w[2] & 8, negb = w[2] & 4, zero = w[2] & 2, bsel = w[2] & 1;
        const int ewa = (w[2] >> 8) & 15, shift = (w[2] >> 4) & 3;
        const bool nofl = w[3] & 0x8000, adreb = w[3] & 0x100, nxadr = w[3] & 0x80;
        const int masa = (w[3] >> 9) & 63;

        if (iwt) mems_[size_t(iwa)] = memValue_;
        int32_t input = 0;
        if (ira < 32)
            input = mems_[size_t(ira)];
        else if (ira < 48)
            input = wrap(int64_t(in[size_t(ira - 32)]) * 16, 24);

        const int32_t temp = temp_[(uint32_t(tra) + count_) & 127];
        int32_t b = 0;
        if (!zero) {
            b = bsel ? acc_ : temp;
            if (negb) b = -b;
        }
        const int32_t x = xsel ? input : temp;
        int32_t y = 0;
        if (ysel == 0)
            y = frac_;
        else if (ysel == 1)
            y = coef_[size_t(s)] >> 3;
        else if (ysel == 2)
            y = (yReg_ >> 11) & 0x1FFF;
        else
            y = (yReg_ >> 4) & 0x0FFF;
        if (yrl) yReg_ = input;

        const int64_t scaled = int64_t(acc_) * (shift == 1 || shift == 2 ? 2 : 1);
        const int32_t shifted = shift < 2 ? int32_t(std::clamp<int64_t>(scaled, -0x800000, 0x7FFFFF)) : wrap(scaled, 24);
        acc_ = int32_t(((int64_t(x) * wrap(y, 13)) >> 12) + b);
        if (twt) temp_[(uint32_t(twa) + count_) & 127] = shifted;
        if (frcl) frac_ = shift == 3 ? shifted & 0xFFF : (shifted >> 11) & 0x1FFF;
        if (mrd || mwt) {
            uint32_t at = address_[size_t(masa)];
            if (!table) at += count_;
            if (adreb) at += uint32_t(adrs_) & 0xFFF;
            if (nxadr) ++at;
            at &= kRingWords - 1;
            if (mrd) memValue_ = nofl ? int32_t(int16_t(ring_[at])) * 256 : unpack(ring_[at]);
            if (mwt) ring_[at] = nofl ? uint16_t(shifted >> 8) : pack(shifted);
        }
        if (adrl) adrs_ = shift == 3 ? (shifted >> 12) & 0xFFF : input >> 16;
        if (ewt) out[size_t(ewa)] += shifted >> 8;
    }
    --count_;
}

} // namespace hotd::hotd2
