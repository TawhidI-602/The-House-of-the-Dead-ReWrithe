// HOTD2 add-on: HOTD2's belts. A body's parts are rigid and do not meet: between chest and hips, under a jacket's hem or
// a skirt, HOTD2 draws belt models whose corners it moves, every frame, onto corners of the parts beside them. On a
// skinned model each corner is weighted wholly to the joint of the part it follows, so it never parts from it. The
// tables are the cartridge's (cart.h beltTypes, beltJoints). Port of the prototype's belts.py. Our own code.
#pragma once

#include "addon/hotd2/mesh.h"

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace hotd::hotd2 {

struct BeltCorner {
    int joint = 0;
    bool moved = false;                  // it follows a part: `place` / `normal` are that part's (else the belt model's)
    std::array<float, 3> place{}, normal{};
};
struct Belt {
    int model = 0, number = 0;           // the belt model's id; 0 = the waist
    int ownJoint = 0;                    // the joint of its unmoved corners
    std::map<uint32_t, BeltCorner> corners;   // by the corner's vertex: bytes from the model block's start
};
// where a game keeps its belts: {u32 n, rows}*[types] at `lists`, and belt k's five joints (4 sources, its own)
struct BeltTables {
    const MemView* memory = nullptr;
    uint64_t lists = 0;
    int types = 0;
    std::function<bool(int type, uint32_t k, int (&joints)[5])> joints;
};
// which of the cartridge's four joint tables a body type uses (HOTD2 switches on the type). The arcade's type numbers,
// not the PC version's (it has other bodies between them): 0 all others, 1 znken (15), 2 wings: the bat's (37), 74 and the Emperor's (82),
// 3 the Emperor (80)
int beltJointCase(int type);
// the belts of body type `type` (index in the table); `models`: the model ids there are
std::vector<Belt> beltsOf(const BeltTables& tables, int type, const std::map<int, FilePart>& models);
// the cartridge's
std::vector<Belt> beltsOf(const Tables& tables, int type, const std::map<int, FilePart>& models);

// one belt as triangles: the chunk (material) and per triangle 3 x {joint, place in its space, normal, uv}
struct BeltPoint {
    int joint = 0;
    float place[3]{}, normal[3]{}, uv[2]{};
    int ownJoint = 0;                    // the belt's own space and the model's vertex in it (beltPlace)
    float own[3]{}, ownNormal[3]{};
};
// Where a corner stands in the body's rest pose (`world`: each joint's place): the table's place for it. `ownVertex`: the
// belt model's own vertex instead, still following the corner's joint (for a body whose table is not in its belt model's
// order, beltRowsAstray).
void beltPlace(const BeltPoint& v, const std::array<double, 3>* world, bool ownVertex, double (&place)[3], double (&normal)[3]);
// the arcade's rows for the Emperor's copy of the Hierophant do not fit its belt model: it drew as spikes. By name: the
// PC version numbers its body types otherwise (its 83 is the recap's Hangedman)
bool beltRowsAstray(const std::string& body);
struct BeltPiece {
    int model = 0;
    std::string file;                    // its pol file (and tex file)
    Chunk chunk;                         // (strips emptied but for their ctrl words)
    std::vector<std::array<BeltPoint, 3>> triangles;
};
// all belts of the type, a second set on the same corners left out
std::vector<BeltPiece> beltPieces(const std::function<const CartFiles::Pol*(const std::string& file)>& pol,
                                  const std::vector<Belt>& belts, const std::map<int, FilePart>& models);

} // namespace hotd::hotd2
