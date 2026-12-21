#include "FlipFilter.hpp"
#include <utility>

FlipFilter::FlipFilter(Direction direction) : direction(direction) {}

void FlipFilter::apply(Image& image) const {
    Image result(image.getWidth(), image.getHeight());
    for (int y = 0; y < image.getHeight(); ++y) {
        for (int x = 0; x < image.getWidth(); ++x) {
            if (direction == Direction::Horizontal) {
                result.setPixel(image.getWidth() - 1 - x, y,
                                image.getPixel(x, y));
            } else {
                result.setPixel(x, image.getHeight() - 1 - y,
                                image.getPixel(x, y));
            }
        }
    }
    image = std::move(result);
}
