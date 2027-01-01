// HOTD2 add-on: the arcade music (music.h). Offsets named "driver 0x...." are addresses in AICADRV.BIN.
#include "addon/hotd2/music.h"

#include "addon/hotd2/dtpk.h"

#include "addon/hotd2/dsp.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

namespace hotd::hotd2 {

namespace {

constexpr int kVoices = 64;
// One gain for every song, NOT from the driver: the chip's own levels leave the music about 5 dB under the PC version's
// recordings of the same songs (which are mastered to full scale one by one). Peaks that would pass full scale after it
// are held by a limiter, so nothing clips.
constexpr double kGain = 1.6, kCeiling = 32700.0;
constexpr size_t kBlock = 64;   // the limiter's step, in frames (1.5 ms; it also looks one step ahead)
constexpr uint32_t kMaxTicks = 20u * 60 * 1000;   // 20 minutes: more is a broken sequence
constexpr size_t kPanTable = 0x2218, kVolumeTable = 0x5144, kPitchTable = 0x5248, kPitchEnd = 0x5848;

// the fixed gain and the limiter: a block's gain holds its own peak and the next one's, and comes back over ~100 ms
void finish(const std::vector<float>& in, Song& out)
{
    const size_t n = in.size(), block = 2 * kBlock;
    std::vector<double> need((n + block - 1) / block, 1.0);
    for (size_t i = 0; i < n; ++i) {
        const double v = std::abs(double(in[i])) * kGain;
        out.peak = std::max(out.peak, v);
        if (v > kCeiling) need[i / block] = std::min(need[i / block], kCeiling / v);
    }
    out.pcm.resize(n);
    double g = 1.0, last = 1.0;
    for (size_t b = 0; b < need.size(); ++b) {
        const double next = b + 1 < need.size() ? need[b + 1] : 1.0;
        g = std::min({need[b], next, g + (1.0 - g) * 0.015});
        const size_t end = std::min(n, (b + 1) * block);
        for (size_t i = b * block; i < end; ++i) {
            // down ramps end before the loud block starts; inside a block never above what it needs
            const double at = double((i - b * block) / 2 + 1) / kBlock;
            const double now = std::min(need[b], last + (g - last) * at);
            out.pcm[i] = int16_t(std::lround(std::clamp(in[i] * kGain * now, -kCeiling, kCeiling)));
            if (now < 0.999) ++out.limited;
        }
        last = g;
    }
}

// bounded little-endian reads: outside the file everything is 0
struct View {
    const std::vector<uint8_t>& d;
    uint8_t u8(size_t at) const { return at < d.size() ? d[at] : 0; }
    uint16_t u16(size_t at) const { return uint16_t(u8(at) | u8(at + 1) << 8); }
    uint32_t u32(size_t at) const { return uint32_t(u16(at)) | uint32_t(u16(at + 2)) << 16; }
};

// the bank's sections (header offsets 0x20..0x3C)
enum Section { kSetups = 0, kPrograms = 1, kSequences = 3, kCommon = 4, kEffects = 6, kSamples = 7 };
size_t section(const View& b, int n) { return b.u32(0x20 + 4 * size_t(n)); }

bool isBank(const std::vector<uint8_t>& d) { return d.size() > 0x60 && std::equal(d.begin(), d.begin() + 4, "DTPK"); }

// the offset of a request's sequence list, or 0
size_t requestList(const View& b, int request)
{
    const size_t q = section(b, kSequences);
    if (!q || request < 0 || request > b.u8(q)) return 0;
    return q + (b.u32(q + 4 + 4 * size_t(request)) & 0xFFFF);
}

} // namespace

int requestCount(const std::vector<uint8_t>& bank)
{
    const View b{bank};
    return isBank(bank) && section(b, kSequences) ? b.u8(section(b, kSequences)) + 1 : 0;
}

int sequenceCount(const std::vector<uint8_t>& bank, int request)
{
    const View b{bank};
    const size_t list = isBank(bank) ? requestList(b, request) : 0;
    return list ? b.u8(list) + 1 : 0;
}

bool readSequence(const std::vector<uint8_t>& bank, int request, int index, Sequence& out, std::string& err)
{
    out = {};
    if (index < 0 || index >= sequenceCount(bank, request)) {
        err = "no such sequence";
        return false;
    }
    const View b{bank};
    const size_t base = section(b, kSequences) + b.u32(requestList(b, request) + 4 + 4 * size_t(index));
    // flags bit 7: the events follow. Else a list of words: segment offsets, commands, a jump back into the list.
    bool last = (b.u8(base) & 0x80) != 0;
    size_t p = last ? base + 1 : 0, list = base + 4;
    std::map<size_t, std::pair<uint32_t, size_t>> seen;   // list position -> (tick, event)
    uint32_t tick = 0;
    uint8_t running = 0;
    for (;;) {
        if (!p) {
            if (last) break;
            seen.emplace(list, std::make_pair(tick, out.events.size()));
            if (list + 4 > bank.size() || seen.size() > 4096) break;
            const uint32_t w = b.u32(list), kind = w >> 24, v = w & 0xFFFFFF;
            list += 4;
            if (kind == 0x80) {
                out.events.push_back({tick, uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v)});
                if (out.events.size() > 200000) break;
                continue;
            }
            if (kind == 0x90) {
                const auto hit = seen.find(base + v);
                if (hit != seen.end()) {
                    out.loops = true;
                    out.loopTick = hit->second.first;
                    out.loopEvent = hit->second.second;
                    break;
                }
                list = base + v;
                continue;
            }
            if (!v) break;
            p = base + v;
            last = kind != 0;
            continue;
        }
        if (p >= bank.size()) {
            err = "the sequence runs past the end of the bank";
            return false;
        }
        const uint8_t first = b.u8(p);
        if (first == 0xFF) {
            p = 0;
            continue;
        }
        if (first & 0x80) running = first, ++p;
        SeqEvent e{tick, running, 0, 0};
        const int kind = (running >> 4) & 7;
        uint8_t end = b.u8(p++);   // the last data byte: its top bit says that no time follows
        const uint8_t d1 = end & 0x7F;
        switch (kind) {
        case 1: case 2: case 3: case 7:
            end = b.u8(p++);
            e.data1 = d1, e.data2 = end & 0x7F;
            break;
        case 6: e.data2 = d1; break;
        case 5: {   // a note on with a 3-byte form
            const uint8_t v = b.u8(p++);
            end = b.u8(p++);
            e.status = uint8_t(running & ~0x40);
            e.data1 = d1, e.data2 = uint8_t(v | (end & 0x7F) >> 4);
            break;
        }
        default: e.data1 = d1; break;
        }
        out.events.push_back(e);
        if (!(end & 0x80)) {
            uint32_t dt = b.u8(p++);
            if (dt & 0x80) dt = (dt & 0x7F) << 7 | b.u8(p++);
            tick += dt;
        }
        if (tick > kMaxTicks || out.events.size() > 200000) {
            err = "the sequence is too long";
            return false;
        }
    }
    out.ticks = tick;
    if (out.loops && out.ticks <= out.loopTick) out.loops = false;
    return true;
}

