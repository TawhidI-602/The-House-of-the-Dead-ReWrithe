// A drawn model's matrix (DrawModel::m: three axes and a place, in the camera's space) taken into the world and back, for
// what is drawn again in later frames from where it was (the HOTD2 Effects mod's corpses, Bodies Stay)
#pragma once

namespace hotd::game {

void camDir(const float* cam, const float v[3], float out[3]);   // a direction of the world, in the camera's space
void matToWorld(const float* cam, float* m);
void matToCamera(const float* cam, float* m);

} // namespace hotd::game
