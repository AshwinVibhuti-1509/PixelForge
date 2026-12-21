#include "Histogram.hpp"

Histogram rgbHistogram(const Image &image) {
    Histogram bins{};
    for (int y = 0; y < image.getHeight(); ++y) {
        for (int x = 0; x < image.getWidth(); ++x) {
            const Pixel &p = image.getPixel(x, y);
            ++bins[0][p.getRed()];
            ++bins[1][p.getGreen()];
            ++bins[2][p.getBlue()];
        }
    }
    return bins;
}