uint16_t pitchRegister(const std::vector<uint8_t>& driver, int pitch)
{
    // driver 0x2238: octaves of 0xC00, then a table by half the rest (an ARM7 load of an odd address rotates the word)
    const View d{driver};
    int octave = 0, rest = pitch;
    size_t at;
    if (pitch >= 0) {
        octave = pitch / 0xC00;
        at = kPitchTable + size_t((pitch % 0xC00) >> 1);
    } else {
        octave = -1;
        while (rest <= -0xC00) {
            const bool more = rest < -0xC00;
            rest += 0xC00, --octave;
            if (!more) break;
        }
        at = size_t(ptrdiff_t(kPitchEnd) + (rest >> 1));
    }
    const uint32_t w = d.u32(at & ~size_t(3));
    const unsigned turn = 8 * unsigned(at & 3);
    const uint32_t v = turn ? w >> turn | w << (32 - turn) : w;
    return uint16_t((v & 0xFFFF) + (uint32_t(octave & 0xF) << 11));
}

namespace {

// ---------------------------------------------------------------- the chip
// envelope times in ms from silent to full (attack) and back (decay, release), by effective rate 0..63 (AICA manual)
constexpr double kAttackMs[64] = {
    100000, 100000, 8100, 6900, 6000, 4800, 4000, 3400, 3000, 2400, 2000, 1700, 1500, 1200, 1000, 860, 760, 600, 500, 430,
    380, 300, 250, 220, 190, 150, 130, 110, 95, 76, 63, 55, 47, 38, 31, 27, 24, 19, 15, 13, 12, 9.4, 7.9, 6.8, 6, 4.7,
    3.8, 3.4, 3, 2.4, 2, 1.8, 1.6, 1.3, 1.1, 0.93, 0.85, 0.65, 0.53, 0.44, 0.40, 0.35, 0, 0};
constexpr double kDecayMs[64] = {
    100000, 100000, 118200, 101300, 88600, 70900, 59100, 50700, 44300, 35500, 29600, 25300, 22200, 17700, 14800, 12700,
    11100, 8900, 7400, 6300, 5500, 4400, 3700, 3200, 2800, 2200, 1800, 1600, 1400, 1100, 920, 790, 690, 550, 460, 390, 340,
    270, 230, 200, 170, 140, 110, 98, 85, 68, 57, 49, 43, 34, 28, 25, 22, 18, 14, 12, 11, 8.5, 7.1, 6.1, 5.4, 4.3, 3.6, 3.1};
constexpr double kLfoHz[32] = {0.17, 0.19, 0.23, 0.27, 0.34, 0.39, 0.45, 0.55, 0.68, 0.78, 0.92, 1.10, 1.39, 1.60, 1.87,
                               2.27, 2.87, 3.31, 3.92, 4.79, 6.15, 7.18, 8.60, 10.8, 14.4, 17.2, 21.5, 28.7, 43.1, 57.4,
                               86.1, 172.3};
constexpr double kVibratoCents[8] = {0, 3.378, 5.065, 6.750, 10.114, 20.170, 40.180, 79.307};

constexpr double kFloorDb = 96.0;
double gain(double db) { return db >= kFloorDb ? 0.0 : std::pow(10.0, -db / 20.0); }

struct Wave {
    std::vector<int16_t> pcm;
    size_t loopStart = 0;
    bool loop = false;
};

// ---------------------------------------------------------------- the driver
struct Part {   // the driver's channel state (0x6800 + 32 * part)
    int channel = 0, bank = 0, program = 0;
    int send = 0, level = 0, volume = 127, pan = 0;   // ch[8..0xB]: DSP send, DISDL, volume, DIPAN
    int coarse = 0, fine = 0, mod = 0, bend = 0x40;
    size_t record = 0, prog = 0;
    bool common = false;
};

struct Voice {
    bool on = false, released = false, oneShot = false;
    int part = 0, channel = 0, note = 0, velocity = 0, group = 0;
    size_t layer = 0, tone = 0;
    const Wave* wave = nullptr;
    double pos = 0, lfo = 0;
    int stage = 0;        // 0 attack, 1 first decay, 2 second decay, 3 release
    double env = 1023;    // attenuation, 0.09375 dB a step
    int tl = 255, pan = 0, level = 0, lfoReg = 0, send = 0;   // send: ISEL (bits 0..3), IMXL (4..7)
    uint16_t pitch = 0;
    uint32_t age = 0;
};

class Player {
public:
    Player(const std::vector<uint8_t>& bank, const std::vector<uint8_t>& driver) : b_{bank}, d_{driver}, driver_(driver) {}

