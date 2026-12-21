#ifndef PIXELFORGE_ROTATEFILTER_HPP
#define PIXELFORGE_ROTATEFILTER_HPP

#include "Filter.hpp"

class RotateFilter : public Filter {
public:
    explicit RotateFilter(int degrees);
    void apply(Image& image) const override;

private:
    int degrees;
};

#endif
