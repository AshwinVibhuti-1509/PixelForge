#ifndef PIXELFORGE_INVERTFILTER_HPP
#define PIXELFORGE_INVERTFILTER_HPP

#include "Filter.hpp"

class InvertFilter : public Filter {
public:
    void apply(Image& image) const override;
};

#endif
