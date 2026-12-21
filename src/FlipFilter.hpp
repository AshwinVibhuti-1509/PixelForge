#ifndef PIXELFORGE_FLIPFILTER_HPP
#define PIXELFORGE_FLIPFILTER_HPP

#include "Filter.hpp"

class FlipFilter : public Filter {
public:
    enum class Direction {
        Horizontal,
        Vertical
    };

    explicit FlipFilter(Direction direction);
    void apply(Image& image) const override;

private:
    Direction direction;
};

#endif
