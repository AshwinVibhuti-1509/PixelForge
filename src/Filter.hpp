#ifndef PIXELFORGE_FILTER_HPP
#define PIXELFORGE_FILTER_HPP

#include "Image.hpp"

class Filter {
public:
    virtual ~Filter();
    virtual void apply(Image& image) const = 0;
};

#endif
