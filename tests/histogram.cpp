#include "Histogram.hpp"
#include <iostream>

int main() {
    Histogram expected{};
    if (rgbHistogram(Image{}) != expected)
        return 1;
    Image image(3, 2);
    image.setPixel(2, 1, Pixel(255, 1, 128));
    for (auto &channel : expected)
        channel[0] = 5;
    expected[0][255] = expected[1][1] = expected[2][128] = 1;
    if (rgbHistogram(image) != expected)
        return 1;
    std::cout << "Empty and 3x2 RGB fixtures matched every histogram bin.\n";
}
