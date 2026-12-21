#include "PixelAnalysis.hpp"
#include "SpatialOperator.hpp"
#include <algorithm>
#include <cstdlib>
#include <stdexcept>
#include <utility>

bool preservesCoordinates(const std::vector<std::string>& history) {
    for (const auto& token : history) {
        const auto key = token.substr(0, token.find('='));
        if (key != "gray" && key != "invert" && key != "sepia" && key != "brightness" &&
            key != "contrast" && key != "saturation" && key != "threshold" &&
            key != "blur" && key != "sharpen" && key != "edges" && key != "pixelate") return false;
    }
    return true;
}
PixelReadout inspectPixel(const Image& image, int x, int y) {
    const auto value = image.getPixel(x, y);
    std::string hex = "#000000";
    constexpr char digits[] = "0123456789ABCDEF";
    const int rgb[] = {value.getRed(), value.getGreen(), value.getBlue()};
    for (int c = 0; c < 3; ++c) {
        hex[1 + 2*c] = digits[rgb[c] / 16];
        hex[2 + 2*c] = digits[rgb[c] % 16];
    }
    return {x,y,value,std::move(hex)};
}
ConvolutionTrace traceSpatial(const Image& image, int x, int y, bool edges) {
    (void)image.getPixel(x,y); // Validate coordinates before clamping neighbours.
    ConvolutionTrace trace{};
    trace.kernel = spatial::kernel(edges);
    for (int dy=-1; dy<=1; ++dy) for (int dx=-1; dx<=1; ++dx) {
        auto i = static_cast<std::size_t>((dy+1)*3+dx+1);
        auto p = image.getPixel(std::clamp(x+dx,0,image.getWidth()-1),
                                std::clamp(y+dy,0,image.getHeight()-1));
        trace.neighbourhood[i] = p;

    }
    const auto channel = [&](int (Pixel::*value)() const) {
        const auto& p = trace.neighbourhood;
        return spatial::accumulate(edges, (p[4].*value)(), (p[3].*value)(),
            (p[5].*value)(), (p[1].*value)(), (p[7].*value)());
    };
    trace.accumulated = {channel(&Pixel::getRed), channel(&Pixel::getGreen), channel(&Pixel::getBlue)};
    const auto output = [&](int n) {return spatial::finish(edges,n);};
    trace.output = Pixel(output(trace.accumulated[0]),output(trace.accumulated[1]),output(trace.accumulated[2]));
    return trace;
}
