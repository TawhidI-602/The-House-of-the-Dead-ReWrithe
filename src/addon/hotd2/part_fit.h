// HOTD2 add-on: placing HOTD2 humanoid parts into HOTD1 bodies part by part. A HOTD1 body is posed standing with its
// own motion data; every HOTD2 part is expressed in the frame of the HOTD1 part of the same role and fitted to HOTD1's
// joints. HOTD2's space is the mirror of HOTD1's. Port of the prototype's hotd1body.py / hotd1skel.py. Our own code.
#pragma once

#include "addon/hotd2/formats.h"
#include "addon/hotd2/hotd1_data.h"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace hotd::hotd2 {

using V3 = std::array<double, 3>;
struct M3 {
    double m[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
};
V3 operator+(const V3& a, const V3& b);
V3 operator-(const V3& a, const V3& b);
V3 operator*(double s, const V3& a);
V3 operator*(const M3& a, const V3& b);
M3 operator*(const M3& a, const M3& b);
M3 transpose(const M3& a);
M3 inverse(const M3& a);
double det(const M3& a);
double dot(const V3& a, const V3& b);
V3 cross(const V3& a, const V3& b);
double length(const V3& a);

// the eigenvalues and eigenvectors (columns of `vectors`, unsorted) of a symmetric matrix (Jacobi)
void symmetricEigen(const M3& a, double value[3], M3& vectors);

// the roles of a humanoid's parts, in the order they are fitted
enum Role { kChest, kHips, kHead, kUpperArmL, kUpperArmR, kForearmL, kForearmR, kHandL, kHandR, kThighL, kThighR, kShinL,
            kShinR, kFootL, kFootR, kRoles };
Role hotd2Role(int node);                                       // of HOTD2's 16-node humanoid; kRoles: none
Role roleOf(const std::string& name, const std::string& prefix);   // of a HOTD1 part name; kRoles: none

struct Frame3 {
    M3 r;
    V3 p{0, 0, 0};
};
// the body's node places in the frame of its own motions that is closest to HOTD2's rest pose; false: no motion fits
bool standingFrames(const Hotd1Data& h1, int body, std::vector<Frame3>& out);

struct PartTri {
    V3 p[3], n[3];
    double t[3][2] = {};
    const Chunk* chunk = nullptr;
};
std::vector<V3> corners(const std::vector<PartTri>& tris);

struct H1Part {
    uint32_t id = 0;
    std::string name;
    Role role = kRoles;
    Frame3 frame;
};
M3 bodyAxes(const std::vector<H1Part>& parts);
double bodyScale(const std::map<Role, V3>& h1, const std::map<Role, V3>& h2);
M3 hotd2BodyFrame(const std::map<Role, V3>& h2);

struct Fit {
    M3 m, rot;   // HOTD2 part points -> the HOTD1 part's space: m x + t; rot without the scale
    V3 t{0, 0, 0};
};
struct FitInput {
    Role role = kRoles;
    const std::vector<V3>* pts = nullptr;   // the HOTD2 part, its node space
    Frame3 frame;                           // the HOTD1 part's
    M3 c, b2;
    double scale = 1;
    const std::map<Role, V3>* h1 = nullptr;
    const std::map<Role, V3>* h2 = nullptr;
    const std::vector<V3>* dst = nullptr;   // the HOTD1 part's vertices
    const V3* toe = nullptr;
    const Frame3* parentFrame = nullptr;    // a hand's forearm
    const M3* parentRot = nullptr;
};
Fit skeletonFit(const FitInput& in);
// HOTD2 bends a belt over its waist gap at run time; rigid parts need the hips' top stretched up to the chest
void closeWaist(std::vector<PartTri>& hips, const std::vector<PartTri>& chest, const Fit& fitHips, const Fit& fitChest,
                const Frame3& frameHips, const Frame3& frameChest);

} // namespace hotd::hotd2