    void setup(int n)   // driver command 0x19: the parts of setup n
    {
        parts_.clear();
        const size_t s = section(b_, kSetups);
        if (!s || n < 0 || n > b_.u8(s)) return;
        const size_t off = b_.u16(s + 4 + 2 * size_t(n));
        if (!off) return;
        const size_t at = s + off;
        // the setup's effect program (byte 4; 0xFF: none)
        const size_t fx = section(b_, kEffects);
        const int program = b_.u8(at + 4);
        const size_t block = fx + 4 + 0xC24 * size_t(program);
        if (fx && program <= int(b_.u32(fx)) && block + 0xC24 <= b_.d.size()) dsp_.load(&b_.d[block], 0xC24);
        playerVolume_ = std::clamp(int(b_.u8(at + 1)), 0, 127);
        // two lists of parts: the setup's own (the music) and the bank's common one (speech-like jingles)
        parts(s + b_.u16(s + 2));
        parts(at);
    }

    void parts(size_t at)
    {
        if (b_.u8(at) == 0xFF) return;
        for (int i = 0; i <= b_.u8(at); ++i) {
            const size_t r = at + 8 + 0x20 * size_t(i);
            Part p;
            p.record = r;
            p.channel = b_.u8(r + 1) & 15;
            p.bank = b_.u8(r + 2), p.program = b_.u8(r + 3);
            p.send = b_.u8(r + 8), p.level = b_.u8(r + 9), p.volume = b_.u8(r + 10), p.pan = b_.u8(r + 11);
            p.coarse = b_.u8(r + 12), p.fine = b_.u8(r + 13);
            // flags bit 1: the bank's single program of section 4. Bit 0: the game sets that volume; taken as full
            const uint8_t flags = b_.u8(r);
            if (!(flags & 0x80)) continue;
            p.common = (flags & 1) != 0;
            p.prog = flags & 2 ? section(b_, kCommon) : programAt(p.bank, p.program);
            parts_.push_back(p);
        }
    }

