#pragma once
#include "Filter.hpp"

class ColorFilter : public Filter {
public:
    enum class Mode { Contrast, Saturation, Sepia, Threshold };
    explicit ColorFilter(Mode mode, int amount = 100);
    void apply(Image &image) const override;

private:
    Mode mode;
    int amount;
};
