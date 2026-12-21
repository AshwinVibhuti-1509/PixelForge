#pragma once
#include "Image.hpp"
#include <array>
#include <cstdint>

using Histogram = std::array<std::array<std::uint64_t, 256>, 3>;
Histogram rgbHistogram(const Image &image);
