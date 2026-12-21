#pragma once
#include "Filter.hpp"

class GeometryFilter : public Filter {
public:
    enum class Mode { Resize, Fit, Crop };
    GeometryFilter(Mode mode, int width, int height, int left = 0, int top = 0);
    void apply(Image &image) const override;

private:
    Mode mode;
    int width, height, left, top;
};