    void event(const SeqEvent& e)
    {
        const int kind = e.status >> 4, channel = e.status & 15;
        if (kind == 0x9 && e.data2) {
            noteOn(channel, e.data1, e.data2);
        } else if (kind == 0x8 || kind == 0x9) {
            for (Voice& v : voices_)
                if (v.on && !v.released && !v.oneShot && v.channel == channel && v.note == e.data1) release(v);
        } else if (kind == 0xA) {
            if (e.data1 == 0x19) kill(), setup(e.data2);
            if (e.data1 == 0x00 && (e.data2 & 0x3F) == 0x12) kill();
        } else if (kind == 0xB) {
            control(channel, e.data1, e.data2);
        } else if (kind == 0xE) {
            for (Part& p : parts_)
                if (p.channel == channel) p.bend = e.data2;
            for (Voice& v : voices_)
                if (v.on && v.channel == channel) v.pitch = pitchOf(v);
        }
    }

    void render(double& left, double& right)
    {
        std::array<double, Dsp::kInputs> mix{};
        for (Voice& v : voices_) {
            if (!v.on) continue;
            const Wave& w = *v.wave;
            const size_t i = size_t(v.pos);
            const double f = v.pos - double(i);
            const size_t next = i + 1 < w.pcm.size() ? i + 1 : (w.loop ? w.loopStart : i);
            const double s = w.pcm[i] * (1 - f) + w.pcm[next] * f;
            envelope(v);
            const double db = v.tl * 0.375 + v.env * 0.09375 + (15 - v.level) * 3.0;
            const double g = v.level ? gain(db) : 0.0;
            const int off = v.pan & 15;
            const double other = off == 15 ? 0.0 : gain(off * 3.0);
            left += s * g * (v.pan & 0x10 ? 1.0 : other);
            right += s * g * (v.pan & 0x10 ? other : 1.0);
            if (const int imxl = v.send >> 4)
                mix[size_t(v.send & 15)] += s * gain(v.tl * 0.375 + v.env * 0.09375 + (15 - imxl) * 3.0);
            // step: (1024 + FNS) / 1024 shifted by the signed octave
            const int oct = ((v.pitch >> 11) & 15) - ((v.pitch & 0x4000) ? 16 : 0);
            double step = std::ldexp((1024 + (v.pitch & 1023)) / 1024.0, oct);
            const int depth = (v.lfoReg >> 5) & 7;
            if (depth) {
                v.lfo += kLfoHz[(v.lfoReg >> 10) & 31] / kMusicRate;
                v.lfo -= std::floor(v.lfo);
                const double tri = v.lfo < 0.25 ? 4 * v.lfo : v.lfo < 0.75 ? 2 - 4 * v.lfo : 4 * v.lfo - 4;
                step *= std::pow(2.0, tri * kVibratoCents[depth] / 1200.0);
            }
            v.pos += step;
            if (v.pos >= double(w.pcm.size())) {
                if (w.loop)
                    v.pos = double(w.loopStart) + std::fmod(v.pos - double(w.loopStart), double(w.pcm.size() - w.loopStart));
                else
                    v.on = false;
            }
        }
        if (!dsp_.active()) return;
        std::array<int32_t, Dsp::kInputs> in{};
        std::array<int32_t, Dsp::kOutputs> out{};
        for (size_t i = 0; i < in.size(); ++i) in[i] = int32_t(std::clamp(mix[i] * 16.0, -524288.0, 524287.0));
        dsp_.run(in, out);
        for (int i = 0; i < Dsp::kOutputs; ++i) {
            const int reg = dsp_.outputLevel(i), sdl = (reg >> 8) & 15, pan = reg & 31;
            if (!sdl) continue;
            const double s = std::clamp(out[size_t(i)], -32768, 32767) * gain((15 - sdl) * 3.0);
            const double other = (pan & 15) == 15 ? 0.0 : gain((pan & 15) * 3.0);
            left += s * (pan & 0x10 ? 1.0 : other);
            right += s * (pan & 0x10 ? other : 1.0);
        }
    }

