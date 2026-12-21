#pragma once
#include <iterator>
namespace forge {
struct Operation {
    const char *label;
    const char *key;
    int low, high, initial;
};
inline constexpr Operation operations[]{{"Brightness", "brightness", -255, 255, 0},
                             {"Contrast", "contrast", 0, 300, 100},
                             {"Saturation", "saturation", 0, 300, 100},
                             {"Threshold", "threshold", 0, 255, 128},
                             {"Grayscale", "gray", 0, 0, 0},
                             {"Invert", "invert", 0, 0, 0},
                             {"Sepia", "sepia", 0, 0, 0},
                             {"Box blur", "blur", 0, 50, 1},
                             {"Sharpen", "sharpen", 0, 0, 0},
                             {"Edge detection", "edges", 0, 0, 0},
                             {"Pixelation", "pixelate", 1, 256, 8},
                             {"Rotate", "rotate", 0, 0, 0},
                             {"Flip horizontally", "flip-h", 0, 0, 0},
                             {"Flip vertically", "flip-v", 0, 0, 0},
                             {"Resize", "resize", 0, 0, 0},
                             {"Fit within bounds", "fit", 0, 0, 0},
                             {"Crop", "crop", 0, 0, 0}};
}
