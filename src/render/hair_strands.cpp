#include "render/hair_strands.h"

#include <algorithm>
#include <cmath>

namespace hotd {

std::vector<uint8_t> hairStrands(const std::vector<uint8_t>& sheet, int width, int x, int y, int w, int h)
{
    if (x < 0 || y < 0 || w < 2 || h < 2 || x + w > width || size_t(width) * size_t(y + h) > sheet.size()) return {};
    const auto at = [&](int i, int j) { return int(sheet[size_t(y + j) * size_t(width) + size_t(x + i)]); };
    double sum = 0, across = 0, down = 0;
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            if (at(i, j) >= 15) return {};
            sum += at(i, j);
            if (i > 0) across += std::abs(at(i, j) - at(i - 1, j));
            if (j > 0) down += std::abs(at(i, j) - at(i, j - 1));
        }
    if (!(across > 1.5 * down)) return {};
    const double mid = sum / (w * h);
    double dev = 0;
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) dev += (at(i, j) - mid) * (at(i, j) - mid);
    dev = std::sqrt(dev / (w * h));
    std::vector<uint8_t> out(size_t(w) * size_t(h));
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i)
            out[size_t(j) * size_t(w) + size_t(i)] = uint8_t(std::clamp(128.0 + 50.0 * (at(i, j) - mid) / dev, 0.0, 255.0));
    return out;
}

}   // namespace hotd
