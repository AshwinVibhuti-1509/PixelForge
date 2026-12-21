#include "GeometryFilter.hpp"
#include <algorithm>
#include <stdexcept>
#include <utility>

GeometryFilter::GeometryFilter(Mode mode, int width, int height, int left, int top)
    : mode(mode), width(width), height(height), left(left), top(top) {
    if (width < 1 || height < 1 || width > Image::maxSide || height > Image::maxSide ||
        (mode != Mode::Fit && static_cast<long long>(width) * height > Image::maxPixels) ||
        left < 0 || top < 0)
        throw std::invalid_argument("Invalid rectangle or image dimensions.");
}

void GeometryFilter::apply(Image &image) const {
    const int sw = image.getWidth(), sh = image.getHeight();
    if (sw == 0 || sh == 0)
        throw std::invalid_argument("Image is empty.");
    if (mode == Mode::Crop && (left > sw - width || top > sh - height))
        throw std::invalid_argument("Crop rectangle extends beyond the image.");
    int w = width, h = height;
    if (mode == Mode::Fit) {
        if (sw <= w && sh <= h) return;
        // Sides are at most 32768, so these products and half-denominators fit int.
        if (w * sh <= h * sw)
            h = std::max(1, (sh * w + sw / 2) / sw);
        else
            w = std::max(1, (sw * h + sh / 2) / sh);
    }
    Image result(w, h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int sx = mode == Mode::Crop ? left + x : x * sw / w;
            int sy = mode == Mode::Crop ? top + y : y * sh / h;
            result.setPixel(x, y, image.getPixel(sx, sy));
        }
    }
    image = std::move(result);
}
