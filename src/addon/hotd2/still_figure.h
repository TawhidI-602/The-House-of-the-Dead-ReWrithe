// HOTD2 add-on: a HOTD2 body as one still model: its skeleton in a pose, the skinned corners mirrored into HOTD1's space,
// and the GLB of it (the dead researchers: corpses_member.cpp; the figure in the tank: tank_figure.cpp). Our own code.
#pragma once

#include "addon/hotd2/character.h"
#include "addon/hotd2/part_fit.h"

#include <filesystem>
#include <string>
#include <vector>

namespace hotd::hotd2 {

struct Affine {   // p -> m p + t
    M3 m;
    V3 t{0, 0, 0};
};
struct StillPrim {
    int material = 0;
    std::vector<V3> p, n;
    std::vector<float> uv;
};
struct StillPool {   // HOTD1's own polygons kept with it, under the export's material name (the game draws them with its picture)
    std::string material;
    std::vector<V3> p;
    std::vector<float> uv;
};

// the nodes' local places in the clip's frame (past the end: the last), and every node's place from them
std::vector<Affine> clipLocals(const CharacterModel& model, const CharClip& clip, size_t frame);
std::vector<Affine> worldOf(const CharacterModel& model, const std::vector<Affine>& local);
// the mesh and belt with the nodes at `world`, mirrored
std::vector<StillPrim> skinned(const CharacterModel& model, const std::vector<Affine>& world);
bool writeStill(const CharacterModel& model, const std::vector<StillPrim>& prims, const std::vector<StillPool>& pools,
                const std::string& node, const std::filesystem::path& path, std::string& err);

} // namespace hotd::hotd2
