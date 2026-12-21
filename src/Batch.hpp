#pragma once
#include "Recipe.hpp"
#include <filesystem>
#include <iosfwd>
struct BatchResult {
    std::size_t succeeded = 0, failed = 0;
};
BatchResult runBatch(const std::filesystem::path &input, const std::filesystem::path &output,
                     const Recipe &recipe, std::ostream &report);
