#include "GrayscaleFilter.hpp"

void GrayscaleFilter::apply(Image& image) const {
    for (int y = 0; y < image.getHeight(); ++y) {
        for (int x = 0; x < image.getWidth(); ++x) {
            Pixel& pixel = image.getPixel(x, y);
            int average =
                (pixel.getRed() + pixel.getGreen() + pixel.getBlue()) / 3;
            pixel.setRed(average);
            pixel.setGreen(average);
            pixel.setBlue(average);
        }
    }
}
