#include "RotateFilter.hpp"
#include <utility>

RotateFilter::RotateFilter(int degrees) : degrees(degrees) {}

void RotateFilter::apply(Image& image) const {
    const int width = image.getWidth();
    const int height = image.getHeight();
    int normalized = degrees % 360;
    if (normalized < 0) {
        normalized += 360;
    }

    if (normalized == 0) {
        return;
    }
    if (normalized != 90 && normalized != 180 && normalized != 270) {
        return;
    }

    if (normalized == 180) {
        Image result(width, height);
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                result.setPixel(width - 1 - x, height - 1 - y,
                                image.getPixel(x, y));
            }
        }
        image = std::move(result);
        return;
    }

    if (normalized == 90) {
        Image result(height, width);
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                result.setPixel(height - 1 - y, x, image.getPixel(x, y));
            }
        }
        image = std::move(result);
        return;
    }

    Image result(height, width);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            result.setPixel(y, width - 1 - x, image.getPixel(x, y));
        }
    }
    image = std::move(result);
}
