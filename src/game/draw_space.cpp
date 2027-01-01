#include "game/draw_space.h"

#include <algorithm>

namespace hotd::game {

void camDir(const float* cam, const float v[3], float out[3])
{
    for (int i = 0; i < 3; ++i)
        out[i] = cam[i] * v[0] + cam[3 + i] * v[1] + cam[6 + i] * v[2];
}

void matToWorld(const float* cam, float* m)
{
    for (int j = 0; j < 4; ++j) {
        const float* p = m + 3 * j;
        const float d[3] = {p[0] - (j == 3 ? cam[9] : 0.0f), p[1] - (j == 3 ? cam[10] : 0.0f), p[2] - (j == 3 ? cam[11] : 0.0f)};
        float o[3];
        for (int i = 0; i < 3; ++i)
            o[i] = cam[3 * i] * d[0] + cam[3 * i + 1] * d[1] + cam[3 * i + 2] * d[2];
        std::copy(o, o + 3, m + 3 * j);
    }
}
void matToCamera(const float* cam, float* m)
{
    for (int j = 0; j < 4; ++j) {
        float o[3];
        camDir(cam, m + 3 * j, o);
        for (int i = 0; i < 3; ++i)
            m[3 * j + i] = o[i] + (j == 3 ? cam[9 + i] : 0.0f);
    }
}

} // namespace hotd::game
