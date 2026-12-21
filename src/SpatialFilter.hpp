#pragma once
#include "Filter.hpp"

class SpatialFilter : public Filter {
public:
    enum class Mode { Sharpen, Edges, Pixelate };
    explicit SpatialFilter(Mode mode, int block = 1);
    void apply(Image &image) const override;

private:
    Mode mode;
    int block;
};
