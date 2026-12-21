#include "BoxBlurFilter.hpp"
#include <algorithm>
#include <utility>

// Running column sums keep work linear in the number of pixels.
namespace {
struct Sum {
    long long r = 0, g = 0, b = 0;
    void add(const Sum &s, int sign) {
        r += sign * s.r;
        g += sign * s.g;
        b += sign * s.b;
    }
};
} // namespace
BoxBlurFilter::BoxBlurFilter(int radius) : radius(std::max(0, radius)) {}
void BoxBlurFilter::apply(Image &image) const {
    if (radius == 0 || image.getWidth() == 0)
        return;
    const int w = image.getWidth(), h = image.getHeight();
    const int rx = std::min(radius, w), ry = std::min(radius, h);
    Image result(w, h);
    std::vector<Sum> columns(w);
    auto addRow = [&](int y, int sign) {
        for (int x = 0; x < w; ++x) {
            const Pixel &p = image.getPixel(x, y);
            columns[x].add({p.getRed(), p.getGreen(), p.getBlue()}, sign);
        }
    };
    for (int y = 0; y < std::min(h, ry + 1); ++y)
        addRow(y, 1);
    for (int y = 0; y < h; ++y) {
        Sum window;
        for (int x = 0; x < std::min(w, rx + 1); ++x)
            window.add(columns[x], 1);
        const int rows = std::min(h, y + ry + 1) - std::max(0, y - ry);
        for (int x = 0; x < w; ++x) {
            int count = rows * (std::min(w, x + rx + 1) - std::max(0, x - rx));
            result.setPixel(x, y,
                            Pixel(static_cast<int>(window.r / count),
                                  static_cast<int>(window.g / count),
                                  static_cast<int>(window.b / count)));
            if (x >= rx)
                window.add(columns[x - rx], -1);
            if (x + rx + 1 < w)
                window.add(columns[x + rx + 1], 1);
        }
        if (y >= ry)
            addRow(y - ry, -1);
        if (y + ry + 1 < h)
            addRow(y + ry + 1, 1);
    }
    image = std::move(result);
}
