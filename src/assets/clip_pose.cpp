// A rigged glTF's own animation clips, sampled (assets/clip_pose.h). Moved here from the scene player (galanim): the
// scene player, the rig swaps and the Gallery share it
#include "assets/clip_pose.h"

#include <algorithm>
#include <cmath>

namespace hotd::clip {

M4 mul(const M4& a, const M4& b)
{
    M4 r{};
    for (int c = 0; c < 4; ++c)
        for (int rr = 0; rr < 4; ++rr) {
            float s = 0;
            for (int k = 0; k < 4; ++k) s += a[size_t(k * 4 + rr)] * b[size_t(c * 4 + k)];
            r[size_t(c * 4 + rr)] = s;
        }
    return r;
}

M4 inverse(const M4& m)   // affine (last row 0 0 0 1)
{
    const float a = m[0], b = m[4], c = m[8], d = m[1], e = m[5], f = m[9], g = m[2], h = m[6], i = m[10];
    const float det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    const float k = std::fabs(det) > 1e-20f ? 1.0f / det : 0.0f;
    M4 r{};
    r[0] = (e * i - f * h) * k, r[4] = (c * h - b * i) * k, r[8] = (b * f - c * e) * k;
    r[1] = (f * g - d * i) * k, r[5] = (a * i - c * g) * k, r[9] = (c * d - a * f) * k;
    r[2] = (d * h - e * g) * k, r[6] = (b * g - a * h) * k, r[10] = (a * e - b * d) * k;
    for (int rr = 0; rr < 3; ++rr) r[size_t(12 + rr)] = -(r[size_t(rr)] * m[12] + r[size_t(4 + rr)] * m[13] + r[size_t(8 + rr)] * m[14]);
    r[15] = 1;
    return r;
}

namespace {

M4 trs(const float t[3], const float q[4], const float s[3])
{
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    const float R[9] = {1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w),
                        2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w),
                        2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)};   // row-major
    M4 m{};
    for (int c = 0; c < 3; ++c)
        for (int r = 0; r < 3; ++r) m[size_t(c * 4 + r)] = R[r * 3 + c] * s[c];
    m[12] = t[0], m[13] = t[1], m[14] = t[2], m[15] = 1;
    return m;
}

// a local matrix's translation, rotation (quaternion) and scale
void decompose(const float* l, float t[3], float q[4], float s[3])
{
    t[0] = l[12], t[1] = l[13], t[2] = l[14];
    float R[9];
    for (int c = 0; c < 3; ++c) {
        s[c] = std::sqrt(l[c * 4] * l[c * 4] + l[c * 4 + 1] * l[c * 4 + 1] + l[c * 4 + 2] * l[c * 4 + 2]);
        for (int r = 0; r < 3; ++r) R[r * 3 + c] = s[c] > 0 ? l[c * 4 + r] / s[c] : 0;
    }
    const float tr = R[0] + R[4] + R[8];
    if (tr > 0) {
        const float k = std::sqrt(tr + 1) * 2;
        q[3] = k / 4, q[0] = (R[7] - R[5]) / k, q[1] = (R[2] - R[6]) / k, q[2] = (R[3] - R[1]) / k;
    } else if (R[0] > R[4] && R[0] > R[8]) {
        const float k = std::sqrt(1 + R[0] - R[4] - R[8]) * 2;
        q[3] = (R[7] - R[5]) / k, q[0] = k / 4, q[1] = (R[1] + R[3]) / k, q[2] = (R[2] + R[6]) / k;
    } else if (R[4] > R[8]) {
        const float k = std::sqrt(1 + R[4] - R[0] - R[8]) * 2;
        q[3] = (R[2] - R[6]) / k, q[0] = (R[1] + R[3]) / k, q[1] = k / 4, q[2] = (R[5] + R[7]) / k;
    } else {
        const float k = std::sqrt(1 + R[8] - R[0] - R[4]) * 2;
        q[3] = (R[3] - R[1]) / k, q[0] = (R[2] + R[6]) / k, q[1] = (R[5] + R[7]) / k, q[2] = k / 4;
    }
}

} // namespace