    int notes = 0, stolen = 0, dspSends = 0;

private:
    size_t programAt(int bank, int program) const
    {
        const size_t s = section(b_, kPrograms);
        if (!s || bank > b_.u8(s)) return 0;
        const size_t at = s + b_.u16(s + 2 + 2 * size_t(bank));
        if (program > b_.u8(at)) return 0;
        return at + b_.u16(at + 2 + 2 * size_t(program));
    }

    // the driver's level table (0x5144): what a 7-bit value attenuates to
    int level(int v) const { return d_.u8(kVolumeTable + size_t(v & 0x7F)); }
    int dipan(int v) const { return d_.u8(kPanTable + size_t((v & 0x7F) >> 2)); }

    int totalLevel(const Voice& v) const
    {
        const Part& p = parts_[size_t(v.part)];
        if (b_.u8(0x1F) == 1) {   // bank volume mode 1 (driver 0x2A68): the table for every factor
            int x = level(v.velocity) * level(b_.u8(v.tone + 8) >> 1) >> 8;
            x = x * level(p.volume) >> 8;
            x = x * level(p.common ? 127 : playerVolume_) >> 8;
            x = x * level(127) >> 8;
            return x ^ 0xFF;
        }
        auto scale = [](int x, int by) {
            x *= 2 * by;
            return (x >> 8) + ((x >> 8) ? 1 : 0);
        };
        int x = scale(scale(scale(scale(v.velocity, b_.u8(v.tone + 8) >> 1), p.volume), p.common ? 127 : playerVolume_), 127);
        return x ? (x ^ 0xFF) >> 1 : 0xFF;
    }

    uint16_t pitchOf(const Voice& v) const
    {
        const Part& p = parts_[size_t(v.part)];
        auto signed7 = [](int x) { return ((x & 0x7F) ^ 0x40) - 0x40; };
        const int key = b_.u8(p.prog) == 0 ? v.note - 0x3C : 0;
        int pitch = key * 256 + signed7(p.coarse) * 256 + int8_t(b_.u8(v.tone + 10)) * 256 + signed7(p.fine) * 4 +
                    int8_t(b_.u8(v.tone + 11)) * 4;
        const int bend = p.bend - 0x40;
        const int range = b_.u8(v.layer + (bend >= 0 ? 0x21 : 0x22));
        pitch += bend * (range * 256) >> 6;
        return pitchRegister(driver_, pitch);
    }

    void release(Voice& v) { v.released = true, v.stage = 3; }
    void kill()
    {
        for (Voice& v : voices_) v.on = false;
    }

    void control(int channel, int number, int value)
    {
        for (Part& p : parts_) {
            if (p.channel != channel) continue;
            if (number == 1) p.mod = value;
            if (number == 7) p.volume = value;
            if (number == 10) p.pan = dipan(value);
        }
        for (Voice& v : voices_) {
            if (!v.on || v.channel != channel) continue;
            if (number == 1) v.lfoReg = lfoOf(v);
            if (number == 7) v.tl = totalLevel(v);
            if (number == 10) v.pan = parts_[size_t(v.part)].pan;
        }
    }

    // the tone's LFO register, with the mod wheel deepening the vibrato (driver 0x3684, 0x216C)
    int lfoOf(const Voice& v) const
    {
        int reg = b_.u16(v.tone + 0x30);
        const Part& p = parts_[size_t(v.part)];
        if ((b_.u8(v.layer + 0x10) & 0x1F) == 15) {
            const int depth = std::max((reg >> 5) & 7, std::min(7, (p.mod * 7 >> 7) * b_.u8(v.layer + 0x11) >> 7));
            reg = (reg & ~0xE0) | depth << 5;
        }
        return reg;
    }

