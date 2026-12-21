#pragma once
#include "Recipe.hpp"
#include <iosfwd>
#include <filesystem>

// Ordered, bounded, data-only recipe definition; independent of committed history.
struct RecipeStep { bool enabled; std::string token; };
struct RecipeDocument {
    static constexpr std::size_t maxSteps = 128;
    static constexpr std::size_t maxTokenBytes = 128;
    std::vector<RecipeStep> steps;
    void validate() const;
    Recipe compile() const;
};
RecipeDocument readRecipeDocument(std::istream& input);
void writeRecipeDocument(std::ostream& output, const RecipeDocument& document);

// Load a bounded data-only recipe; publish a new file without replacement.
RecipeDocument loadRecipeDocument(const std::filesystem::path& path);
std::filesystem::path saveRecipeDocument(const std::filesystem::path& path, const RecipeDocument& document);
