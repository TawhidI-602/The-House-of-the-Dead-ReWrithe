// HOTD2 add-on: the sound chip's effect processor (AICA DSP), for the arcade music's reverb. 128 steps a sample, from
// the published description of the chip's program word, ring buffer and float format. The programs are read from the
// player's own banks; none is stored here.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace hotd::hotd2 {

class Dsp {
public:
    static constexpr int kSteps = 128, kInputs = 16, kOutputs = 16;
    // `block`: one effect program of a bank (0xC24 bytes: 16 output levels, then coefficients, addresses and steps)
    bool load(const uint8_t* block, size_t size);
    bool active() const { return active_; }
    // EFSDL (bits 8..11) and EFPAN (bits 0..4) of output n
    uint16_t outputLevel(int n) const { return levels_[size_t(n)]; }
    // one sample: `in` holds the voices' sends (20 bits: the 16-bit scale times 16), `out` gets the 16 effect outputs (16-bit scale)
    void run(const std::array<int32_t, kInputs>& in, std::array<int32_t, kOutputs>& out);

private:
    struct Step {
        uint16_t w[4];
    };
    bool active_ = false;
    std::array<uint16_t, kOutputs> levels_{};
    std::array<int16_t, 128> coef_{};
    std::array<uint16_t, 64> address_{};
    std::array<Step, kSteps> program_{};
    std::array<int32_t, 128> temp_{};
    std::array<int32_t, 32> mems_{};
    std::vector<uint16_t> ring_;
    uint32_t count_ = 0;
    int32_t acc_ = 0, memValue_ = 0, frac_ = 0, yReg_ = 0, adrs_ = 0;
};

} // namespace hotd::hotd2
