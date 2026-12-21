#include "ColorFilter.hpp"
#include <cmath>
#include <stdexcept>

ColorFilter::ColorFilter(Mode mode, int amount) : mode(mode), amount(amount) {
    const int max = mode == Mode::Threshold ? 255 : 300;
    if (amount < 0 || amount > max)
        throw std::invalid_argument("Color parameter outside its allowed range.");
}

void ColorFilter::apply(Image &image) const {
    auto nearest = [](double v) { return static_cast<int>(std::lround(v)); };
    auto contrast = [this](int channel) {
        // Negative results clamp to zero in Pixel. Exact halves round upward.
        return (12800 + amount * (channel - 128) + 50) / 100;
    };
    for (int y = 0; y < image.getHeight(); ++y) {
        for (int x = 0; x < image.getWidth(); ++x) {
            Pixel &p = image.getPixel(x, y);
            const int r = p.getRed(), g = p.getGreen(), b = p.getBlue();
            // Integer Rec.601 weights have an exact sum of 1000.
            const int weighted = 299 * r + 587 * g + 114 * b;
            switch (mode) {
            case Mode::Contrast:
                p = Pixel(contrast(r), contrast(g), contrast(b));
                break;
            case Mode::Saturation: {
                auto adjust = [&](int c) {
                    return (100 * weighted + amount * (1000 * c - weighted) + 50000) / 100000;
                };
                p = Pixel(adjust(r), adjust(g), adjust(b));
                break;
            }
            case Mode::Sepia:
                p = Pixel(nearest((393 * r + 769 * g + 189 * b) / 1000.0),
                          nearest((349 * r + 686 * g + 168 * b) / 1000.0),
                          nearest((272 * r + 534 * g + 131 * b) / 1000.0));
                break;
            case Mode::Threshold: {
                const int value = weighted >= 1000 * amount ? 255 : 0;
                p = Pixel(value, value, value);
                break;
            }
            }
        }
    }
}
