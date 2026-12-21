#pragma once
#include "Image.hpp"
#include <array>
#include <string>
#include <vector>

// Conservative: only known pointwise/neighbourhood filters preserve coordinates.
bool preservesCoordinates(const std::vector<std::string>& expandedHistory);
struct PixelReadout {
    int x, y;
    Pixel value;
    std::string hex;
};
PixelReadout inspectPixel(const Image& image, int x, int y);
struct ConvolutionTrace {
    // Row-major clamped neighbourhood, center at index 4.
    std::array<Pixel, 9> neighbourhood;
    std::array<int, 9> kernel;
    std::array<int, 3> accumulated;
    Pixel output;
};
ConvolutionTrace traceSpatial(const Image& image, int x, int y, bool edges);
