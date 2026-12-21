#include "Recipe.hpp"
#include "BoxBlurFilter.hpp"
#include "BrightnessFilter.hpp"
#include <climits>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace {
int checks = 0;
void expect(bool ok, const std::string &label) {
    if (!ok)
        throw std::runtime_error(label);
    ++checks;
}
bool rgb(const Pixel &p, int r, int g, int b) {
    return p.getRed() == r && p.getGreen() == g && p.getBlue() == b;
}
Image apply(const Image &source, std::vector<std::string> words) {
    auto result = source;
    makeRecipe(words).pipeline.apply(result);
    return result;
}
void rejects(const Image &image, const std::vector<std::string> &words) {
    try {
        apply(image, words);
    } catch (const std::invalid_argument &) {
        ++checks;
        return;
    }
    throw std::runtime_error("Accepted invalid recipe");
}
} // namespace
int main() {
    try {
        Image strip(3, 1);
        strip.setPixel(0, 0, Pixel(-3, 0, 0));
        strip.setPixel(1, 0, Pixel(200, 100, 50));
        strip.setPixel(2, 0, Pixel(400, 255, 255));
        expect(rgb(strip.getPixel(0, 0), 0, 0, 0) && rgb(strip.getPixel(2, 0), 255, 255, 255),
               "clamp");
        auto sample = [&](const std::string &word) {
            return Pixel(apply(strip, {word}).getPixel(1, 0));
        };
        expect(rgb(sample("contrast=0"), 128, 128, 128), "contrast midpoint");
        expect(rgb(sample("contrast=300"), 255, 44, 0), "contrast max");
        expect(rgb(sample("saturation=0"), 124, 124, 124), "saturation zero");
        expect(rgb(sample("saturation=300"), 255, 52, 0), "saturation max");
        expect(rgb(sample("sepia"), 165, 147, 114), "sepia matrix");
        expect(rgb(sample("threshold=124"), 255, 255, 255), "threshold above");
        expect(rgb(sample("threshold=125"), 0, 0, 0), "threshold below");
        expect(rgb(apply(strip, {"threshold=255"}).getPixel(2, 0), 255, 255, 255),
               "white equality");
        expect(rgb(apply(strip, {"threshold=0"}).getPixel(0, 0), 255, 255, 255), "black equality");
        expect(rgb(sample("brightness=-255"), 0, 0, 0) &&
                   rgb(sample("brightness=255"), 255, 255, 255),
               "brightness limits");
        expect(rgb(sample("saturation=100"), 200, 100, 50) &&
                   rgb(sample("contrast=100"), 200, 100, 50),
               "color identity");
        expect(rgb(sample("edges"), 145, 55, 155), "per-channel Laplacian");
        expect(rgb(sample("sharpen"), 255, 45, 0), "cross kernel");
        expect(rgb(apply(strip, {"edges"}).getPixel(0, 0), 200, 100, 50), "replicated boundary");
        expect(rgb(apply(strip, {"sharpen"}).getPixel(2, 0), 255, 255, 255), "last sharpen pixel");
        expect(rgb(apply(strip, {"pixelate=2"}).getPixel(0, 0), 100, 50, 25), "block mean");
        expect(rgb(apply(strip, {"pixelate=2"}).getPixel(2, 0), 255, 255, 255), "partial block");
        expect(rgb(sample("pixelate=1"), 200, 100, 50) &&
                   rgb(sample("pixelate=256"), 151, 118, 101),
               "pixelate limits");
        auto resize = apply(strip, {"resize=6,2"});
        expect(resize.getWidth() == 6 && resize.getHeight() == 2 &&
                   rgb(resize.getPixel(3, 1), 200, 100, 50),
               "nearest resize");
        expect(rgb(apply(resize, {"crop=2,1,2,1"}).getPixel(1, 0), 200, 100, 50), "crop mapping");
        expect(rgb(apply(strip, {"crop=2,0,1,1"}).getPixel(0, 0), 255, 255, 255),
               "last crop pixel");
        auto thumb = apply(Image(800, 200), {"thumbnail"});
        expect(thumb.getWidth() == 256 && thumb.getHeight() == 64, "thumbnail aspect");
        expect(apply(strip, {"thumbnail"}).getWidth() == 3, "thumbnail never enlarges");
        expect(rgb(apply(strip, {"bw", "invert"}).getPixel(1, 0), 139, 139, 139),
               "preset then invert");
        expect(rgb(strip.getPixel(1, 0), 200, 100, 50), "source preserved");
        for (auto word : {"brightness=-256",
                          "blur=51",
                          "blur=-1",
                          "contrast=-1",
                          "saturation=301",
                          "threshold=256",
                          "pixelate=0",
                          "pixelate=257",
                          "resize=0,3",
                          "resize=32769,1",
                          "resize=10000,10000",
                          "crop=1,0,3,1",
                          "crop=-1,0,1,1",
                          "crop=2147483647,0,2,1",
                          "rotate=45",
                          "gray=1",
                          "fit=1,",
                          "brightness=+-1",
                          "brightness=2junk",
                          "unknown"})
            rejects(strip, {word});
        rejects(strip, {});
        Image grid(5, 4);
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 5; ++x)
                grid.setPixel(x, y, Pixel(9 * x + 13 * y, x * y, 255 - 7 * x));
        for (int radius : {0, 1, 2, 50, INT_MAX}) {
            auto actual = grid;
            BoxBlurFilter(radius).apply(actual);
            for (int y = 0; y < 4; ++y) {
                for (int x = 0; x < 5; ++x) {
                    int r = 0, g = 0, b = 0, count = 0;
                    for (int j = 0; j < 4; ++j)
                        for (int i = 0; i < 5; ++i) {
                            if (std::abs(i - x) > radius || std::abs(j - y) > radius)
                                continue;
                            const Pixel &p = grid.getPixel(i, j);
                            r += p.getRed();
                            g += p.getGreen();
                            b += p.getBlue();
                            ++count;
                        }
                    expect(rgb(actual.getPixel(x, y), r / count, g / count, b / count),
                           "blur against reference");
                }
            }
        }
        BrightnessFilter(INT_MAX).apply(grid);
        expect(rgb(grid.getPixel(1, 1), 255, 255, 255), "extreme brightness");
        try {
            strip.getPixel(3, 0);
            throw std::runtime_error("Bounds check missed");
        } catch (const std::out_of_range &) {
            ++checks;
        }
        Image moved(std::move(strip));
        expect(strip.getWidth() == 0 && strip.getHeight() == 0, "move construction empties source");
        expect(moved.getWidth() == 3 && rgb(moved.getPixel(1,0),200,100,50), "move retains pixels");
        strip = std::move(moved);
        expect(moved.getWidth() == 0 && moved.getHeight() == 0, "move assignment empties source");
        expect(strip.getWidth() == 3 && rgb(strip.getPixel(1,0),200,100,50), "move assignment retains pixels");
        Image copy = strip;
        moved = copy;
        moved.setPixel(0,0,Pixel(8,9,10));
        expect(rgb(copy.getPixel(0,0),0,0,0), "assigned copy owns its pixels");
        for (auto spec : {"resize=8000,3000","crop=0,0,8000,3000","fit=32768,32768"})
            expect(makeRecipe({spec}).pipeline.size() == 1, std::string("valid allocation boundary: ") + spec);
        for (auto spec : {"resize=8000,3001","crop=0,0,8000,3001"})
            rejects(strip,{spec});
        std::cout << checks << " engine checks passed.\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
