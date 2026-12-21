#include "RecipeDocument.hpp"
#include "Output.hpp"
#include <fstream>
#include <istream>
#include <ostream>
#include <stdexcept>

namespace {
bool boundedLine(std::istream& input, std::string& line) {
    line.clear();
    char c;
    while (input.get(c)) {
        if (c == '\n') break;
        if (line.size() >= RecipeDocument::maxTokenBytes + 3)
            throw std::invalid_argument("Recipe line too long.");
        line += c;
    }
    if (input.bad() || (input.fail() && !input.eof()))
        throw std::runtime_error("Cannot read recipe.");
    if (input.eof() && line.empty()) return false;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return true;
}
void validateToken(const std::string& token) {
    if (token.empty() || token.size() > RecipeDocument::maxTokenBytes)
        throw std::invalid_argument("Invalid recipe token length.");
    for (char c : token)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
              c == '-' || c == '+' || c == '=' || c == ','))
            throw std::invalid_argument("Invalid recipe token character.");
    (void)makeRecipe({token}); // Validate disabled steps as well.
}
}
void RecipeDocument::validate() const {
    if (steps.empty() || steps.size() > maxSteps)
        throw std::invalid_argument("Recipe must contain 1..128 steps.");
    for (const auto& step : steps) validateToken(step.token);
}
Recipe RecipeDocument::compile() const {
    validate();
    std::vector<std::string> enabled;
    for (const auto& step : steps) if (step.enabled) enabled.push_back(step.token);
    return makeRecipe(enabled); // No enabled steps is an explicit error.
}
RecipeDocument readRecipeDocument(std::istream& input) {
    std::string line;
    if (!boundedLine(input, line))
        throw std::invalid_argument("Missing recipe header.");
    if (line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
    if (line != "PIXELFORGE-RECIPE 1")
        throw std::invalid_argument("Unsupported recipe format/version.");
    RecipeDocument doc;
    while (boundedLine(input, line)) {
        if (doc.steps.size() == RecipeDocument::maxSteps || line.size() < 3 ||
            (line[0] != '0' && line[0] != '1') || line[1] != ' ')
            throw std::invalid_argument("Invalid recipe step or step limit exceeded.");
        doc.steps.push_back({line[0] == '1', line.substr(2)});
    }
    doc.validate();
    return doc;
}
void writeRecipeDocument(std::ostream& output, const RecipeDocument& doc) {
    doc.validate();
    output << "PIXELFORGE-RECIPE 1\n";
    for (const auto& step : doc.steps) output << (step.enabled ? '1' : '0') << ' ' << step.token << '\n';
    if (!output) throw std::runtime_error("Cannot write recipe.");
}

RecipeDocument loadRecipeDocument(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("Cannot open recipe file.");
    return readRecipeDocument(input);
}
std::filesystem::path saveRecipeDocument(const std::filesystem::path& path, const RecipeDocument& doc) {
    doc.validate();
    return publishNewFile(path, [&](const std::filesystem::path& staged) {
        std::ofstream output(staged, std::ios::binary);
        if (!output) throw std::runtime_error("Cannot create staged recipe.");
        writeRecipeDocument(output, doc);
        output.close();
        if (!output) throw std::runtime_error("Cannot complete staged recipe.");
    });
}
