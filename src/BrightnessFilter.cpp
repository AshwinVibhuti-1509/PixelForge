#include "BrightnessFilter.hpp"
#include <algorithm>

BrightnessFilter::BrightnessFilter(int adjustment)
    : adjustment(std::clamp(adjustment, -255, 255)) {}

void BrightnessFilter::apply(Image& image) const {
    for (int y = 0; y < image.getHeight(); ++y) {
        for (int x = 0; x < image.getWidth(); ++x) {
            Pixel& pixel = image.getPixel(x, y);
            pixel.setRed(pixel.getRed() + adjustment);
            pixel.setGreen(pixel.getGreen() + adjustment);
            pixel.setBlue(pixel.getBlue() + adjustment);
        }
    }
}
