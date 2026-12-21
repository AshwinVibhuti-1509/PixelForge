#include "Recipe.hpp"
#include "BoxBlurFilter.hpp"
#include "BrightnessFilter.hpp"
#include "ColorFilter.hpp"
#include "FlipFilter.hpp"
#include "GeometryFilter.hpp"
#include "GrayscaleFilter.hpp"
#include "InvertFilter.hpp"
#include "RotateFilter.hpp"
#include "SpatialFilter.hpp"
#include <charconv>
#include <stdexcept>

namespace {
int integer(const std::string &s) {
    int n = 0;
    const auto *first = s.data();
    if (!s.empty() && *first == '+')
        ++first;
    auto end = s.data() + s.size();
    if (first != s.data() && first != end && *first == '-')
        throw std::invalid_argument("Invalid number: " + s);
    auto result = std::from_chars(first, end, n);
    if (result.ec != std::errc{} || result.ptr != end)
        throw std::invalid_argument("Invalid integer: " + s);
    return n;
}
std::unique_ptr<Filter> parseFilter(const std::string &word) {
    auto split = word.find('=');
    auto name = word.substr(0, split);
    std::vector<int> args;
    if (split != std::string::npos) {
        auto start = split + 1;
        for (;;) {
            auto comma = word.find(',', start);
            args.push_back(integer(word.substr(start, comma - start)));
            if (comma == std::string::npos)
                break;
            start = comma + 1;
        }
    }
    if (args.empty()) {
        if (name == "gray")
            return std::make_unique<GrayscaleFilter>();
        if (name == "invert")
            return std::make_unique<InvertFilter>();
        if (name == "sepia")
            return std::make_unique<ColorFilter>(ColorFilter::Mode::Sepia);
        if (name == "sharpen")
            return std::make_unique<SpatialFilter>(SpatialFilter::Mode::Sharpen);
        if (name == "edges")
            return std::make_unique<SpatialFilter>(SpatialFilter::Mode::Edges);
        if (name == "flip-h")
            return std::make_unique<FlipFilter>(FlipFilter::Direction::Horizontal);
        if (name == "flip-v")
            return std::make_unique<FlipFilter>(FlipFilter::Direction::Vertical);
    }
    if (args.size() == 1) {
        int n = args.front();
        if (name == "brightness" && n >= -255 && n <= 255)
            return std::make_unique<BrightnessFilter>(n);
        if (name == "blur" && n >= 0 && n <= 50)
            return std::make_unique<BoxBlurFilter>(n);
        if (name == "rotate" && (n == 90 || n == 180 || n == 270))
            return std::make_unique<RotateFilter>(n);
        if (name == "contrast")
            return std::make_unique<ColorFilter>(ColorFilter::Mode::Contrast, n);
        if (name == "saturation")
            return std::make_unique<ColorFilter>(ColorFilter::Mode::Saturation, n);
        if (name == "threshold")
            return std::make_unique<ColorFilter>(ColorFilter::Mode::Threshold, n);
        if (name == "pixelate")
            return std::make_unique<SpatialFilter>(SpatialFilter::Mode::Pixelate, n);
    }
    if (args.size() == 2 && (name == "resize" || name == "fit"))
        return std::make_unique<GeometryFilter>(name == "fit" ? GeometryFilter::Mode::Fit
                                                              : GeometryFilter::Mode::Resize,
                                                args[0], args[1]);
    if (args.size() == 4 && name == "crop")
        return std::make_unique<GeometryFilter>(GeometryFilter::Mode::Crop, args[2], args[3],
                                                args[0], args[1]);
    throw std::invalid_argument("Unknown filter or invalid parameters: " + word +
                                ". See the filter list.");
}
} // namespace

Recipe makeRecipe(const std::vector<std::string> &words) {
    if (words.empty())
        throw std::invalid_argument("Choose a preset or enter at least one filter.");
    Recipe recipe;
    for (const auto &word : words) {
        if (word == "bw")
            recipe.steps.push_back("gray");
        else if (word == "document")
            recipe.steps.insert(recipe.steps.end(),
                                {"gray", "contrast=140", "sharpen", "threshold=160"});
        else if (word == "thumbnail")
            recipe.steps.push_back("fit=256,256");
        else if (word == "vintage")
            recipe.steps.insert(recipe.steps.end(), {"sepia", "contrast=90", "brightness=8"});
        else
            recipe.steps.push_back(word);
    }
    for (const auto &step : recipe.steps)
        recipe.pipeline.add(parseFilter(step));
    return recipe;
}

const char *recipeHelp() {
    return "Presets\n  bw (Black and White), document (Document Enhancement),\n"
           "  thumbnail (Thumbnail Preparation), vintage (Vintage)\n"
           "Color\n  gray  invert  sepia  brightness=-255..255  contrast=0..300\n"
           "  saturation=0..300  threshold=0..255\n"
           "Detail\n  blur=0..50  sharpen  edges  pixelate=1..256\n"
           "Geometry\n  rotate=90|180|270  flip-h  flip-v  resize=W,H  fit=W,H  crop=X,Y,W,H\n"
           "Custom pipeline example: rotate=90 gray brightness=20\n";
}
