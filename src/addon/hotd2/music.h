// HOTD2 add-on: the arcade music. A DTPK bank (HOD2DAT_*.bin) holds sequences, the instrument setup and the samples;
// the cartridge's sound driver (AICADRV.BIN) holds the volume, pan and pitch rules and their tables. This is our own
// player: the rules were read from the driver's code, the tables are read from the player's own copy of it, and the
// sound chip's behavior (ADPCM, envelope, level, pan, LFO) follows the published AICA register descriptions.
#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace hotd::hotd2 {

inline constexpr int kMusicRate = 44100;
inline constexpr int kTickSamples = 44;   // the driver's sequencer tick: AICA timer B reloaded with 0xD4

// one sequence event: status is the MIDI-like byte (0x8n note off, 0x9n note on, 0xAn driver command, 0xBn control,
// 0xEn pitch bend)
struct SeqEvent {
    uint32_t tick = 0;
    uint8_t status = 0, data1 = 0, data2 = 0;
};

struct Sequence {
    std::vector<SeqEvent> events;   // the intro and one pass of the loop
    uint32_t ticks = 0;             // where the song ends, or jumps back
    bool loops = false;
    uint32_t loopTick = 0;          // where the jump lands
    size_t loopEvent = 0;           // the first event of the loop
};

// How many request codes a bank has, and how many sequences one of them has.
int requestCount(const std::vector<uint8_t>& bank);
int sequenceCount(const std::vector<uint8_t>& bank, int request);
bool readSequence(const std::vector<uint8_t>& bank, int request, int index, Sequence& out, std::string& err);

struct Song {
    std::vector<int16_t> pcm;       // 44.1 kHz stereo, interleaved
    bool loops = false;
    size_t loopStart = 0, loopEnd = 0;   // frames; playing [loopStart, loopEnd) again and again continues the song
    int notes = 0;                  // notes started
    int stolen = 0;                 // voices taken over because all 64 were busy
    int dspSends = 0;               // notes that also feed the chip's effect processor
    double peak = 0;                // the loudest sample after the gain, before the limiter (32767 is full)
    size_t limited = 0;             // samples the limiter turned down
};

// stop: asked while it renders; set, the song is given up (false, err "stopped")
bool renderSong(const std::vector<uint8_t>& bank, const std::vector<uint8_t>& driver, int request, int index, Song& out,
                std::string& err, const std::atomic<bool>* stop = nullptr);

// the pitch of a key (in 1/256 semitone from the sample's own rate) as the chip's OCT / FNS register value
uint16_t pitchRegister(const std::vector<uint8_t>& driver, int pitch);

} // namespace hotd::hotd2
