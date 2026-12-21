#ifndef PIXELFORGE_BRIGHTNESSFILTER_HPP
#define PIXELFORGE_BRIGHTNESSFILTER_HPP

#include "Filter.hpp"

class BrightnessFilter : public Filter {
public:
    explicit BrightnessFilter(int adjustment);
    void apply(Image& image) const override;

private:
    int adjustment;
};

#endif
