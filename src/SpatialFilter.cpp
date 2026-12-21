#include "SpatialFilter.hpp"
#include "SpatialOperator.hpp"
#include <algorithm>
#include <cstdlib>
#include <stdexcept>
#include <utility>

SpatialFilter::SpatialFilter(Mode mode, int block) : mode(mode), block(block) {
    if (block < 1 || block > 256)
        throw std::invalid_argument("Pixelation block must be 1..256.");
}

void SpatialFilter::apply(Image &image) const {
    const int w = image.getWidth(), h = image.getHeight();
    Image result(w, h);
    if (mode == Mode::Pixelate) {
        for (int top = 0; top < h; top += block) {
            for (int left = 0; left < w; left += block) {
                const int bottom = std::min(h, top + block), right = std::min(w, left + block);
                int r = 0, g = 0, b = 0;
                for (int y = top; y < bottom; ++y) {
                    for (int x = left; x < right; ++x) {
                        const Pixel &p = image.getPixel(x, y);
                        r += p.getRed();
                        g += p.getGreen();
                        b += p.getBlue();
                    }
                }
                const int count = (right - left) * (bottom - top);
                const Pixel mean(r / count, g / count, b / count);
                for (int y = top; y < bottom; ++y)
                    for (int x = left; x < right; ++x)
                        result.setPixel(x, y, mean);
            }
        }
    } else {
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const auto &center = image.getPixel(x, y);
                const auto &left = image.getPixel(std::max(0, x - 1), y);
                const auto &right = image.getPixel(std::min(w - 1, x + 1), y);
                const auto &up = image.getPixel(x, std::max(0, y - 1));
                const auto &down = image.getPixel(x, std::min(h - 1, y + 1));
                auto convolve = [&](int (Pixel::*value)() const) {
                    const bool edges = mode == Mode::Edges;
                    return spatial::finish(edges, spatial::accumulate(edges, (center.*value)(),
                        (left.*value)(), (right.*value)(), (up.*value)(), (down.*value)()));
                };
                result.setPixel(x, y,
                                Pixel(convolve(&Pixel::getRed), convolve(&Pixel::getGreen),
                                      convolve(&Pixel::getBlue)));
            }
        }
    }
    image = std::move(result);
}
