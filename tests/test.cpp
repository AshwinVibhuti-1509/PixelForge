#include "../src/BrightnessFilter.hpp"
#include "../src/BoxBlurFilter.hpp"
#include "../src/FlipFilter.hpp"
#include "../src/FilterPipeline.hpp"
#include "../src/GrayscaleFilter.hpp"
#include "../src/InvertFilter.hpp"
#include "../src/RotateFilter.hpp"
#include "../third_party/stb/stb_image_write.h"

#include <cstdio>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

bool check(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << "\n";
        return false;
    }
    std::cout << "PASS: " << message << "\n";
    return true;
}

int main() {
    bool passed = true;
    Image image;
    std::string error;

    passed = check(Image::loadP3("samples/test_card.ppm", image, error),
                   "load P3 sample") && passed;
    passed = check(error.empty(), "load has no error") && passed;
    passed = check(image.getWidth() == 2 && image.getHeight() == 2,
                   "validate sample dimensions") && passed;

    Image original = image;
    GrayscaleFilter grayscale;
    grayscale.apply(image);
    passed = check(image.getPixel(0, 0).getRed() == 85 &&
                   image.getPixel(0, 0).getGreen() == 85 &&
                   image.getPixel(0, 0).getBlue() == 85,
                   "grayscale algorithm") && passed;
    passed = check(original.getPixel(0, 0).getRed() == 0,
                   "grayscale does not modify original copy") && passed;

    image = original;
    InvertFilter invert;
    invert.apply(image);
    passed = check(image.getPixel(0, 0).getRed() == 255 &&
                   image.getPixel(0, 0).getGreen() == 0 &&
                   image.getPixel(0, 0).getBlue() == 255,
                   "invert algorithm") && passed;

    image = original;
    BrightnessFilter bright(300);
    bright.apply(image);
    passed = check(image.getPixel(1, 0).getRed() == 255 &&
                   image.getPixel(1, 0).getGreen() == 255 &&
                   image.getPixel(1, 0).getBlue() == 255,
                   "brightness clamps above 255") && passed;

    image = original;
    BrightnessFilter dark(-300);
    dark.apply(image);
    passed = check(image.getPixel(1, 0).getRed() == 0 &&
                   image.getPixel(1, 0).getGreen() == 0 &&
                   image.getPixel(1, 0).getBlue() == 0,
                   "brightness clamps below 0") && passed;

    Image invalid;
    passed = check(!Image::loadP3("samples/invalid_max.ppm", invalid, error),
                   "reject max RGB value other than 255") && passed;
    passed = check(!Image::loadP3("samples/missing.ppm", invalid, error),
                   "report missing file") && passed;
    passed = check(!Image::loadP3("samples/invalid_rgb.ppm", invalid, error),
                   "reject RGB value outside 0 to 255") && passed;

    passed = check(Image::saveP3("samples/output_test.ppm", original, error),
                   "save P3 output") && passed;
    std::remove("samples/output_test.ppm");

    Image nonSquare(3, 2);
    nonSquare.setPixel(0, 0, Pixel(10, 20, 30));
    nonSquare.setPixel(1, 0, Pixel(40, 50, 60));
    nonSquare.setPixel(2, 0, Pixel(70, 80, 90));
    nonSquare.setPixel(0, 1, Pixel(100, 110, 120));
    nonSquare.setPixel(1, 1, Pixel(130, 140, 150));
    nonSquare.setPixel(2, 1, Pixel(160, 170, 180));

    Image rotated = nonSquare;
    RotateFilter rotate90(90);
    rotate90.apply(rotated);
    passed = check(rotated.getWidth() == 2 && rotated.getHeight() == 3,
                   "90-degree rotation handles non-square dimensions") && passed;
    passed = check(rotated.getPixel(0, 0).getRed() == 100 &&
                   rotated.getPixel(1, 2).getRed() == 70,
                   "90-degree rotation preserves RGB mapping") && passed;

    Image rotated180 = nonSquare;
    RotateFilter rotate180(180);
    rotate180.apply(rotated180);
    passed = check(rotated180.getPixel(0, 0).getRed() == 160 &&
                   rotated180.getPixel(2, 1).getRed() == 10,
                   "180-degree rotation maps corners") && passed;

    Image rotated270 = nonSquare;
    RotateFilter rotate270(270);
    rotate270.apply(rotated270);
    passed = check(rotated270.getWidth() == 2 &&
                   rotated270.getHeight() == 3 &&
                   rotated270.getPixel(1, 0).getRed() == 160,
                   "270-degree rotation handles non-square dimensions") && passed;

    Image flippedHorizontal = nonSquare;
    FlipFilter horizontal(FlipFilter::Direction::Horizontal);
    horizontal.apply(flippedHorizontal);
    passed = check(flippedHorizontal.getPixel(0, 0).getRed() == 70 &&
                   flippedHorizontal.getPixel(2, 0).getRed() == 10,
                   "horizontal flip maps edge pixels") && passed;

    Image flippedVertical = nonSquare;
    FlipFilter vertical(FlipFilter::Direction::Vertical);
    vertical.apply(flippedVertical);
    passed = check(flippedVertical.getPixel(0, 0).getRed() == 100 &&
                   flippedVertical.getPixel(0, 1).getRed() == 10,
                   "vertical flip maps edge pixels") && passed;

    Image blurImage(3, 1);
    blurImage.setPixel(0, 0, Pixel(0, 10, 20));
    blurImage.setPixel(1, 0, Pixel(100, 110, 120));
    blurImage.setPixel(2, 0, Pixel(200, 210, 220));
    BoxBlurFilter blur(1);
    blur.apply(blurImage);
    passed = check(blurImage.getPixel(0, 0).getRed() == 50 &&
                   blurImage.getPixel(1, 0).getRed() == 100 &&
                   blurImage.getPixel(2, 0).getRed() == 150,
                   "box blur averages valid neighboring pixels") && passed;

    BoxBlurFilter zeroBlur(0);
    Image zeroBlurImage(1, 1);
    zeroBlurImage.setPixel(0, 0, Pixel(12, 34, 56));
    zeroBlur.apply(zeroBlurImage);
    passed = check(zeroBlurImage.getPixel(0, 0).getRed() == 12 &&
                   zeroBlurImage.getPixel(0, 0).getGreen() == 34 &&
                   zeroBlurImage.getPixel(0, 0).getBlue() == 56,
                   "box blur radius zero preserves pixels") && passed;

    FilterPipeline pipeline;
    pipeline.add(std::unique_ptr<Filter>(new InvertFilter()));
    pipeline.add(std::unique_ptr<Filter>(new GrayscaleFilter()));
    Image pipelineImage = original;
    pipeline.apply(pipelineImage);
    passed = check(pipelineImage.getPixel(0, 0).getRed() == 170 &&
                   pipelineImage.getPixel(0, 0).getGreen() == 170 &&
                   pipelineImage.getPixel(0, 0).getBlue() == 170,
                   "pipeline applies ordered filters") && passed;
    pipeline.clear();
    passed = check(pipeline.size() == 0, "pipeline clear removes filters") &&
              passed;

    passed = check(Image::savePng("samples/test_card.png", original, error),
                   "save PNG output") && passed;
    Image pngImage;
    passed = check(Image::loadImage("samples/test_card.png", pngImage, error),
                   "load PNG input") && passed;
    passed = check(pngImage.getWidth() == 2 &&
                   pngImage.getHeight() == 2 &&
                   pngImage.getPixel(1, 1).getRed() == 255 &&
                   pngImage.getPixel(1, 1).getGreen() == 255 &&
                   pngImage.getPixel(1, 1).getBlue() == 255,
                   "PNG round trip preserves RGB") && passed;

    Image pipelinePng;
    passed = check(Image::loadImage("samples/before_invert_brightness.png",
                                    pipelinePng, error),
                   "load pipeline demonstration PNG") && passed;
    passed = check(pipelinePng.getWidth() == 2 &&
                   pipelinePng.getHeight() == 2 &&
                   pipelinePng.getPixel(0, 0).getRed() == 255 &&
                   pipelinePng.getPixel(0, 0).getGreen() == 50 &&
                   pipelinePng.getPixel(0, 0).getBlue() == 255,
                   "pipeline PNG output has expected RGB") && passed;

    std::vector<unsigned char> jpegPixels = {
        10, 20, 30, 40, 50, 60,
        70, 80, 90, 100, 110, 120
    };
    passed = check(stbi_write_jpg("samples/test_card.jpg", 2, 2, 3,
                                  jpegPixels.data(), 90) != 0,
                   "create JPEG test image") && passed;
    Image jpgImage;
    passed = check(Image::loadImage("samples/test_card.jpg", jpgImage, error),
                   "load JPEG input") && passed;
    passed = check(jpgImage.getWidth() == 2 &&
                   jpgImage.getHeight() == 2,
                   "JPEG dimensions are valid") && passed;

    passed = check(!Image::loadImage("samples/unknown.bmp", image, error),
                   "reject unsupported input format") && passed;
    passed = check(!Image::loadImage("samples/not-an-image.png", image, error),
                   "reject invalid PNG file") && passed;

    std::cout << (passed ? "\nAll tests passed.\n" : "\nTests failed.\n");
    return passed ? 0 : 1;
}
