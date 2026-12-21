#ifndef PIXELFORGE_GRAYSCALEFILTER_HPP
#define PIXELFORGE_GRAYSCALEFILTER_HPP

#include "Filter.hpp"

class GrayscaleFilter : public Filter {
public:
    void apply(Image& image) const override;
};

#endif
