#include "InvertFilter.hpp"

void InvertFilter::apply(Image& image) const {
    for (int y = 0; y < image.getHeight(); ++y) {
        for (int x = 0; x < image.getWidth(); ++x) {
            Pixel& pixel = image.getPixel(x, y);
            pixel.setRed(255 - pixel.getRed());
            pixel.setGreen(255 - pixel.getGreen());
            pixel.setBlue(255 - pixel.getBlue());
        }
    }
}
