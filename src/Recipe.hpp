#pragma once
#include "FilterPipeline.hpp"
#include <string>
#include <vector>

struct Recipe {
    FilterPipeline pipeline;
    std::vector<std::string> steps;
};
Recipe makeRecipe(const std::vector<std::string> &words);
const char *recipeHelp();
