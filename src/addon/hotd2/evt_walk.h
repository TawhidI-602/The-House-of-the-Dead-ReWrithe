// HOTD2 add-on: the PC version's event table of the HOTD1 recap (evt\adv2evtbl.bin) walked as a clock of 60 Hz frames:
// what is shown when (lights, fog, skies, cameras, actors, voices). Opcode lengths and names: HOTD2RE by GitFist (MIT,
// tools/evt.py, notes/agents/events.md); the walk and the actor records are the prototype's recappack.py / evtdis.py.
// Only read, never run.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace hotd::hotd2 {

struct RecapActor {
    uint32_t type = 0, at = 0;          // 0x24 / 0x25 (walkers); the record's place in the file
    float pos[3] = {};
    double yaw = 0;                     // degrees
    int kind = 0, sub = 0, motion = 0;
    std::vector<uint16_t> params;
    bool walks = false;                 // has a command list
    uint32_t path = 0;                  // its place in the file
    int from = 0, to = 0, variant = 0;
};

struct RecapTimeline {
    struct Env { int t; std::array<int, 3> fog; float near_, far_; };
    struct Light { int t; std::array<float, 3> color; float intensity; };
    struct Turn { int t; uint32_t pitch, yaw; };
    struct Sky { int t; bool shows; int value; };   // shows: on / off, else which sky
    struct Cam { int from, to, start; int camera; };
    std::vector<Env> env;
    std::vector<Light> light, actorLight;
    std::vector<Turn> lightTurn, actorTurn;
    std::vector<Sky> sky;
    std::vector<std::pair<int, int>> black, sections, voices, loaded;   // loaded: {t, model} of load_model
    std::vector<Cam> cams;
    std::vector<RecapActor> actors;
    std::vector<std::pair<int, uint32_t>> sounds;
    int length = 0;
};

// `d`: the whole event file; false: an opcode or pointer outside what is known
bool walkRecap(const std::vector<uint8_t>& d, RecapTimeline& out, std::string& err);

// a walker's command list at `at`: {motion, frames (-1: once to its end)}
std::vector<std::pair<int, int>> walkerSteps(const std::vector<uint8_t>& d, uint32_t at, int first);

} // namespace hotd::hotd2