    const Wave* waveOf(int sample)
    {
        const auto have = waves_.find(sample);
        if (have != waves_.end()) return &have->second;
        const size_t t = section(b_, kSamples);
        if (!t || sample < 0x100 || uint32_t(sample - 0x100) > b_.u32(t)) return nullptr;   // (below 0x100: driver waves)
        const size_t e = t + 4 + 16 * size_t(sample - 0x100);
        const uint32_t word = b_.u32(e), flags = word >> 23;
        const size_t at = word & 0x7FFFFF, end = b_.u16(e + 6), bytes = b_.u32(e + 12);
        const int codec = int(flags & 3);
        const size_t held = codec == 0 ? bytes / 2 : codec == 1 ? bytes : bytes * 2;
        const size_t n = end && end <= held ? end : std::min<size_t>(held, 0x10000);
        if (!n || at + bytes > b_.d.size()) return nullptr;
        Wave w;
        w.pcm = decodeSamples(b_.d.data() + at, b_.d.size() - at, codec, n);
        w.loop = (flags & 4) != 0 && b_.u16(e + 4) < n;
        w.loopStart = w.loop ? b_.u16(e + 4) : 0;
        return &waves_.emplace(sample, std::move(w)).first->second;
    }

    void noteOn(int channel, int note, int velocity)
    {
        for (size_t pi = 0; pi < parts_.size(); ++pi) {
            const Part& p = parts_[pi];
            if (p.channel != channel || !p.prog) continue;
            // the part's own key and velocity window
            if (note < b_.u8(p.record + 4) || note > b_.u8(p.record + 5) || velocity < b_.u8(p.record + 6) ||
                velocity > b_.u8(p.record + 7))
                continue;
            const int type = b_.u8(p.prog);
            for (int l = 0; l < 4; ++l) {
                const size_t off = b_.u16(p.prog + 8 + 2 * size_t(l));
                if (!off) continue;
                const size_t layer = p.prog + off, tones = layer + 0x40;
                size_t tone = 0;
                if (type == 2) {   // a drum map: a tone for every key
                    const int k = (p.bank & 0x0F) << 7 | note;
                    if (k <= int(b_.u32(layer) & 0xFFFF)) tone = tones + 0x40 * size_t(k);
                } else if (type == 1) {   // key -> offset
                    const int lo = b_.u8(tones), hi = b_.u8(tones + 1);
                    if (note >= lo && note <= hi) {
                        const size_t o = b_.u16(tones + 2 + 2 * size_t(note - lo));
                        if (o) tone = layer + o;
                    }
                } else {   // splits by top key
                    if (velocity < b_.u8(layer + 2) || velocity > b_.u8(layer + 3)) continue;
                    for (int s = 0; s <= b_.u8(layer) && !tone; ++s)
                        if (note <= b_.u8(tones + 0x40 * size_t(s))) tone = tones + 0x40 * size_t(s);
                }
                if (!tone) continue;
                if (type != 0) {
                    if (velocity < b_.u8(tone + 0x20) || velocity > b_.u8(tone + 0x21)) continue;
                    exclusive(tone, channel, note);
                }
                start(int(pi), layer, tone, channel, note, velocity);
            }
        }
    }

    // driver 0x16E4: flags 0x80 ends the same key, 0x81 ends the channel's voices of the same group
    void exclusive(size_t tone, int channel, int note)
    {
        const int mode = b_.u8(tone + 0x22) & 0x83, group = b_.u8(tone + 0x23);
        if (mode != 0x80 && mode != 0x81) return;
        for (Voice& v : voices_)
            if (v.on && v.channel == channel && (b_.u8(v.tone + 0x22) & 0x83) == mode &&
                (mode == 0x80 ? v.note == note : v.group == group) && v.age != noteAge_)
                v.on = false;
    }

    void start(int part, size_t layer, size_t tone, int channel, int note, int velocity)
    {
        const Wave* wave = waveOf(b_.u16(tone + 2));
        if (!wave) return;
        Voice* v = nullptr;
        for (Voice& x : voices_)
            if (!x.on) {
                v = &x;
                break;
            }
        if (!v) {   // all busy: the oldest released one, else the oldest
            ++stolen;
            v = &*std::min_element(voices_.begin(), voices_.end(), [](const Voice& a, const Voice& c) {
                return std::make_pair(!a.released, a.age) < std::make_pair(!c.released, c.age);
            });
        }
        const Part& p = parts_[size_t(part)];
        *v = Voice{};
        v->on = true;
        v->part = part, v->channel = channel, v->note = note, v->velocity = velocity;
        v->layer = layer, v->tone = tone, v->wave = wave;
        v->group = b_.u8(tone + 0x23);
        v->oneShot = (b_.u8(tone + 1) & 0x80) != 0;
        v->age = ++noteAge_;
        v->tl = totalLevel(*v);
        v->pitch = pitchOf(*v);
        v->pan = b_.u8(tone + 6) & 0x80 ? p.pan : b_.u8(tone + 6) & 0x1F;
        v->level = (b_.u8(tone + 7) & 0x80 ? p.level : b_.u8(tone + 7)) & 0x0F;
        v->lfoReg = lfoOf(*v);
        v->send = b_.u8(tone + 0x1E) & 0x80 ? p.send : b_.u8(tone + 0x1F);
        if (v->send & 0xF0) ++dspSends;
        ++notes;
    }

