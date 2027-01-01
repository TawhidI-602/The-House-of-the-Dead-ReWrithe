// A motion record's joint turns (part_draw: about z, the third angle, then y, x) as matrices and back: for the poses made
// here instead of the game's (Runtime::pose_own: Syndy's walk, MrG's moves)
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace hotd::game {

constexpr float kPoseAngle = 6.2831853f / 65536.0f;

struct Turn {
    float m[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    Turn operator*(const Turn& n) const
    {
        Turn o;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                o.m[i][j] = m[i][0] * n.m[0][j] + m[i][1] * n.m[1][j] + m[i][2] * n.m[2][j];
        return o;
    }
    Turn back() const
    {
        Turn o;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) o.m[i][j] = m[j][i];
        return o;
    }
};

inline Turn turnOf(const uint16_t* a)
{
    const float z = float(int16_t(a[2])) * kPoseAngle, y = float(int16_t(a[1])) * kPoseAngle, x = float(int16_t(a[0])) * kPoseAngle;
    const float cz = std::cos(z), sz = std::sin(z), cy = std::cos(y), sy = std::sin(y), cx = std::cos(x), sx = std::sin(x);
    return {{{cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx}, {sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx}, {-sy, cy * sx, cy * cx}}};
}

inline void anglesOf(const Turn& t, uint16_t* a)
{
    a[0] = uint16_t(int(std::lround(std::atan2(t.m[2][1], t.m[2][2]) / kPoseAngle)));
    a[1] = uint16_t(int(std::lround(std::asin(std::clamp(-t.m[2][0], -1.0f, 1.0f)) / kPoseAngle)));
    a[2] = uint16_t(int(std::lround(std::atan2(t.m[1][0], t.m[0][0]) / kPoseAngle)));
}

// `from` to `to` the short way round, t 0..1
inline uint16_t angleBetween(uint16_t from, uint16_t to, float t) { return uint16_t(int16_t(from + int(std::lround(float(int16_t(uint16_t(to - from))) * t)))); }

} // namespace hotd::game
