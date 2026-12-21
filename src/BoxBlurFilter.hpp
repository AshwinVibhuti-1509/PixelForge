#ifndef PIXELFORGE_BOXBLURFILTER_HPP
#define PIXELFORGE_BOXBLURFILTER_HPP

#include "Filter.hpp"

class BoxBlurFilter : public Filter {
public:
    explicit BoxBlurFilter(int radius);
    void apply(Image &image) const override;

private:
    int radius;
};

#endif