void sample(const ImportSkin::Channel& ch, float t, float* out)
{
    const int w = ch.path == 0 ? 4 : 3;
    const size_t n = ch.times.size();
    if (n == 0 || ch.values.size() < n * size_t(w)) { for (int k = 0; k < w; ++k) out[k] = k == 3 ? 1.0f : 0.0f; return; }
    if (t <= ch.times.front() || n == 1) { std::copy(&ch.values[0], &ch.values[0] + w, out); return; }
    if (t >= ch.times.back()) { std::copy(&ch.values[(n - 1) * size_t(w)], &ch.values[(n - 1) * size_t(w)] + w, out); return; }
    const size_t i = size_t(std::upper_bound(ch.times.begin(), ch.times.end(), t) - ch.times.begin()) - 1;
    const float* a = &ch.values[i * size_t(w)];
    const float* b = &ch.values[(i + 1) * size_t(w)];
    if (ch.step) { std::copy(a, a + w, out); return; }
    const float dt = ch.times[i + 1] - ch.times[i];
    const float s = dt > 0 ? (t - ch.times[i]) / dt : 0;
    float sign = 1;
    if (w == 4 && a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3] < 0) sign = -1;
    for (int k = 0; k < w; ++k) out[k] = a[k] + (sign * b[k] - a[k]) * s;
    if (w == 4) {
        const float l = std::sqrt(out[0] * out[0] + out[1] * out[1] + out[2] * out[2] + out[3] * out[3]);
        for (int k = 0; k < 4; ++k) out[k] = l > 0 ? out[k] / l : (k == 3 ? 1.0f : 0.0f);
    }
}

float wrapTime(float t, float length, bool loop)
{
    if (loop && length > 0) return std::fmod(std::max(t, 0.0f), length);
    return t;
}

void skinMatrices(const ImportSkin& sk, const ImportSkin::Clip* clip, float t, const std::vector<int>& order,
                  std::vector<M4>& skin, std::vector<M4>* world)
{
    const size_t n = sk.joints.size();
    std::vector<M4> L0(n), W0(n), Wt(n);
    std::vector<std::array<float, 3>> T(n), Sc(n);
    std::vector<std::array<float, 4>> Q(n);
    for (size_t j = 0; j < n; ++j) {
        std::copy(sk.joints[j].local, sk.joints[j].local + 16, L0[j].begin());
        std::copy(sk.joints[j].rest, sk.joints[j].rest + 16, W0[j].begin());
        decompose(sk.joints[j].local, T[j].data(), Q[j].data(), Sc[j].data());
        Wt[j] = W0[j];
    }
    if (clip)
        for (const ImportSkin::Channel& ch : clip->channels) {
            if (ch.joint < 0 || size_t(ch.joint) >= n || ch.times.empty()) continue;
            float v[4];
            sample(ch, t, v);
            if (ch.path == 0) Q[size_t(ch.joint)] = {v[0], v[1], v[2], v[3]};
            else if (ch.path == 1) T[size_t(ch.joint)] = {v[0], v[1], v[2]};
            else Sc[size_t(ch.joint)] = {v[0], v[1], v[2]};
        }
    // the joints' world in the clip: the parent's, the rest offset between them, the joint's change from its rest local
    for (int j : order) {
        if (j < 0 || size_t(j) >= n) continue;
        const M4 lt = trs(T[size_t(j)].data(), Q[size_t(j)].data(), Sc[size_t(j)].data());
        const M4 delta = mul(inverse(L0[size_t(j)]), lt);
        const int p = sk.joints[size_t(j)].parent;
        Wt[size_t(j)] = p >= 0 ? mul(mul(Wt[size_t(p)], mul(inverse(W0[size_t(p)]), W0[size_t(j)])), delta) : mul(W0[size_t(j)], delta);
    }
    skin.resize(n);
    for (size_t j = 0; j < n; ++j) skin[j] = mul(Wt[j], inverse(W0[j]));
    if (world) *world = std::move(Wt);
}

} // namespace hotd::clip