    void envelope(Voice& v) const
    {
        const uint16_t a = b_.u16(v.tone + 0x0C), r = b_.u16(v.tone + 0x0E);
        const int krs = (r >> 10) & 15;
        const int oct = ((v.pitch >> 11) & 15) - ((v.pitch & 0x4000) ? 16 : 0);
        const int scale = krs == 15 ? 0 : (krs + oct) * 2 + ((v.pitch >> 9) & 1);
        auto rate = [&](int x) { return x ? std::clamp(x * 2 + scale, 0, 63) : 0; };
        auto step = [](double ms) { return ms > 0 ? 1023.0 / (ms * kMusicRate / 1000.0) : 1023.0; };
        if (v.stage == 0) {
            const int x = rate(a & 31);
            v.env -= x ? step(kAttackMs[x]) : 0;
            if (v.env <= 0) v.env = 0, v.stage = 1;
            return;
        }
        const int x = rate(v.stage == 1 ? (a >> 6) & 31 : v.stage == 2 ? (a >> 11) & 31 : r & 31);
        if (x) v.env += step(kDecayMs[x]);
        if (v.stage == 1 && v.env >= ((r >> 5) & 31) * 32) v.stage = 2;
        // the driver ends every voice that has passed its attack and fallen below 0x200 (48 dB; it polls the chip's
        // envelope monitor, limit 0x20 << 4)
        if (v.env > 0x200) v.on = false;
    }

    View b_, d_;
    Dsp dsp_;
    const std::vector<uint8_t>& driver_;
    std::vector<Part> parts_;
    std::array<Voice, kVoices> voices_{};
    std::map<int, Wave> waves_;
    int playerVolume_ = 127;
    uint32_t noteAge_ = 0;
};

} // namespace

bool renderSong(const std::vector<uint8_t>& bank, const std::vector<uint8_t>& driver, int request, int index, Song& out,
                std::string& err, const std::atomic<bool>* stop)
{
    out = {};
    Sequence seq;
    if (!readSequence(bank, request, index, seq, err)) return false;
    if (driver.size() < kPitchEnd + 4) {
        err = "the sound driver is too short";
        return false;
    }
    Player player(bank, driver);
    player.setup(0);
    // a looping song: the intro, one pass and a second one, so that the loop's end runs into its start with the tails
    const uint32_t pass = seq.loops ? seq.ticks - seq.loopTick : 0;
    const uint32_t end = seq.ticks + pass;
    std::vector<float> mixed;
    mixed.reserve(size_t(end) * kTickSamples * 2);
    size_t next = 0;
    uint32_t shift = 0;
    auto frame = [&] {
        double l = 0, r = 0;
        player.render(l, r);
        mixed.push_back(float(l));
        mixed.push_back(float(r));
    };
    for (uint32_t t = 0; t < end; ++t) {
        if (stop && *stop) {
            err = "stopped";
            return false;
        }
        for (;;) {
            if (next == seq.events.size() && seq.loops && !shift) next = seq.loopEvent, shift = pass;
            if (next == seq.events.size() || seq.events[next].tick + shift > t) break;
            player.event(seq.events[next++]);
        }
        for (int i = 0; i < kTickSamples; ++i) frame();
    }
    out.loops = seq.loops;
    if (seq.loops) {
        out.loopStart = size_t(seq.ticks) * kTickSamples;
        out.loopEnd = size_t(end) * kTickSamples;
    } else {
        while (next < seq.events.size()) player.event(seq.events[next++]);
        // the last notes' releases, at most 8 s
        for (int i = 0; i < 8 * kMusicRate; ++i) {
            frame();
            if ((i & 1023) == 1023 &&
                std::all_of(mixed.end() - 2048, mixed.end(), [](float s) { return std::abs(s) < 3.f; }))
                break;
        }
    }
    finish(mixed, out);
    out.notes = player.notes, out.stolen = player.stolen, out.dspSends = player.dspSends;
    return true;
}

} // namespace hotd::hotd2
