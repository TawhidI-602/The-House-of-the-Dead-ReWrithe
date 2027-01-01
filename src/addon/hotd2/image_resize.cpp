// HOTD2 add-on: Lanczos resampling (image_resize.h).
#include "addon/hotd2/image_resize.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace hotd::hotd2 {

namespace {

struct Span {
    int first = 0;
    std::vector<int> weight;
};

double lanczos3(double x)
{
    if (x < -3.0 || x >= 3.0) return 0.0;
    auto sinc = [](double v) {
        if (v == 0.0) return 1.0;
        v *= 3.14159265358979323846;
        return std::sin(v) / v;
    };
    return sinc(x) * sinc(x / 3);
}

// Keys' cubic, a = -0.5
double cubic(double x)
{
    x = std::abs(x);
    if (x < 1.0) return (1.5 * x - 2.5) * x * x + 1;
    if (x < 2.0) return (((x - 5) * x + 8) * x - 4) * -0.5;
    return 0.0;
}

std::vector<Span> spans(int in, int out, bool bicubic)
{
    const double scale = double(in) / out, filter = std::max(scale, 1.0), support = (bicubic ? 2.0 : 3.0) * filter;
    std::vector<Span> v(static_cast<size_t>(out));
    for (int i = 0; i < out; ++i) {
        const double center = (i + 0.5) * scale;
        const int lo = std::max(int(center - support + 0.5), 0), hi = std::min(int(center + support + 0.5), in);
        std::vector<double> w;
        double sum = 0;
        for (int x = lo; x < hi; ++x) w.push_back((bicubic ? cubic : lanczos3)((x - center + 0.5) / filter)), sum += w.back();
        Span& s = v[size_t(i)];
        s.first = lo;
        for (double k : w) {
            if (sum != 0.0) k /= sum;
            s.weight.push_back(int(k < 0 ? -0.5 + k * (1 << 22) : 0.5 + k * (1 << 22)));
        }
    }
    return v;
}

// one pass along x (the picture turned for the other)
Image passX(const Image& src, int w, bool bicubic)
{
    const std::vector<Span> s = spans(src.w, w, bicubic);
    Image out{w, src.h, std::vector<uint8_t>(size_t(w) * size_t(src.h) * 4)};
    for (int y = 0; y < src.h; ++y)
        for (int x = 0; x < w; ++x)
            for (int c = 0; c < 4; ++c) {
                int sum = 1 << 21;
                for (size_t k = 0; k < s[size_t(x)].weight.size(); ++k)
                    sum += src.rgba[4 * (size_t(y) * size_t(src.w) + size_t(s[size_t(x)].first) + k) + size_t(c)] * s[size_t(x)].weight[k];
                out.rgba[4 * (size_t(y) * size_t(w) + size_t(x)) + size_t(c)] = uint8_t(std::clamp(sum >> 22, 0, 255));
            }
    return out;
}

Image turned(const Image& src)
{
    Image out{src.h, src.w, std::vector<uint8_t>(src.rgba.size())};
    for (int y = 0; y < src.h; ++y)
        for (int x = 0; x < src.w; ++x)
            std::copy_n(&src.rgba[4 * (size_t(y) * size_t(src.w) + size_t(x))], 4,
                        &out.rgba[4 * (size_t(x) * size_t(src.h) + size_t(y))]);
    return out;
}

} // namespace

Image resizeLanczos(const Image& src, int w, int h)
{
    return turned(passX(turned(passX(src, w, false)), h, false));
}

Image resizeBicubic(const Image& src, int w, int h)
{
    return turned(passX(turned(passX(src, w, true)), h, true));
}

Image resizeLanczosRgba(const Image& src, int w, int h)
{
    if (w == src.w && h == src.h) return src;
    Image pre = src;
    for (size_t i = 0; i < pre.rgba.size(); i += 4)
        for (size_t c = 0; c < 3; ++c) {
            const int t = pre.rgba[i + c] * pre.rgba[i + 3] + 128;
            pre.rgba[i + c] = uint8_t(((t >> 8) + t) >> 8);
        }
    Image out = resizeLanczos(pre, w, h);
    for (size_t i = 0; i < out.rgba.size(); i += 4) {
        const int a = out.rgba[i + 3];
        if (a == 0 || a == 255) continue;
        for (size_t c = 0; c < 3; ++c) out.rgba[i + c] = uint8_t(std::min(255 * out.rgba[i + c] / a, 255));
    }
    return out;
}

} // namespace hotd::hotd2
